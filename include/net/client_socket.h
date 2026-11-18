#ifndef LONEMS_NET_CLIENT_SOCKET_H_
#define LONEMS_NET_CLIENT_SOCKET_H_

#include <asio/awaitable.hpp>
#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/steady_timer.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/crypto.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "util/buffer_pool.h"

namespace lonems::net {

class ClientSocket;

class PacketHandler {
 public:
  PacketHandler() = default;
  virtual ~PacketHandler() = default;

  PacketHandler(const PacketHandler&) = delete;
  PacketHandler& operator=(const PacketHandler&) = delete;
  PacketHandler(PacketHandler&&) = delete;
  PacketHandler& operator=(PacketHandler&&) = delete;

  virtual void OnConnect(ClientSocket& socket) = 0;
  virtual void OnPacket(ClientSocket& socket, InPacket& packet) = 0;
  virtual void OnClose(ClientSocket& socket) = 0;
};

// The opcode set a connection speaks. Handshake and framing are the same
enum class SocketProtocol : uint8_t {
  // CClientSocket
  kGame,
  // CChatSocket
  kChat,
};

struct SocketOptions {
  SocketProtocol protocol = SocketProtocol::kGame;
  std::chrono::milliseconds idle_timeout = std::chrono::minutes(10);
  std::chrono::milliseconds alive_interval{0};
  size_t max_pending_bytes = size_t{2} * 1024 * 1024;
  size_t max_queued_receive_bytes = size_t{1} * 1024 * 1024;
  bool log_packets = false;
  bool log_quiet_packets = false;
};

struct SendStats {
  uint64_t flushes = 0;
  uint64_t packets = 0;
  uint64_t bytes = 0;
  uint64_t flush_posts = 0;
};

class ClientSocket : public std::enable_shared_from_this<ClientSocket> {
 public:
  class SendBatch {
   public:
    explicit SendBatch(ClientSocket& socket);
    ~SendBatch();
    SendBatch(const SendBatch&) = delete;
    SendBatch& operator=(const SendBatch&) = delete;
    SendBatch(SendBatch&&) = delete;
    SendBatch& operator=(SendBatch&&) = delete;

   private:
    friend class ClientSocket;
    bool Prepare(size_t bytes);
    void Flush();

    std::shared_ptr<ClientSocket> socket_;
    util::Buffer pending_;
  };

  // Holds this thread's flush posts until the outermost scope ends
  class FlushScope {
   public:
    FlushScope();
    ~FlushScope();
    FlushScope(const FlushScope&) = delete;
    FlushScope& operator=(const FlushScope&) = delete;
    FlushScope(FlushScope&&) = delete;
    FlushScope& operator=(FlushScope&&) = delete;

   private:
    friend class ClientSocket;
    void Post() noexcept;

    std::shared_ptr<ClientSocket> first_;
    bool outermost_ = false;
  };

  ClientSocket(asio::ip::tcp::socket socket, asio::io_context& handler_context,
               PacketHandler& handler, const SocketOptions& options,
               std::string server_name = {},
               std::shared_ptr<const std::atomic<bool>> stopped = nullptr);
  ~ClientSocket();

  ClientSocket(const ClientSocket&) = delete;
  ClientSocket& operator=(const ClientSocket&) = delete;
  ClientSocket(ClientSocket&&) = delete;
  ClientSocket& operator=(ClientSocket&&) = delete;

  void Start();
  void SendPacket(std::span<const uint8_t> packet);
  void SendPacket(const OutPacket& packet);
  // A broadcast logs one line for all its recipients, so each send skips its
  // own
  void SendBroadcastPacket(const OutPacket& packet);
  // Appends pre-framed [uint16_t length][payload] spans under one lock/flush.
  void SendFramedBatch(std::span<const std::span<const uint8_t>> framed_spans);
  void LogBroadcast(const OutPacket& packet, size_t recipients) const;
  void Close();

  [[nodiscard]] const std::string& address() const { return address_; }
  [[nodiscard]] SocketProtocol protocol() const { return options_.protocol; }

  template <typename Context>
  void set_context(Context* context) {
    context_ = context;
  }
  template <typename Context>
  [[nodiscard]] Context* context() const {
    return static_cast<Context*>(context_);
  }

  // True once the TcpServer stopped. Packets are then dropped undispatched
  [[nodiscard]] bool dispatch_stopped() const {
    return stopped_ != nullptr && stopped_->load(std::memory_order_acquire);
  }

  // True once closing has started on any thread
  [[nodiscard]] bool closing() const noexcept {
    const SocketState state = state_.load(std::memory_order_acquire);
    return state == SocketState::kClosing || state == SocketState::kClosed;
  }

  // True once OnClose has run. Read it only on the handler context
  [[nodiscard]] bool handler_closed() const { return handler_closed_; }

  [[nodiscard]] static size_t LiveCount() {
    return live_count_.load(std::memory_order_relaxed);
  }
  [[nodiscard]] size_t queued_receive_bytes() const {
    return queued_receive_bytes_.load(std::memory_order_relaxed);
  }

  // Process-wide send counters since the last call
  [[nodiscard]] static SendStats TakeSendStats();

 private:
  static constexpr size_t kHeaderSize = 4;
  static constexpr size_t kExtendedHeaderSize = 8;
  static constexpr size_t kLengthPrefixSize = 2;
  // A queued packet past 0xFFFF bytes: this prefix, then a u32 length
  static constexpr uint16_t kLongPacketPrefix = 0;
  static constexpr size_t kLongLengthSize = 4;

  enum class SocketState : uint8_t {
    kOpen,
    // Close was asked for: packets not yet handled are dropped
    kClosing,
    kClosed,
    // Closed with no close asked for (a clean EOF): read packets still run
    kPeerClosed,
  };

  struct QueuedFrame {
    size_t prefix_size = 0;
    size_t length = 0;
  };
  // The frame at offset, nullopt when the queue holds no whole one there
  [[nodiscard]] static std::optional<QueuedFrame> ReadQueuedFrame(
      std::span<const uint8_t> queue, size_t offset);
  [[nodiscard]] static size_t WireHeaderSize(size_t length);
  static constexpr size_t kReadChunkSize = 8192;
  static constexpr size_t kRetainedBufferSize = size_t{64} * 1024;

  static asio::awaitable<void> ReadLoop(std::shared_ptr<ClientSocket> self);
  static asio::awaitable<void> IdleLoop(std::shared_ptr<ClientSocket> self);
  static asio::awaitable<void> WaitForHandler(
      std::shared_ptr<ClientSocket> self);

  std::optional<size_t> DecodeReceived(std::span<const uint8_t> received);
  void DispatchBatch(util::Buffer batch);
  void OnBatchHandled(size_t bytes);
  void OnReadLoopFailed(const std::exception_ptr& exception);
  void PostClose();
  void SendHandshake();
  void Enqueue(std::span<const uint8_t> packet);
  void EnqueueFramedBatch(
      std::span<const std::span<const uint8_t>> framed_spans);
  static void AppendPacket(util::Buffer& buffer,
                           std::span<const uint8_t> packet);
  [[nodiscard]] SendBatch* ActiveSendBatch();
  void ScheduleFlush();
  static void PostFlush(std::shared_ptr<ClientSocket> self);
  void Flush();
  void OnWriteDone();
  size_t EncodePending();
  // False when closing had already started
  bool MarkClosing();
  // False when the socket was already shut
  bool MarkSocketClosed();
  [[nodiscard]] bool socket_closed() const;
  void Abort();
  void CloseNow();

  static inline std::atomic<size_t> live_count_ = 0;
  static inline thread_local size_t active_send_batches_ = 0;
  static inline thread_local FlushScope* flush_scope_ = nullptr;

  asio::ip::tcp::socket socket_;
  asio::io_context& handler_context_;
  PacketHandler& handler_;
  SocketOptions options_;
  std::string server_name_;
  std::shared_ptr<const std::atomic<bool>> stopped_;
  std::string address_;
  void* context_ = nullptr;
  std::atomic<SocketState> state_{SocketState::kOpen};
  bool handler_closed_ = false;
  Iv send_iv_;
  Iv recv_iv_;
  std::vector<uint8_t> read_buffer_;
  asio::steady_timer idle_timer_;
  std::chrono::steady_clock::time_point last_receive_;
  asio::steady_timer resume_timer_;
  std::atomic<size_t> queued_receive_bytes_ = 0;
  std::atomic<bool> read_paused_ = false;

  std::mutex send_mutex_;
  SendBatch* send_batch_ = nullptr;
  util::Buffer pending_;
  bool flush_scheduled_ = false;
  bool send_closed_ = false;
  // Written only by the thread that set flush_scheduled_
  std::shared_ptr<ClientSocket> next_in_flush_scope_;

  util::Buffer flushing_;
  util::Buffer write_buffer_;
};

// Logs SendStats to the log file every interval until context stops
void StartSendStatsLog(asio::io_context& context,
                       std::chrono::seconds interval);

class TcpServer {
 public:
  TcpServer(std::string name, IoContextPool& network_pool,
            asio::io_context& handler_context, uint16_t port,
            PacketHandler& handler, SocketOptions options = {});

  ~TcpServer() = default;

  TcpServer(const TcpServer&) = delete;
  TcpServer& operator=(const TcpServer&) = delete;
  TcpServer(TcpServer&&) = delete;
  TcpServer& operator=(TcpServer&&) = delete;

  void Start();
  // Closes the acceptor and stops dispatching packets. OnClose still runs
  void Stop();

  [[nodiscard]] const std::string& name() const { return name_; }
  [[nodiscard]] uint16_t port() const { return port_; }

 private:
  asio::awaitable<void> AcceptLoop();

  std::string name_;
  IoContextPool& network_pool_;
  asio::io_context& handler_context_;
  uint16_t port_;
  PacketHandler& handler_;
  SocketOptions options_;
  std::shared_ptr<std::atomic<bool>> stopped_ =
      std::make_shared<std::atomic<bool>>(false);
  asio::ip::tcp::acceptor acceptor_;
};

void LogUnhandledPacket(std::string_view server_name,
                        const ClientSocket& socket, uint16_t opcode,
                        const InPacket& packet);

// A handler that read past the end ran on zeroed fields; no client sends one
void CloseIfTruncated(std::string_view server_name, ClientSocket& socket,
                      uint16_t opcode, const InPacket& packet);

}  // namespace lonems::net

#endif  // LONEMS_NET_CLIENT_SOCKET_H_

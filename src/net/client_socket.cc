#include "net/client_socket.h"

#include <algorithm>
#include <array>
#include <asio/as_tuple.hpp>
#include <asio/awaitable.hpp>
#include <asio/buffer.hpp>
#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/dispatch.hpp>
#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/post.hpp>
#include <asio/redirect_error.hpp>
#include <asio/steady_timer.hpp>
#include <asio/this_coro.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <format>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "net/client_version.h"
#include "net/crypto.h"
#include "net/io_context_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packets/chat_socket/chat_socket_packet.h"
#include "net/packets/client_socket/client_socket_packet.h"
#include "net/tcp_server.h"
#include "util/buffer_pool.h"
#include "util/log.h"

namespace lonems::net {
namespace {

constexpr uint16_t kSendVersion = static_cast<uint16_t>(~kVersion);
constexpr uint8_t kLoginHandshakeTrailingByte = 0;
constexpr uint16_t kHandshakeLength =
    static_cast<uint16_t>(2 + 2 + kMinorVersion.size() + 4 + 4 + 1 + 1);
constexpr size_t kMaxDumpedBytes = 256;

constexpr size_t kSendCounterStripes = 32;

struct alignas(64) SendCounterStripe {
  std::atomic<uint64_t> flushes = 0;
  std::atomic<uint64_t> packets = 0;
  std::atomic<uint64_t> bytes = 0;
  std::atomic<uint64_t> flush_posts = 0;
};

std::array<SendCounterStripe, kSendCounterStripes> g_send_counters;
std::atomic<size_t> g_next_counter_stripe = 0;

SendCounterStripe& ThreadSendCounters() noexcept {
  thread_local const size_t stripe =
      g_next_counter_stripe.fetch_add(1, std::memory_order_relaxed) %
      kSendCounterStripes;
  return g_send_counters[stripe];
}

Iv RandomIv() {
  thread_local std::mt19937 engine{std::random_device{}()};
  const uint32_t value = engine();
  return {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
          static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};
}

template <typename Enum, size_t N>
consteval size_t MaxOpcodeValue(const std::array<Enum, N>& opcodes) {
  size_t max_value = 0;
  for (const Enum op : opcodes) {
    const auto raw = std::to_underlying(op);
    if (std::cmp_less(raw, 0)) {
      std::unreachable();
    }
    const auto value = static_cast<size_t>(raw);
    max_value = std::max(max_value, value);
  }
  return max_value;
}

template <size_t Words, typename Enum, size_t N>
consteval std::array<uint64_t, Words> MakeOpcodeBitset(
    const std::array<Enum, N>& opcodes) {
  std::array<uint64_t, Words> bits{};
  for (const Enum op : opcodes) {
    const auto value = static_cast<size_t>(std::to_underlying(op));
    bits[value >> 6] |= uint64_t{1} << (value & 63);
  }
  return bits;
}

template <size_t Words>
constexpr bool TestOpcodeBit(const std::array<uint64_t, Words>& bits,
                             const uint16_t opcode) noexcept {
  const size_t word = opcode >> 6;
  return word < Words && ((bits[word] & (uint64_t{1} << (opcode & 63))) != 0);
}

constexpr std::array kRedactedClientOpcodes = {
    opcode::Client::kCheckPassword,
    opcode::Client::kCheckPinCode,
    opcode::Client::kUpdatePinCode,
    opcode::Client::kDeleteCharacter,
    opcode::Client::kSelectCharacterWithRegisterSPW,
    opcode::Client::kSelectCharacterWithSPW};

constexpr auto kRedactedClientOpcodeBits =
    MakeOpcodeBitset<MaxOpcodeValue(kRedactedClientOpcodes) / 64 + 1>(
        kRedactedClientOpcodes);

constexpr std::array kRedactedChatClientOpcodes = {
    opcode::ChatClient::kLoginRequest};

constexpr auto kRedactedChatClientOpcodeBits =
    MakeOpcodeBitset<MaxOpcodeValue(kRedactedChatClientOpcodes) / 64 + 1>(
        kRedactedChatClientOpcodes);

bool IsRedactedClientOpcode(const SocketProtocol protocol,
                            const uint16_t value) {
  return protocol == SocketProtocol::kChat
             ? TestOpcodeBit(kRedactedChatClientOpcodeBits, value)
             : TestOpcodeBit(kRedactedClientOpcodeBits, value);
}

enum class PacketDirection : uint8_t { kIn, kOut };

constexpr std::array kQuietClientOpcodes = {
    opcode::Client::kUserMove,
    opcode::Client::kMobMove,
    opcode::Client::kNpcMove,
    opcode::Client::kFamiliarMove,
    opcode::Client::kUserQuestRequest,
    opcode::Client::kPassiveskillInfoUpdate,
    opcode::Client::kMobApplyCtrl,
    opcode::Client::kPrivateServerPacket,
    opcode::Client::kSummonedMove,
    opcode::Client::kMobLiftingEnd,
    opcode::Client::kMobSelfDestructCollisionGroup,
    opcode::Client::kPetMove,
    opcode::Client::kPetAction,
    opcode::Client::kDragonMove,
    opcode::Client::kRequestIncCombo,
    opcode::Client::kRequestDecCombo,
    opcode::Client::kAndroidMove,
    opcode::Client::kBeastTamerHawkStateRequest,
    opcode::Client::kUserDazzleHit,
    opcode::Client::kMobCreateFireWalk,
    opcode::Client::kUserAffectedAreaCreated,
    opcode::Client::kUserAffectedAreaRemoved};

constexpr auto kQuietClientOpcodeBits =
    MakeOpcodeBitset<MaxOpcodeValue(kQuietClientOpcodes) / 64 + 1>(
        kQuietClientOpcodes);

constexpr std::array kQuietServerOpcodes = {
    opcode::Server::kUserMove,
    opcode::Server::kUserPassiveMove,
    opcode::Server::kMobMove,
    opcode::Server::kMobCtrlAck,
    opcode::Server::kNpcMove,
    opcode::Server::kFamiliarMove,
    opcode::Server::kPrivateServerAuth,
    opcode::Server::kSummonedMove,
    opcode::Server::kPetMove,
    opcode::Server::kPetAction,
    opcode::Server::kDragonMove,
    opcode::Server::kModCombo,
    opcode::Server::kAndroidMove,
    opcode::Server::kUserBeastTamerHawkTarget};

constexpr auto kQuietServerOpcodeBits =
    MakeOpcodeBitset<MaxOpcodeValue(kQuietServerOpcodes) / 64 + 1>(
        kQuietServerOpcodes);

bool IsKeepAliveOpcode(const SocketProtocol protocol,
                       const PacketDirection direction, const uint16_t value) {
  if (protocol == SocketProtocol::kChat) {
    return direction == PacketDirection::kIn
               ? value == std::to_underlying(opcode::ChatClient::kAliveAck)
               : value == std::to_underlying(opcode::ChatServer::kAliveReq);
  }
  return direction == PacketDirection::kIn
             ? value ==
                   std::to_underlying(opcode::Client::kResponseToCheckAliveAck)
             : value == std::to_underlying(opcode::Server::kCheckAliveAck);
}

bool IsQuietOpcode(const SocketProtocol protocol,
                   const PacketDirection direction, const uint16_t value) {
  if (protocol == SocketProtocol::kChat) {
    return false;
  }
  return direction == PacketDirection::kIn
             ? TestOpcodeBit(kQuietClientOpcodeBits, value)
             : TestOpcodeBit(kQuietServerOpcodeBits, value);
}

std::string_view NameOpcode(const SocketProtocol protocol,
                            const PacketDirection direction,
                            const uint16_t value) {
  const bool inbound = direction == PacketDirection::kIn;
  if (protocol == SocketProtocol::kChat) {
    return inbound ? OpcodeName(static_cast<opcode::ChatClient>(value))
                   : OpcodeName(static_cast<opcode::ChatServer>(value));
  }
  return inbound ? OpcodeName(static_cast<opcode::Client>(value))
                 : OpcodeName(static_cast<opcode::Server>(value));
}

std::string DescribeOpcode(const SocketProtocol protocol,
                           const PacketDirection direction,
                           const uint16_t value) {
  const std::string_view name = NameOpcode(protocol, direction, value);
  return name.empty() ? std::to_string(value)
                      : std::format("{} ({})", name, value);
}

OutPacket AliveRequest(const SocketProtocol protocol) {
  return protocol == SocketProtocol::kChat
             ? packets::chat_socket::AliveReq()
             : packets::client_socket::CheckAliveAck();
}

void LogPacketBody(const std::string_view server_name,
                   const SocketProtocol protocol,
                   const PacketDirection direction,
                   const std::string_view address, const uint16_t opcode,
                   const std::span<const uint8_t> payload, const bool quiet,
                   const bool redact) {
  const bool inbound = direction == PacketDirection::kIn;
  const std::string_view tag = inbound ? "[InPacket]" : "[OutPacket]";
  const std::string_view preposition = inbound ? "from" : "to";
  const std::string described = DescribeOpcode(protocol, direction, opcode);
  const util::LogLevel level =
      quiet ? util::LogLevel::kDebug : util::LogLevel::kInfo;
  if (redact) {
    util::WriteLogLine(
        level,
        std::format("[{}] {} {} ({} bytes) {} {}: <redacted>", server_name, tag,
                    described, payload.size(), preposition, address));
    return;
  }
  const std::span<const uint8_t> dumped =
      payload.first(std::min(payload.size(), kMaxDumpedBytes));
  util::WriteLogLine(
      level, std::format("[{}] {} {} ({} bytes) {} {}: {}{}", server_name, tag,
                         described, payload.size(), preposition, address,
                         util::HexDump(dumped),
                         dumped.size() < payload.size() ? " ..." : ""));
}

void LogPacket(const std::string_view server_name,
               const SocketProtocol protocol, const PacketDirection direction,
               const std::string_view address,
               const std::span<const uint8_t> packet, const bool log_quiet) {
  if (packet.size() < sizeof(uint16_t)) {
    return;
  }
  uint16_t opcode = 0;
  std::memcpy(&opcode, packet.data(), sizeof(opcode));
  if (IsKeepAliveOpcode(protocol, direction, opcode)) {
    return;
  }
  const bool quiet = IsQuietOpcode(protocol, direction, opcode);
  if (!log_quiet && quiet) {
    return;
  }
  const bool redact = direction == PacketDirection::kIn &&
                      IsRedactedClientOpcode(protocol, opcode);
  LogPacketBody(server_name, protocol, direction, address, opcode,
                packet.subspan(sizeof(opcode)), quiet, redact);
}

std::string DescribeException(const std::exception_ptr& exception) {
  try {
    std::rethrow_exception(exception);
  } catch (const std::exception& error) {
    return error.what();
  } catch (...) {
    return "unknown exception";
  }
}

template <typename Function>
bool InvokeHandler(const std::string_view server_name,
                   const std::string_view address, const std::string_view stage,
                   Function&& function) {
  try {
    std::forward<Function>(function)();
    return true;
  } catch (...) {
    util::LogError("[{}] Handler threw during {} for {}: {}", server_name,
                   stage, address, DescribeException(std::current_exception()));
    return false;
  }
}

asio::ip::address ListenAddress() {
  const char* value = std::getenv("LONEMS_BIND_ADDRESS");
  if (value == nullptr || *value == '\0') {
    return asio::ip::address_v4::any();
  }
  asio::error_code error;
  const asio::ip::address address = asio::ip::make_address(value, error);
  if (error) {
    throw std::runtime_error(
        std::format("LONEMS_BIND_ADDRESS '{}' is not an IP address", value));
  }
  return address;
}

}  // namespace

struct ClientSocket::Impl {
  Impl(asio::ip::tcp::socket tcp_socket, asio::io_context& context,
       const Iv initial_send_iv, const Iv initial_recv_iv)
      : socket(std::move(tcp_socket)),
        handler_context(context),
        send_iv(initial_send_iv),
        recv_iv(initial_recv_iv),
        idle_timer(socket.get_executor()),
        last_receive(std::chrono::steady_clock::now()),
        resume_timer(socket.get_executor()) {}

  static asio::awaitable<void> ReadLoop(std::shared_ptr<ClientSocket> self);
  static asio::awaitable<void> IdleLoop(std::shared_ptr<ClientSocket> self);
  static asio::awaitable<void> WaitForHandler(
      std::shared_ptr<ClientSocket> self);
  static void OnReadLoopFailed(ClientSocket& self,
                               const std::exception_ptr& exception);

  asio::ip::tcp::socket socket;
  asio::io_context& handler_context;
  Iv send_iv;
  Iv recv_iv;
  std::vector<uint8_t> read_buffer;
  asio::steady_timer idle_timer;
  std::chrono::steady_clock::time_point last_receive;
  asio::steady_timer resume_timer;
};

ClientSocket::ClientSocket(std::unique_ptr<Impl> impl, PacketHandler& handler,
                           const SocketOptions& options,
                           std::string server_name,
                           std::shared_ptr<const std::atomic<bool>> stopped)
    : impl_(std::move(impl)),
      handler_(handler),
      options_(options),
      server_name_(std::move(server_name)),
      stopped_(std::move(stopped)),
      pending_(util::BufferPool::Acquire()),
      flushing_(util::BufferPool::Acquire()),
      write_buffer_(util::BufferPool::Acquire()) {
  live_count_.fetch_add(1, std::memory_order_relaxed);
  asio::error_code error;
  const asio::ip::tcp::endpoint endpoint = impl_->socket.remote_endpoint(error);
  address_ = error ? "unknown" : endpoint.address().to_string();
  impl_->socket.set_option(asio::ip::tcp::no_delay(true), error);
}

std::shared_ptr<ClientSocket> MakeClientSocket(
    asio::ip::tcp::socket socket, asio::io_context& handler_context,
    PacketHandler& handler, const SocketOptions& options,
    std::string server_name, std::shared_ptr<const std::atomic<bool>> stopped) {
  return std::make_shared<ClientSocket>(
      std::make_unique<ClientSocket::Impl>(std::move(socket), handler_context,
                                           RandomIv(), RandomIv()),
      handler, options, std::move(server_name), std::move(stopped));
}

ClientSocket::~ClientSocket() {
  util::BufferPool::Release(std::move(pending_));
  util::BufferPool::Release(std::move(flushing_));
  util::BufferPool::Release(std::move(write_buffer_));
  live_count_.fetch_sub(1, std::memory_order_relaxed);
}

void ClientSocket::Start() {
  asio::dispatch(impl_->socket.get_executor(), [self = shared_from_this()] {
    self->SendHandshake();
    asio::post(self->impl_->handler_context, [self] {
      if (!InvokeHandler(self->server_name_, self->address_, "connect",
                         [&self] { self->handler_.OnConnect(*self); })) {
        self->Close();
      }
    });
    asio::co_spawn(self->impl_->socket.get_executor(), Impl::ReadLoop(self),
                   [self](const std::exception_ptr& exception) {
                     if (exception) {
                       Impl::OnReadLoopFailed(*self, exception);
                     }
                   });
    asio::co_spawn(self->impl_->socket.get_executor(), Impl::IdleLoop(self),
                   [self](const std::exception_ptr& exception) {
                     if (exception) {
                       util::LogError(
                           "[ClientSocket] Idle loop for {} threw: {}",
                           self->address_, DescribeException(exception));
                       self->Abort();
                     }
                   });
  });
}

void ClientSocket::Impl::OnReadLoopFailed(ClientSocket& self,
                                          const std::exception_ptr& exception) {
  util::LogError("[ClientSocket] Read loop for {} threw: {}", self.address_,
                 DescribeException(exception));
  self.Abort();
  self.PostClose();
}

void ClientSocket::PostClose() {
  asio::post(impl_->handler_context, [self = shared_from_this()] {
    self->handler_closed_ = true;
    std::ignore = InvokeHandler(self->server_name_, self->address_, "close",
                                [&self] { self->handler_.OnClose(*self); });
  });
}

asio::awaitable<void> ClientSocket::Impl::IdleLoop(
    std::shared_ptr<ClientSocket> self) {
  constexpr auto kNoThrow = asio::as_tuple(asio::use_awaitable);
  const bool send_alive = self->options_.alive_interval.count() > 0;
  const auto check_interval = send_alive
                                  ? self->options_.alive_interval
                                  : std::max(self->options_.idle_timeout / 4,
                                             std::chrono::milliseconds(100));
  while (!self->socket_closed()) {
    self->impl_->idle_timer.expires_after(check_interval);
    co_await self->impl_->idle_timer.async_wait(kNoThrow);
    if (self->socket_closed()) {
      break;
    }
    if (std::chrono::steady_clock::now() - self->impl_->last_receive >
        self->options_.idle_timeout) {
      util::LogWarn("[ClientSocket] {} timed out after {} ms without a packet.",
                    self->address_, self->options_.idle_timeout.count());
      self->Abort();
    } else if (send_alive) {
      self->SendPacket(AliveRequest(self->options_.protocol));
    }
  }
}

ClientSocket::SendBatch::SendBatch(ClientSocket& socket) {
  if (socket.impl_->handler_context.get_executor().running_in_this_thread() &&
      socket.send_batch_ == nullptr) {
    socket_ = socket.shared_from_this();
    socket.send_batch_ = this;
    ++active_send_batches_;
  }
}

ClientSocket::SendBatch::~SendBatch() {
  if (socket_ == nullptr) {
    return;
  }
  socket_->send_batch_ = nullptr;
  --active_send_batches_;
  try {
    Flush();
    util::BufferPool::Release(std::move(pending_));
  } catch (const std::exception& exception) {
    util::LogError("[ClientSocket] Sending a batch to {} failed: {}",
                   socket_->address(), exception.what());
    socket_->Close();
  }
}

bool ClientSocket::SendBatch::Prepare(const size_t bytes) {
  constexpr size_t kMaxBatchBytes = size_t{4} * 1024;
  const size_t limit =
      std::min(kMaxBatchBytes, socket_->options_.max_pending_bytes);
  if (bytes > limit || pending_.size() > limit - bytes) {
    Flush();
  }
  if (bytes > limit) {
    return false;
  }
  if (pending_.capacity() == 0) {
    pending_ = util::BufferPool::Acquire();
  }
  const size_t required = pending_.size() + bytes;
  if (required > pending_.capacity()) {
    pending_.reserve(
        std::min(limit, std::max(pending_.capacity() * 2, required)));
  }
  return true;
}

void ClientSocket::SendBatch::Flush() {
  if (pending_.empty()) {
    return;
  }
  const std::array<std::span<const uint8_t>, 1> spans{pending_};
  socket_->EnqueueFramedBatch(spans);
  pending_.clear();
}

ClientSocket::SendBatch* ClientSocket::ActiveSendBatch() {
  return active_send_batches_ != 0 &&
                 impl_->handler_context.get_executor().running_in_this_thread()
             ? send_batch_
             : nullptr;
}

void ClientSocket::SendPacket(const OutPacket& packet) {
  if (!packet.known_opcode()) {
    util::LogError(
        "[ClientSocket] Dropped a packet to {}: its opcode::Server is still a "
        "placeholder.",
        address_);
    return;
  }
  SendPacket(packet.data());
}

void ClientSocket::SendPacket(const std::span<const uint8_t> packet) {
  if (options_.log_packets && packet.size() <= kMaxSendPacketSize) {
    LogPacket(server_name_, options_.protocol, PacketDirection::kOut, address_,
              packet, options_.log_quiet_packets);
  }
  Enqueue(packet);
}

void ClientSocket::SendBroadcastPacket(const OutPacket& packet) {
  if (!packet.known_opcode()) {
    util::LogError(
        "[ClientSocket] Dropped a packet to {}: its opcode::Server is still a "
        "placeholder.",
        address_);
    return;
  }
  Enqueue(packet.data());
}

void ClientSocket::SendFramedBatch(
    const std::span<const std::span<const uint8_t>> framed_spans) {
  if (SendBatch* batch = ActiveSendBatch()) {
    size_t bytes = 0;
    for (const std::span<const uint8_t> framed : framed_spans) {
      if (framed.size() > options_.max_pending_bytes ||
          bytes > options_.max_pending_bytes - framed.size()) {
        batch->Flush();
        EnqueueFramedBatch(framed_spans);
        return;
      }
      bytes += framed.size();
    }
    if (bytes == 0) {
      return;
    }
    if (batch->Prepare(bytes)) {
      size_t offset = batch->pending_.size();
      batch->pending_.resize(offset + bytes);
      for (const std::span<const uint8_t> framed : framed_spans) {
        if (!framed.empty()) {
          std::memcpy(batch->pending_.data() + offset, framed.data(),
                      framed.size());
          offset += framed.size();
        }
      }
      return;
    }
  }
  EnqueueFramedBatch(framed_spans);
}

void ClientSocket::EnqueueFramedBatch(
    const std::span<const std::span<const uint8_t>> framed_spans) {
  const size_t max_pending = options_.max_pending_bytes;
  size_t total_bytes = 0;
  bool exceeds_limit = false;
  for (const std::span<const uint8_t> framed : framed_spans) {
    if (framed.size() > max_pending ||
        total_bytes > max_pending - framed.size()) {
      exceeds_limit = true;
      break;
    }
    total_bytes += framed.size();
  }
  if (!exceeds_limit && total_bytes == 0) {
    return;
  }

  bool schedule_flush = false;
  {
    const std::scoped_lock lock(send_mutex_);
    if (send_closed_) {
      return;
    }
    if (exceeds_limit || total_bytes > max_pending ||
        pending_.size() > max_pending - total_bytes) {
      send_closed_ = true;
      pending_.clear();
      MarkClosing();
      util::LogWarn(
          "[ClientSocket] {} is not reading; send queue passed {} bytes, "
          "disconnecting.",
          address_, max_pending);
      asio::post(impl_->socket.get_executor(),
                 [self = shared_from_this()] { self->CloseNow(); });
      return;
    }
    size_t offset = pending_.size();
    pending_.resize(offset + total_bytes);
    uint8_t* out = pending_.data();
    for (const std::span<const uint8_t> framed : framed_spans) {
      if (framed.empty()) {
        continue;
      }
      std::memcpy(out + offset, framed.data(), framed.size());
      offset += framed.size();
    }
    if (!flush_scheduled_) {
      flush_scheduled_ = true;
      schedule_flush = true;
    }
  }
  if (schedule_flush) {
    ScheduleFlush();
  }
}

void ClientSocket::LogBroadcast(const OutPacket& packet,
                                const size_t recipients) const {
  const std::span<const uint8_t> data = packet.data();
  if (!options_.log_packets || !packet.known_opcode() ||
      data.size() < sizeof(uint16_t) || data.size() > kMaxSendPacketSize) {
    return;
  }
  uint16_t opcode = 0;
  std::memcpy(&opcode, data.data(), sizeof(opcode));
  if (IsKeepAliveOpcode(options_.protocol, PacketDirection::kOut, opcode)) {
    return;
  }
  const bool quiet =
      IsQuietOpcode(options_.protocol, PacketDirection::kOut, opcode);
  if (!options_.log_quiet_packets && quiet) {
    return;
  }
  std::array<char, 32> label{};
  const char* end = std::format_to(label.data(), "{} users", recipients);
  LogPacketBody(server_name_, options_.protocol, PacketDirection::kOut,
                std::string_view(label.data(), end), opcode,
                data.subspan(sizeof(opcode)), quiet, false);
}

void ClientSocket::Enqueue(const std::span<const uint8_t> packet) {
  if (packet.size() > kMaxSendPacketSize) {
    util::LogError(
        "[ClientSocket] Dropped a {} byte packet to {}: over the client's "
        "{} byte limit.",
        packet.size(), address_, kMaxSendPacketSize);
    return;
  }
  const bool long_packet = packet.size() > kMaxPacketSize;
  const size_t prefix_size =
      kLengthPrefixSize + (long_packet ? kLongLengthSize : 0);
  if (SendBatch* batch = ActiveSendBatch();
      batch != nullptr && batch->Prepare(prefix_size + packet.size())) {
    AppendPacket(batch->pending_, packet);
    return;
  }
  bool schedule_flush = false;
  {
    const std::scoped_lock lock(send_mutex_);
    if (send_closed_) {
      return;
    }
    if (pending_.size() + prefix_size + packet.size() >
        options_.max_pending_bytes) {
      send_closed_ = true;
      pending_.clear();
      MarkClosing();
      util::LogWarn(
          "[ClientSocket] {} is not reading; send queue passed {} bytes, "
          "disconnecting.",
          address_, options_.max_pending_bytes);
      asio::post(impl_->socket.get_executor(),
                 [self = shared_from_this()] { self->CloseNow(); });
      return;
    }
    AppendPacket(pending_, packet);
    if (!flush_scheduled_) {
      flush_scheduled_ = true;
      schedule_flush = true;
    }
  }
  if (schedule_flush) {
    ScheduleFlush();
  }
}

void ClientSocket::AppendPacket(util::Buffer& buffer,
                                const std::span<const uint8_t> packet) {
  const bool long_packet = packet.size() > kMaxPacketSize;
  const size_t prefix_size =
      kLengthPrefixSize + (long_packet ? kLongLengthSize : 0);
  const size_t offset = buffer.size();
  buffer.resize(offset + prefix_size + packet.size());
  uint8_t* out = buffer.data() + offset;
  if (long_packet) {
    const auto length = static_cast<uint32_t>(packet.size());
    std::memcpy(out, &kLongPacketPrefix, kLengthPrefixSize);
    std::memcpy(out + kLengthPrefixSize, &length, kLongLengthSize);
  } else {
    const auto length = static_cast<uint16_t>(packet.size());
    std::memcpy(out, &length, kLengthPrefixSize);
  }
  std::memcpy(out + prefix_size, packet.data(), packet.size());
}

ClientSocket::FlushScope::FlushScope() {
  if (flush_scope_ == nullptr) {
    flush_scope_ = this;
    outermost_ = true;
  }
}

ClientSocket::FlushScope::~FlushScope() {
  if (outermost_) {
    flush_scope_ = nullptr;
    Post();
  }
}

void ClientSocket::FlushScope::Post() noexcept {
  std::shared_ptr<ClientSocket> socket = std::move(first_);
  while (socket != nullptr) {
    std::shared_ptr<ClientSocket> next =
        std::move(socket->next_in_flush_scope_);
    try {
      PostFlush(std::move(socket));
    } catch (const std::exception& exception) {
      util::LogError("[ClientSocket] Posting a flush failed: {}",
                     exception.what());
    }
    socket = std::move(next);
  }
}

void ClientSocket::ScheduleFlush() {
  ThreadSendCounters().flush_posts.fetch_add(1, std::memory_order_relaxed);
  if (FlushScope* scope = flush_scope_) {
    next_in_flush_scope_ = std::move(scope->first_);
    scope->first_ = shared_from_this();
    return;
  }
  PostFlush(shared_from_this());
}

void ClientSocket::PostFlush(std::shared_ptr<ClientSocket> self) {
  const auto executor = self->impl_->socket.get_executor();
  asio::post(executor, [self = std::move(self)] { self->Flush(); });
}

SendStats ClientSocket::TakeSendStats() {
  SendStats total;
  for (SendCounterStripe& stripe : g_send_counters) {
    total.flushes += stripe.flushes.exchange(0, std::memory_order_relaxed);
    total.packets += stripe.packets.exchange(0, std::memory_order_relaxed);
    total.bytes += stripe.bytes.exchange(0, std::memory_order_relaxed);
    total.flush_posts +=
        stripe.flush_posts.exchange(0, std::memory_order_relaxed);
  }
  return total;
}

void ClientSocket::Close() {
  if (!MarkClosing()) {
    return;
  }
  // A held flush has to reach the network thread before the close does
  if (FlushScope* scope = flush_scope_) {
    scope->Post();
  }
  asio::dispatch(impl_->socket.get_executor(),
                 [self = shared_from_this()] { self->CloseNow(); });
}

asio::awaitable<void> ClientSocket::Impl::ReadLoop(
    std::shared_ptr<ClientSocket> self) {
  constexpr auto kNoThrow = asio::as_tuple(asio::use_awaitable);
  std::vector<uint8_t>& buffer = self->impl_->read_buffer;
  buffer.resize(kReadChunkSize);
  size_t filled = 0;
  while (!self->socket_closed() && !self->closing()) {
    if (filled == buffer.size()) {
      buffer.resize(buffer.size() * 2);
    }
    auto [error, read] = co_await self->impl_->socket.async_read_some(
        asio::buffer(buffer.data() + filled, buffer.size() - filled), kNoThrow);
    if (error) {
      if (error != asio::error::eof || filled != 0) {
        self->MarkClosing();
      }
      break;
    }
    filled += read;
    self->impl_->last_receive = std::chrono::steady_clock::now();
    const std::optional<size_t> consumed =
        self->DecodeReceived({buffer.data(), filled});
    if (!consumed) {
      self->MarkClosing();
      break;
    }
    std::memmove(buffer.data(), buffer.data() + *consumed, filled - *consumed);
    filled -= *consumed;
    if (buffer.size() > kReadChunkSize && filled <= kReadChunkSize) {
      buffer.resize(kReadChunkSize);
      buffer.shrink_to_fit();
    }
    co_await WaitForHandler(self);
  }
  self->CloseNow();
  self->PostClose();
}

// Stops reading while the game thread is behind, so TCP pushes back on the
// client instead of queued batches growing without bound
asio::awaitable<void> ClientSocket::Impl::WaitForHandler(
    std::shared_ptr<ClientSocket> self) {
  constexpr auto kNoThrow = asio::as_tuple(asio::use_awaitable);
  constexpr auto kRecheckInterval = std::chrono::seconds(1);
  const size_t limit = self->options_.max_queued_receive_bytes;
  while (!self->socket_closed() && !self->closing() &&
         self->queued_receive_bytes_.load() > limit) {
    self->read_paused_.store(true);
    if (self->queued_receive_bytes_.load() <= limit) {
      self->read_paused_.store(false);
      break;
    }
    self->impl_->resume_timer.expires_after(kRecheckInterval);
    co_await self->impl_->resume_timer.async_wait(kNoThrow);
  }
}

void ClientSocket::OnBatchHandled(const size_t bytes) {
  const size_t remaining = queued_receive_bytes_.fetch_sub(bytes) - bytes;
  if (remaining <= options_.max_queued_receive_bytes &&
      read_paused_.exchange(false)) {
    asio::post(impl_->socket.get_executor(), [self = shared_from_this()] {
      self->impl_->resume_timer.cancel();
    });
  }
}

std::optional<size_t> ClientSocket::DecodeReceived(
    const std::span<const uint8_t> received) {
  util::Buffer batch;
  size_t offset = 0;
  bool valid = true;
  while (received.size() - offset >= kHeaderSize) {
    const uint8_t* header = received.data() + offset;
    const uint16_t version =
        static_cast<uint16_t>((header[0] ^ impl_->recv_iv[2]) |
                              ((header[1] ^ impl_->recv_iv[3]) << 8));
    if (version != kVersion) {
      util::LogWarn("[ClientSocket] {} sent an invalid header (version {}).",
                    address_, version);
      valid = false;
      break;
    }
    const uint16_t length = static_cast<uint16_t>(
        (header[0] ^ header[2]) | ((header[1] ^ header[3]) << 8));
    if (length < sizeof(uint16_t)) {
      util::LogWarn(
          "[ClientSocket] {} sent a packet too short to hold an opcode.",
          address_);
      valid = false;
      break;
    }
    if (received.size() - offset - kHeaderSize < length) {
      break;
    }
    if (batch.capacity() == 0) {
      batch = util::BufferPool::Acquire();
    }
    const size_t start = batch.size();
    batch.resize(start + kLengthPrefixSize + length);
    std::memcpy(batch.data() + start, &length, kLengthPrefixSize);
    AesCipher::CryptCopy({batch.data() + start + kLengthPrefixSize, length},
                         {header + kHeaderSize, length}, impl_->recv_iv);
    IgCipher::InnoHash(impl_->recv_iv);
    offset += kHeaderSize + length;
  }
  if (!batch.empty()) {
    if (dispatch_stopped() || closing()) {
      util::BufferPool::Release(std::move(batch));
    } else {
      DispatchBatch(std::move(batch));
    }
  }
  if (!valid) {
    return std::nullopt;
  }
  return offset;
}

void ClientSocket::DispatchBatch(util::Buffer batch) {
  queued_receive_bytes_.fetch_add(batch.size());
  asio::post(impl_->handler_context, [self = shared_from_this(),
                                      batch = std::move(batch)] mutable {
    const FlushScope flush_scope;
    size_t offset = 0;
    while (offset < batch.size() && !self->dispatch_stopped() &&
           !self->closing() && !self->handler_closed_) {
      uint16_t length = 0;
      std::memcpy(&length, batch.data() + offset, kLengthPrefixSize);
      offset += kLengthPrefixSize;
      const std::span<const uint8_t> body(batch.data() + offset, length);
      offset += length;
      uint16_t opcode = 0;
      if (length >= sizeof(opcode)) {
        std::memcpy(&opcode, body.data(), sizeof(opcode));
      }
      try {
        if (self->options_.log_packets) {
          LogPacket(self->server_name_, self->options_.protocol,
                    PacketDirection::kIn, self->address_, body,
                    self->options_.log_quiet_packets);
        }
        InPacket packet(body);
        self->handler_.OnPacket(*self, packet);
      } catch (...) {
        util::LogError("[{}] Handler for {} from {} threw, disconnecting: {}",
                       self->server_name_,
                       DescribeOpcode(self->options_.protocol,
                                      PacketDirection::kIn, opcode),
                       self->address_,
                       DescribeException(std::current_exception()));
        self->Close();
        break;
      }
    }
    self->OnBatchHandled(batch.size());
    util::BufferPool::Release(std::move(batch));
  });
}

void ClientSocket::SendHandshake() {
  OutPacket handshake;
  handshake.Encode2(kHandshakeLength);
  handshake.Encode2(kVersion);
  handshake.EncodeStr(kMinorVersion);
  handshake.EncodeBuffer(impl_->recv_iv);
  handshake.EncodeBuffer(impl_->send_iv);
  handshake.Encode1(kLocale);
  handshake.Encode1(kLoginHandshakeTrailingByte);
  {
    const std::scoped_lock lock(send_mutex_);
    flush_scheduled_ = true;
  }
  const std::span<const uint8_t> bytes = handshake.data();
  write_buffer_.assign(bytes.begin(), bytes.end());
  asio::async_write(
      impl_->socket, asio::buffer(write_buffer_),
      [self = shared_from_this()](asio::error_code error, size_t) {
        self->write_buffer_.clear();
        if (error) {
          self->Abort();
          return;
        }
        self->Flush();
      });
}

void ClientSocket::Flush() {
  {
    const std::scoped_lock lock(send_mutex_);
    if (send_closed_ || pending_.empty()) {
      flush_scheduled_ = false;
      return;
    }
    flushing_.swap(pending_);
  }
  size_t packets = 0;
  try {
    packets = EncodePending();
  } catch (...) {
    util::LogError("[ClientSocket] Encoding packets for {} threw: {}", address_,
                   DescribeException(std::current_exception()));
    Abort();
    return;
  }
  SendCounterStripe& counters = ThreadSendCounters();
  counters.flushes.fetch_add(1, std::memory_order_relaxed);
  counters.packets.fetch_add(packets, std::memory_order_relaxed);
  counters.bytes.fetch_add(write_buffer_.size(), std::memory_order_relaxed);
  asio::async_write(
      impl_->socket, asio::buffer(write_buffer_),
      [self = shared_from_this()](asio::error_code error, size_t) {
        self->OnWriteDone();
        if (error) {
          self->Abort();
          return;
        }
        self->Flush();
      });
}

void ClientSocket::OnWriteDone() {
  write_buffer_.clear();
  if (write_buffer_.capacity() > kRetainedBufferSize) {
    write_buffer_.shrink_to_fit();
  }
}

std::optional<ClientSocket::QueuedFrame> ClientSocket::ReadQueuedFrame(
    const std::span<const uint8_t> queue, const size_t offset) {
  if (queue.size() - offset < kLengthPrefixSize) {
    return std::nullopt;
  }
  uint16_t short_length = 0;
  std::memcpy(&short_length, queue.data() + offset, kLengthPrefixSize);
  QueuedFrame frame{.prefix_size = kLengthPrefixSize, .length = short_length};
  if (short_length == kLongPacketPrefix) {
    if (queue.size() - offset < kLengthPrefixSize + kLongLengthSize) {
      return std::nullopt;
    }
    uint32_t long_length = 0;
    std::memcpy(&long_length, queue.data() + offset + kLengthPrefixSize,
                kLongLengthSize);
    frame = {.prefix_size = kLengthPrefixSize + kLongLengthSize,
             .length = long_length};
  }
  if (queue.size() - offset - frame.prefix_size < frame.length) {
    return std::nullopt;
  }
  return frame;
}

size_t ClientSocket::WireHeaderSize(const size_t length) {
  return length >= kExtendedLengthMarker ? kExtendedHeaderSize : kHeaderSize;
}

size_t ClientSocket::EncodePending() {
  const uint8_t* src = flushing_.data();
  const size_t flushing_size = flushing_.size();
  const size_t max_reservable = write_buffer_.max_size() - write_buffer_.size();
  const std::span<const uint8_t> queue(src, flushing_size);
  size_t total_wire_bytes = 0;
  bool reserve_overflow = false;
  size_t scan = 0;
  while (const std::optional<QueuedFrame> frame =
             ReadQueuedFrame(queue, scan)) {
    const size_t wire_frame = WireHeaderSize(frame->length) + frame->length;
    if (wire_frame > max_reservable - total_wire_bytes) {
      reserve_overflow = true;
      break;
    }
    total_wire_bytes += wire_frame;
    scan += frame->prefix_size + frame->length;
  }
  if (!reserve_overflow && total_wire_bytes > 0) {
    write_buffer_.reserve(write_buffer_.size() + total_wire_bytes);
  }

  size_t packets = 0;
  size_t offset = 0;
  while (const std::optional<QueuedFrame> frame =
             ReadQueuedFrame(queue, offset)) {
    offset += frame->prefix_size;
    const size_t length = frame->length;
    const size_t header_size = WireHeaderSize(length);
    const uint16_t sequence = static_cast<uint16_t>(
        (impl_->send_iv[2] | (impl_->send_iv[3] << 8)) ^ kSendVersion);
    const size_t start = write_buffer_.size();
    write_buffer_.resize(start + header_size + length);
    uint8_t* out = write_buffer_.data() + start;
    out[0] = static_cast<uint8_t>(sequence);
    out[1] = static_cast<uint8_t>(sequence >> 8);
    if (header_size == kExtendedHeaderSize) {
      const auto marker =
          static_cast<uint16_t>(kExtendedLengthMarker ^ sequence);
      const auto masked_length = static_cast<uint32_t>(length ^ sequence);
      out[2] = static_cast<uint8_t>(marker);
      out[3] = static_cast<uint8_t>(marker >> 8);
      std::memcpy(out + kHeaderSize, &masked_length, kLongLengthSize);
    } else {
      const auto masked_length = static_cast<uint16_t>(length ^ sequence);
      out[2] = static_cast<uint8_t>(masked_length);
      out[3] = static_cast<uint8_t>(masked_length >> 8);
    }
    AesCipher::CryptCopy({out + header_size, length}, {src + offset, length},
                         impl_->send_iv);
    IgCipher::InnoHash(impl_->send_iv);
    offset += length;
    ++packets;
  }
  flushing_.clear();
  if (flushing_.capacity() > kRetainedBufferSize) {
    flushing_.shrink_to_fit();
  }
  return packets;
}

bool ClientSocket::MarkClosing() {
  SocketState state = state_.load(std::memory_order_acquire);
  while (state == SocketState::kOpen || state == SocketState::kPeerClosed) {
    const SocketState next = state == SocketState::kOpen ? SocketState::kClosing
                                                         : SocketState::kClosed;
    if (state_.compare_exchange_weak(state, next, std::memory_order_acq_rel,
                                     std::memory_order_acquire)) {
      return true;
    }
  }
  return false;
}

bool ClientSocket::MarkSocketClosed() {
  SocketState state = state_.load(std::memory_order_acquire);
  while (state == SocketState::kOpen || state == SocketState::kClosing) {
    const SocketState next = state == SocketState::kOpen
                                 ? SocketState::kPeerClosed
                                 : SocketState::kClosed;
    if (state_.compare_exchange_weak(state, next, std::memory_order_acq_rel,
                                     std::memory_order_acquire)) {
      return true;
    }
  }
  return false;
}

bool ClientSocket::socket_closed() const {
  const SocketState state = state_.load(std::memory_order_acquire);
  return state == SocketState::kClosed || state == SocketState::kPeerClosed;
}

void ClientSocket::Abort() {
  MarkClosing();
  CloseNow();
}

void ClientSocket::CloseNow() {
  if (!MarkSocketClosed()) {
    return;
  }
  {
    const std::scoped_lock lock(send_mutex_);
    send_closed_ = true;
    pending_.clear();
  }
  impl_->idle_timer.cancel();
  impl_->resume_timer.cancel();
  asio::error_code error;
  impl_->socket.shutdown(asio::ip::tcp::socket::shutdown_both, error);
  impl_->socket.close(error);
}

TcpServer::TcpServer(std::string name, IoContextPool& network_pool,
                     asio::io_context& handler_context, uint16_t port,
                     PacketHandler& handler, SocketOptions options)
    : name_(std::move(name)),
      network_pool_(network_pool),
      handler_context_(handler_context),
      port_(port),
      handler_(handler),
      options_(options),
      acceptor_(network_pool.Main()) {}

void TcpServer::Start() {
  const asio::ip::tcp::endpoint endpoint(ListenAddress(), port_);
  acceptor_.open(endpoint.protocol());
  acceptor_.set_option(asio::ip::tcp::acceptor::reuse_address(true));
  acceptor_.bind(endpoint);
  acceptor_.listen();
  util::LogInfo("[{}] Listening on {}:{}", name_,
                endpoint.address().to_string(), port_);
  asio::co_spawn(acceptor_.get_executor(), AcceptLoop(), asio::detached);
}

void TcpServer::Stop() {
  stopped_->store(true, std::memory_order_release);
  asio::dispatch(acceptor_.get_executor(), [this] {
    asio::error_code error;
    acceptor_.close(error);
  });
}

asio::awaitable<void> TcpServer::AcceptLoop() {
  while (acceptor_.is_open()) {
    asio::error_code error;
    asio::ip::tcp::socket socket = co_await acceptor_.async_accept(
        network_pool_.Next(), asio::redirect_error(asio::use_awaitable, error));
    if (error == asio::error::operation_aborted) {
      break;
    }
    if (error) {
      util::LogWarn("[{}] Accept failed: {}", name_, error.message());
      continue;
    }
    try {
      MakeClientSocket(std::move(socket), handler_context_, handler_, options_,
                       name_, stopped_)
          ->Start();
    } catch (...) {
      util::LogError("[{}] Setting up a connection threw: {}", name_,
                     DescribeException(std::current_exception()));
    }
  }
}

void LogUnhandledPacket(const std::string_view server_name,
                        const ClientSocket& socket, const uint16_t opcode,
                        const InPacket& packet) {
  const std::span<const uint8_t> payload = packet.unread();
  const std::span<const uint8_t> dumped =
      payload.first(std::min(payload.size(), kMaxDumpedBytes));
  const SocketProtocol protocol = socket.protocol();
  util::WriteLogLine(
      IsQuietOpcode(protocol, PacketDirection::kIn, opcode)
          ? util::LogLevel::kDebug
          : util::LogLevel::kWarn,
      std::format("[{}] [InPacket] Unhandled {} ({} bytes) from {}: {}{}",
                  server_name,
                  DescribeOpcode(protocol, PacketDirection::kIn, opcode),
                  payload.size(), socket.address(), util::HexDump(dumped),
                  dumped.size() < payload.size() ? " ..." : ""));
}

void CloseIfTruncated(const std::string_view server_name, ClientSocket& socket,
                      const uint16_t opcode, const InPacket& packet) {
  if (!packet.failed()) {
    return;
  }
  const std::span<const uint8_t> payload = packet.data();
  const std::span<const uint8_t> dumped =
      payload.first(std::min(payload.size(), kMaxDumpedBytes));
  util::LogWarn("[{}] [InPacket] Truncated {} ({} bytes) from {}: {}{}",
                server_name,
                DescribeOpcode(socket.protocol(), PacketDirection::kIn, opcode),
                payload.size(), socket.address(), util::HexDump(dumped),
                dumped.size() < payload.size() ? " ..." : "");
  socket.Close();
}

namespace {

asio::awaitable<void> SendStatsLoop(const std::chrono::seconds interval) {
  const char* console = std::getenv("LONEMS_SEND_STATS_CONSOLE");
  const util::LogLevel level =
      console != nullptr && std::string_view(console) == "1"
          ? util::LogLevel::kInfo
          : util::LogLevel::kDebug;
  asio::steady_timer timer(co_await asio::this_coro::executor);
  const auto seconds =
      static_cast<uint64_t>(std::max<int64_t>(interval.count(), 1));
  for (;;) {
    timer.expires_after(interval);
    asio::error_code error;
    co_await timer.async_wait(asio::redirect_error(asio::use_awaitable, error));
    if (error) {
      co_return;
    }
    const SendStats stats = ClientSocket::TakeSendStats();
    if (stats.flushes == 0 || !util::IsLogLevelEnabled(level)) {
      continue;
    }
    util::WriteLogLine(
        level,
        std::format("[Net] {} packets/s in {} flushes/s ({:.2f} packets, {} "
                    "bytes each), "
                    "{} flush posts/s",
                    stats.packets / seconds, stats.flushes / seconds,
                    static_cast<double>(stats.packets) /
                        static_cast<double>(stats.flushes),
                    stats.bytes / stats.flushes, stats.flush_posts / seconds));
  }
}

}  // namespace

void StartSendStatsLog(asio::io_context& context,
                       const std::chrono::seconds interval) {
  asio::co_spawn(context, SendStatsLoop(interval), asio::detached);
}

}  // namespace lonems::net

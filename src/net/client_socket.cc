#include "net/client_socket.h"

#include <algorithm>
#include <array>
#include <asio/as_tuple.hpp>
#include <asio/buffer.hpp>
#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/dispatch.hpp>
#include <asio/post.hpp>
#include <asio/redirect_error.hpp>
#include <asio/steady_timer.hpp>
#include <asio/this_coro.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <atomic>
#include <bit>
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
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packets/chat_socket/chat_socket_packet.h"
#include "net/packets/client_socket/client_socket_packet.h"
#include "util/buffer_pool.h"
#include "util/log.h"

namespace lonems::net {
namespace {

constexpr uint16_t kSendVersion = static_cast<uint16_t>(~kVersion);
constexpr uint8_t kLoginHandshakeTrailingByte = 0;
constexpr uint16_t kHandshakeLength =
    static_cast<uint16_t>(2 + 2 + kMinorVersion.size() + 4 + 4 + 1 + 1);
constexpr size_t kMaxDumpedBytes = 256;
constexpr size_t kCipherBatchSize = 8;

struct SendCounters {
  std::atomic<uint64_t> flushes = 0;
  std::atomic<uint64_t> packets = 0;
  std::atomic<uint64_t> bytes = 0;
  std::atomic<uint64_t> flush_posts = 0;
};

SendCounters g_send_counters;

Iv RandomIv() {
  thread_local std::mt19937 engine{std::random_device{}()};
  const uint32_t value = engine();
  return {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
          static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};
}

constexpr std::array kRedactedClientOpcodes = {
    opcode::Client::kCheckPassword,
    opcode::Client::kCheckPinCode,
    opcode::Client::kUpdatePinCode,
    opcode::Client::kDeleteCharacter,
    opcode::Client::kSelectCharacterWithRegisterSPW,
    opcode::Client::kSelectCharacterWithSPW};

constexpr std::array kRedactedChatClientOpcodes = {
    opcode::ChatClient::kLoginRequest};

bool IsRedactedClientOpcode(const SocketProtocol protocol,
                            const uint16_t value) {
  const auto matches = [value](const auto redacted) {
    return static_cast<int32_t>(redacted) == value;
  };
  return protocol == SocketProtocol::kChat
             ? std::ranges::any_of(kRedactedChatClientOpcodes, matches)
             : std::ranges::any_of(kRedactedClientOpcodes, matches);
}

enum class PacketDirection : uint8_t { kIn, kOut };

constexpr std::array kQuietClientOpcodes = {
    opcode::Client::kUserMove,         opcode::Client::kMobMove,
    opcode::Client::kNpcMove,          opcode::Client::kFamiliarMove,
    opcode::Client::kUserQuestRequest, opcode::Client::kPassiveskillInfoUpdate,
    opcode::Client::kMobApplyCtrl,     opcode::Client::kPrivateServerPacket,
    opcode::Client::kSummonedMove,     opcode::Client::kMobLiftingEnd};

constexpr std::array kQuietServerOpcodes = {
    opcode::Server::kUserMove,     opcode::Server::kMobMove,
    opcode::Server::kMobCtrlAck,   opcode::Server::kNpcMove,
    opcode::Server::kFamiliarMove, opcode::Server::kPrivateServerAuth,
    opcode::Server::kSummonedMove};

bool IsKeepAliveOpcode(const SocketProtocol protocol,
                       const PacketDirection direction, const uint16_t value) {
  if (protocol == SocketProtocol::kChat) {
    return direction == PacketDirection::kIn
               ? value == static_cast<uint16_t>(
                              std::to_underlying(opcode::ChatClient::kAliveAck))
               : value == static_cast<uint16_t>(std::to_underlying(
                              opcode::ChatServer::kAliveReq));
  }
  return direction == PacketDirection::kIn
             ? value == static_cast<uint16_t>(
                            std::to_underlying(opcode::Client::kAliveAck))
             : value == static_cast<uint16_t>(
                            std::to_underlying(opcode::Server::kAliveReq));
}

bool IsQuietOpcode(const SocketProtocol protocol,
                   const PacketDirection direction, const uint16_t value) {
  if (protocol == SocketProtocol::kChat) {
    return false;
  }
  const auto matches = [value](const auto quiet) {
    return static_cast<uint16_t>(std::to_underlying(quiet)) == value;
  };
  return direction == PacketDirection::kIn
             ? std::ranges::any_of(kQuietClientOpcodes, matches)
             : std::ranges::any_of(kQuietServerOpcodes, matches);
}

util::LogLevel PacketLogLevel(const SocketProtocol protocol,
                              const PacketDirection direction,
                              const uint16_t value) {
  return IsQuietOpcode(protocol, direction, value) ? util::LogLevel::kDebug
                                                   : util::LogLevel::kInfo;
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
  return protocol == SocketProtocol::kChat ? packets::chat_socket::AliveReq()
                                           : packets::client_socket::AliveReq();
}

void LogPacket(const std::string_view server_name,
               const SocketProtocol protocol, const PacketDirection direction,
               const std::string_view address,
               const std::span<const uint8_t> packet, const bool redact,
               const bool log_quiet) {
  if (packet.size() < sizeof(uint16_t)) {
    return;
  }
  uint16_t opcode = 0;
  std::memcpy(&opcode, packet.data(), sizeof(opcode));
  if (IsKeepAliveOpcode(protocol, direction, opcode) ||
      (!log_quiet && IsQuietOpcode(protocol, direction, opcode))) {
    return;
  }
  const std::span<const uint8_t> payload = packet.subspan(sizeof(opcode));
  const bool inbound = direction == PacketDirection::kIn;
  const std::string_view tag = inbound ? "[InPacket]" : "[OutPacket]";
  const std::string_view preposition = inbound ? "from" : "to";
  const std::string described = DescribeOpcode(protocol, direction, opcode);
  const util::LogLevel level = PacketLogLevel(protocol, direction, opcode);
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

ClientSocket::ClientSocket(asio::ip::tcp::socket socket,
                           asio::io_context& handler_context,
                           PacketHandler& handler, const SocketOptions& options,
                           std::string server_name,
                           std::shared_ptr<const std::atomic<bool>> stopped)
    : socket_(std::move(socket)),
      handler_context_(handler_context),
      handler_(handler),
      options_(options),
      server_name_(std::move(server_name)),
      stopped_(std::move(stopped)),
      send_iv_(RandomIv()),
      recv_iv_(RandomIv()),
      idle_timer_(socket_.get_executor()),
      last_receive_(std::chrono::steady_clock::now()),
      resume_timer_(socket_.get_executor()) {
  live_count_.fetch_add(1, std::memory_order_relaxed);
  asio::error_code error;
  const asio::ip::tcp::endpoint endpoint = socket_.remote_endpoint(error);
  address_ = error ? "unknown" : endpoint.address().to_string();
  socket_.set_option(asio::ip::tcp::no_delay(true), error);
  socket_.non_blocking(true, error);
}

ClientSocket::~ClientSocket() {
  util::BufferPool::Release(std::move(read_buffer_));
  util::BufferPool::Release(std::move(pending_));
  util::BufferPool::Release(std::move(write_buffer_));
  live_count_.fetch_sub(1, std::memory_order_relaxed);
}

void ClientSocket::Start() {
  asio::dispatch(socket_.get_executor(), [self = shared_from_this()] {
    self->SendHandshake();
    asio::post(self->handler_context_, [self] {
      if (!InvokeHandler(self->server_name_, self->address_, "connect",
                         [&self] { self->handler_.OnConnect(*self); })) {
        self->Close();
      }
    });
    asio::co_spawn(self->socket_.get_executor(), ReadLoop(self),
                   [self](const std::exception_ptr& exception) {
                     if (exception) {
                       self->OnReadLoopFailed(exception);
                     }
                   });
    asio::co_spawn(self->socket_.get_executor(), IdleLoop(self),
                   [self](const std::exception_ptr& exception) {
                     if (exception) {
                       util::LogError(
                           "[ClientSocket] Idle loop for {} threw: {}",
                           self->address_, DescribeException(exception));
                       self->closing_.store(true, std::memory_order_release);
                       self->CloseNow();
                     }
                   });
  });
}

void ClientSocket::OnReadLoopFailed(const std::exception_ptr& exception) {
  util::LogError("[ClientSocket] Read loop for {} threw: {}", address_,
                 DescribeException(exception));
  closing_.store(true, std::memory_order_release);
  CloseNow();
  PostClose();
}

void ClientSocket::PostClose() {
  asio::post(handler_context_, [self = shared_from_this()] {
    self->handler_closed_ = true;
    std::ignore = InvokeHandler(self->server_name_, self->address_, "close",
                                [&self] { self->handler_.OnClose(*self); });
  });
}

asio::awaitable<void> ClientSocket::IdleLoop(
    std::shared_ptr<ClientSocket> self) {
  constexpr auto kNoThrow = asio::as_tuple(asio::use_awaitable);
  const bool send_alive = self->options_.alive_interval.count() > 0;
  const auto check_interval = send_alive
                                  ? self->options_.alive_interval
                                  : std::max(self->options_.idle_timeout / 4,
                                             std::chrono::milliseconds(100));
  while (!self->closed_) {
    self->idle_timer_.expires_after(check_interval);
    co_await self->idle_timer_.async_wait(kNoThrow);
    if (self->closed_) {
      break;
    }
    if (std::chrono::steady_clock::now() - self->last_receive_ >
        self->options_.idle_timeout) {
      util::LogWarn("[ClientSocket] {} timed out after {} ms without a packet.",
                    self->address_, self->options_.idle_timeout.count());
      self->closing_.store(true, std::memory_order_release);
      self->CloseNow();
    } else if (send_alive) {
      self->SendPacket(AliveRequest(self->options_.protocol));
    }
  }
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
  if (options_.log_packets && packet.size() <= kMaxPacketSize) {
    LogPacket(server_name_, options_.protocol, PacketDirection::kOut, address_,
              packet, false, options_.log_quiet_packets);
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
      util::BufferPool::Release(std::move(pending_));
      closing_.store(true, std::memory_order_release);
      util::LogWarn(
          "[ClientSocket] {} is not reading; send queue passed {} bytes, "
          "disconnecting.",
          address_, max_pending);
      asio::post(socket_.get_executor(),
                 [self = shared_from_this()] { self->CloseNow(); });
      return;
    }
    if (pending_.capacity() == 0) {
      pending_ = util::BufferPool::Acquire();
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
      data.size() < sizeof(uint16_t) || data.size() > kMaxPacketSize) {
    return;
  }
  uint16_t opcode = 0;
  std::memcpy(&opcode, data.data(), sizeof(opcode));
  if (IsKeepAliveOpcode(options_.protocol, PacketDirection::kOut, opcode) ||
      (!options_.log_quiet_packets &&
       IsQuietOpcode(options_.protocol, PacketDirection::kOut, opcode))) {
    return;
  }
  LogPacket(server_name_, options_.protocol, PacketDirection::kOut,
            std::format("{} users", recipients), data, false,
            options_.log_quiet_packets);
}

void ClientSocket::Enqueue(const std::span<const uint8_t> packet) {
  if (packet.size() > kMaxPacketSize) {
    util::LogError(
        "[ClientSocket] Dropped a {} byte packet to {}: over the 16-bit length "
        "limit.",
        packet.size(), address_);
    return;
  }
  bool schedule_flush = false;
  {
    const std::scoped_lock lock(send_mutex_);
    if (send_closed_) {
      return;
    }
    if (pending_.size() + kLengthPrefixSize + packet.size() >
        options_.max_pending_bytes) {
      send_closed_ = true;
      util::BufferPool::Release(std::move(pending_));
      closing_.store(true, std::memory_order_release);
      util::LogWarn(
          "[ClientSocket] {} is not reading; send queue passed {} bytes, "
          "disconnecting.",
          address_, options_.max_pending_bytes);
      asio::post(socket_.get_executor(),
                 [self = shared_from_this()] { self->CloseNow(); });
      return;
    }
    if (pending_.capacity() == 0) {
      pending_ = util::BufferPool::Acquire();
    }
    const uint16_t length = static_cast<uint16_t>(packet.size());
    const size_t offset = pending_.size();
    pending_.resize(offset + kLengthPrefixSize + packet.size());
    std::memcpy(pending_.data() + offset, &length, kLengthPrefixSize);
    std::memcpy(pending_.data() + offset + kLengthPrefixSize, packet.data(),
                packet.size());
    if (!flush_scheduled_) {
      flush_scheduled_ = true;
      schedule_flush = true;
    }
  }
  if (schedule_flush) {
    ScheduleFlush();
  }
}

void ClientSocket::ScheduleFlush() {
  g_send_counters.flush_posts.fetch_add(1, std::memory_order_relaxed);
  asio::post(socket_.get_executor(),
             [self = shared_from_this()] { self->Flush(); });
}

SendStats ClientSocket::TakeSendStats() {
  const auto take = [](std::atomic<uint64_t>& counter) {
    return counter.exchange(0, std::memory_order_relaxed);
  };
  return SendStats{.flushes = take(g_send_counters.flushes),
                   .packets = take(g_send_counters.packets),
                   .bytes = take(g_send_counters.bytes),
                   .flush_posts = take(g_send_counters.flush_posts)};
}

void ClientSocket::Close() {
  if (closing_.exchange(true, std::memory_order_acq_rel)) {
    return;
  }
  asio::dispatch(socket_.get_executor(),
                 [self = shared_from_this()] { self->CloseNow(); });
}

asio::awaitable<void> ClientSocket::ReadLoop(
    std::shared_ptr<ClientSocket> self) {
  constexpr auto kNoThrow = asio::as_tuple(asio::use_awaitable);
  constexpr size_t kMaxFrameSize = kHeaderSize + kMaxPacketSize;
  util::Buffer& tail = self->read_buffer_;
  bool socket_exhausted = true;
  while (!self->closed_ && !self->closing()) {
    if (socket_exhausted) {
      auto [wait_error] = co_await self->socket_.async_wait(
          asio::ip::tcp::socket::wait_read, kNoThrow);
      if (wait_error) {
        if (!self->closed_) {
          self->closing_.store(true, std::memory_order_release);
        }
        break;
      }
      if (self->closed_ || self->closing()) {
        break;
      }
    }

    const size_t queue_limit = self->options_.max_queued_receive_bytes;
    const size_t drain_budget =
        std::clamp<size_t>(queue_limit, size_t{4096}, kMaxReadDrainBytes);

    util::Buffer scratch;
    size_t filled = tail.size();
    if (filled == 0) {
      scratch = util::BufferPool::Acquire();
      scratch.resize(drain_budget);
    } else if (tail.capacity() >= drain_budget) {
      scratch = std::move(tail);
      tail.clear();
      scratch.resize(std::max(scratch.size(), drain_budget));
    } else {
      scratch = util::BufferPool::Acquire();
      scratch.resize(
          std::max(drain_budget, std::min(kMaxFrameSize, std::bit_ceil(filled))));
      std::memcpy(scratch.data(), tail.data(), filled);
      util::BufferPool::Release(std::move(tail));
      tail.clear();
    }

    util::Buffer batch;
    size_t cycle_read = 0;
    asio::error_code read_error;
    bool protocol_valid = true;
    socket_exhausted = false;

    while (cycle_read < drain_budget && !self->closed_ && !self->closing()) {
      if (filled > scratch.size() / 2 && scratch.size() < kMaxFrameSize) {
        const size_t doubled = scratch.size() * 2;
        scratch.resize(doubled > kReadChunkSize ? kMaxFrameSize : doubled);
      }
      const size_t space = scratch.size() - filled;
      if (space == 0) {
        break;
      }
      const size_t read = self->socket_.read_some(
          asio::buffer(scratch.data() + filled, space), read_error);
      if (read > 0) {
        filled += read;
        cycle_read += read;
        const std::optional<size_t> consumed =
            self->DecodeReceived({scratch.data(), filled}, batch);
        if (!consumed) {
          protocol_valid = false;
          break;
        }
        const size_t remaining = filled - *consumed;
        if (remaining > 0 && *consumed > 0) {
          std::memmove(scratch.data(), scratch.data() + *consumed, remaining);
        }
        filled = remaining;
      }
      if (read_error) {
        if (read_error == asio::error::would_block ||
            read_error == asio::error::try_again) {
          socket_exhausted = true;
        }
        break;
      }
      if (read < space) {
        socket_exhausted = true;
        break;
      }
      if (self->queued_receive_bytes_.load(std::memory_order_relaxed) +
              batch.size() >
          queue_limit) {
        break;
      }
    }

    if (cycle_read > 0) {
      self->last_receive_ = std::chrono::steady_clock::now();
    }
    if (!batch.empty()) {
      if (self->dispatch_stopped() || self->closing()) {
        util::BufferPool::Release(std::move(batch));
      } else {
        self->DispatchBatch(std::move(batch));
      }
    }
    if (!protocol_valid) {
      util::BufferPool::Release(std::move(scratch));
      self->closing_.store(true, std::memory_order_release);
      break;
    }
    if (read_error && read_error != asio::error::would_block &&
        read_error != asio::error::try_again) {
      util::BufferPool::Release(std::move(scratch));
      if (read_error != asio::error::eof || filled != 0) {
        self->closing_.store(true, std::memory_order_release);
      }
      break;
    }

    if (filled == 0) {
      util::BufferPool::Release(std::move(scratch));
    } else if (filled <= kMaxSmallReadTail &&
               scratch.capacity() > kMaxSmallReadTail) {
      util::Buffer saved = util::BufferPool::Acquire();
      saved.resize(filled);
      std::memcpy(saved.data(), scratch.data(), filled);
      util::BufferPool::Release(std::move(scratch));
      tail = std::move(saved);
    } else {
      scratch.resize(filled);
      tail = std::move(scratch);
    }

    if (cycle_read > 0 &&
        self->queued_receive_bytes_.load(std::memory_order_relaxed) >
            queue_limit) {
      co_await WaitForHandler(self);
    } else if (!socket_exhausted) {
      co_await asio::post(self->socket_.get_executor(), kNoThrow);
    }
  }
  util::BufferPool::Release(std::move(tail));
  self->CloseNow();
  self->PostClose();
}

// Stops reading while the game thread is behind, so TCP pushes back on the
// client instead of queued batches growing without bound
asio::awaitable<void> ClientSocket::WaitForHandler(
    std::shared_ptr<ClientSocket> self) {
  constexpr auto kNoThrow = asio::as_tuple(asio::use_awaitable);
  constexpr auto kRecheckInterval = std::chrono::seconds(1);
  const size_t limit = self->options_.max_queued_receive_bytes;
  while (!self->closed_ && !self->closing() &&
         self->queued_receive_bytes_.load() > limit) {
    self->read_paused_.store(true);
    if (self->queued_receive_bytes_.load() <= limit) {
      self->read_paused_.store(false);
      break;
    }
    self->resume_timer_.expires_after(kRecheckInterval);
    co_await self->resume_timer_.async_wait(kNoThrow);
  }
}

void ClientSocket::OnBatchHandled(const size_t bytes) {
  const size_t remaining = queued_receive_bytes_.fetch_sub(bytes) - bytes;
  if (remaining <= options_.max_queued_receive_bytes &&
      read_paused_.exchange(false)) {
    asio::post(socket_.get_executor(),
               [self = shared_from_this()] { self->resume_timer_.cancel(); });
  }
}

std::optional<size_t> ClientSocket::DecodeReceived(
    const std::span<const uint8_t> received, util::Buffer& batch) {
  std::array<AesBatchFrame, kCipherBatchSize> batch_frames{};
  size_t batch_count = 0;
  size_t offset = 0;
  bool valid = true;
  uint8_t* out = nullptr;
  while (received.size() - offset >= kHeaderSize) {
    const uint8_t* header = received.data() + offset;
    const uint16_t version = static_cast<uint16_t>(
        (header[0] ^ recv_iv_[2]) | ((header[1] ^ recv_iv_[3]) << 8));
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
    if (out == nullptr) {
      const size_t base = batch.size();
      const size_t needed = base + (received.size() - offset);
      if (batch.capacity() == 0) {
        batch = util::BufferPool::Acquire();
      }
      if (batch.capacity() < needed) {
        batch.reserve(needed <= kReadChunkSize ? std::bit_ceil(needed)
                                               : needed);
      }
      batch.resize(needed);
      out = batch.data() + base;
    }
    std::memcpy(out, &length, kLengthPrefixSize);
    batch_frames[batch_count++] = AesBatchFrame{
        .src = header + kHeaderSize,
        .dst = out + kLengthPrefixSize,
        .length = length,
        .iv = recv_iv_,
    };
    IgCipher::InnoHash(recv_iv_);
    if (batch_count == kCipherBatchSize) {
      AesCipher::CryptBatch(batch_frames);
      batch_count = 0;
    }
    out += kLengthPrefixSize + length;
    offset += kHeaderSize + length;
  }
  if (batch_count > 0) {
    AesCipher::CryptBatch(
        std::span<const AesBatchFrame>(batch_frames.data(), batch_count));
  }
  if (out != nullptr) {
    batch.resize(static_cast<size_t>(out - batch.data()));
  }
  if (!valid) {
    return std::nullopt;
  }
  return offset;
}

void ClientSocket::DispatchBatch(util::Buffer batch) {
  queued_receive_bytes_.fetch_add(batch.size());
  asio::post(handler_context_, [self = shared_from_this(),
                                batch = std::move(batch)] mutable {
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
          const SocketProtocol protocol = self->options_.protocol;
          LogPacket(self->server_name_, protocol, PacketDirection::kIn,
                    self->address_, body,
                    IsRedactedClientOpcode(protocol, opcode),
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
  handshake.EncodeBuffer(recv_iv_);
  handshake.EncodeBuffer(send_iv_);
  handshake.Encode1(kLocale);
  handshake.Encode1(kLoginHandshakeTrailingByte);
  {
    const std::scoped_lock lock(send_mutex_);
    flush_scheduled_ = true;
  }
  const std::span<const uint8_t> bytes = handshake.data();
  if (write_buffer_.capacity() == 0) {
    write_buffer_ = util::BufferPool::Acquire();
  }
  write_buffer_.resize(bytes.size());
  std::memcpy(write_buffer_.data(), bytes.data(), bytes.size());
  asio::async_write(
      socket_, asio::buffer(write_buffer_),
      [self = shared_from_this()](asio::error_code error, size_t) {
        self->OnWriteDone();
        if (error) {
          util::BufferPool::Release(std::move(self->write_buffer_));
          self->closing_.store(true, std::memory_order_release);
          self->CloseNow();
          return;
        }
        self->Flush();
      });
}

void ClientSocket::Flush() {
  constexpr size_t kMaxSyncFlushRounds = 8;
  for (size_t round = 0; round < kMaxSyncFlushRounds; ++round) {
    util::Buffer flushing;
    {
      const std::scoped_lock lock(send_mutex_);
      if (send_closed_ || pending_.empty()) {
        flush_scheduled_ = false;
        if (pending_.capacity() > 0) {
          util::BufferPool::Release(std::move(pending_));
        }
        if (write_buffer_.capacity() > 0) {
          util::BufferPool::Release(std::move(write_buffer_));
        }
        return;
      }
      flushing.swap(pending_);
    }
    if (write_buffer_.capacity() == 0) {
      write_buffer_ = util::BufferPool::Acquire();
    }
    size_t packets = 0;
    try {
      packets = EncodePending(flushing);
    } catch (...) {
      util::BufferPool::Release(std::move(flushing));
      util::BufferPool::Release(std::move(write_buffer_));
      util::LogError("[ClientSocket] Encoding packets for {} threw: {}",
                     address_, DescribeException(std::current_exception()));
      closing_.store(true, std::memory_order_release);
      CloseNow();
      return;
    }
    util::BufferPool::Release(std::move(flushing));
    const size_t total_bytes = write_buffer_.size();
    g_send_counters.flushes.fetch_add(1, std::memory_order_relaxed);
    g_send_counters.packets.fetch_add(packets, std::memory_order_relaxed);
    g_send_counters.bytes.fetch_add(total_bytes, std::memory_order_relaxed);

    size_t written = 0;
    asio::error_code write_error;
    while (written < total_bytes) {
      const size_t sent = socket_.write_some(
          asio::buffer(write_buffer_.data() + written, total_bytes - written),
          write_error);
      written += sent;
      if (write_error || sent == 0) {
        break;
      }
    }
    if (written == total_bytes) {
      OnWriteDone();
      continue;
    }
    if (write_error && write_error != asio::error::would_block &&
        write_error != asio::error::try_again) {
      OnWriteDone();
      util::BufferPool::Release(std::move(write_buffer_));
      closing_.store(true, std::memory_order_release);
      CloseNow();
      return;
    }
    asio::async_write(
        socket_,
        asio::buffer(write_buffer_.data() + written, total_bytes - written),
        [self = shared_from_this()](asio::error_code error, size_t) {
          self->OnWriteDone();
          if (error) {
            util::BufferPool::Release(std::move(self->write_buffer_));
            self->closing_.store(true, std::memory_order_release);
            self->CloseNow();
            return;
          }
          self->Flush();
        });
    return;
  }
  asio::post(socket_.get_executor(),
             [self = shared_from_this()] { self->Flush(); });
}

void ClientSocket::OnWriteDone() {
  write_buffer_.clear();
  if (write_buffer_.capacity() > kRetainedBufferSize) {
    util::BufferPool::Release(std::move(write_buffer_));
  }
}

size_t ClientSocket::EncodePending(const util::Buffer& flushing) {
  const uint8_t* src = flushing.data();
  const size_t flushing_size = flushing.size();
  const size_t base_offset = write_buffer_.size();
  const size_t max_reservable = write_buffer_.max_size() - base_offset;
  size_t total_wire_bytes = 0;
  size_t valid_bytes = 0;
  size_t packets = 0;
  while (flushing_size - valid_bytes >= kLengthPrefixSize) {
    uint16_t length = 0;
    std::memcpy(&length, src + valid_bytes, kLengthPrefixSize);
    if (flushing_size - valid_bytes - kLengthPrefixSize < length) {
      break;
    }
    const size_t wire_frame = kHeaderSize + size_t{length};
    if (wire_frame > max_reservable - total_wire_bytes) {
      throw std::length_error("ClientSocket write_buffer_ size overflow");
    }
    total_wire_bytes += wire_frame;
    valid_bytes += kLengthPrefixSize + size_t{length};
    ++packets;
  }
  if (total_wire_bytes == 0) {
    return 0;
  }

  write_buffer_.resize(base_offset + total_wire_bytes);
  uint8_t* out = write_buffer_.data() + base_offset;
  std::array<AesBatchFrame, kCipherBatchSize> batch_frames{};
  size_t batch_count = 0;
  size_t offset = 0;
  while (offset < valid_bytes) {
    uint16_t length = 0;
    std::memcpy(&length, src + offset, kLengthPrefixSize);
    offset += kLengthPrefixSize;
    const uint16_t sequence = static_cast<uint16_t>(
        (send_iv_[2] | (send_iv_[3] << 8)) ^ kSendVersion);
    const uint16_t masked_length = static_cast<uint16_t>(length ^ sequence);
    out[0] = static_cast<uint8_t>(sequence);
    out[1] = static_cast<uint8_t>(sequence >> 8);
    out[2] = static_cast<uint8_t>(masked_length);
    out[3] = static_cast<uint8_t>(masked_length >> 8);
    batch_frames[batch_count++] = AesBatchFrame{
        .src = src + offset,
        .dst = out + kHeaderSize,
        .length = length,
        .iv = send_iv_,
    };
    IgCipher::InnoHash(send_iv_);
    if (batch_count == kCipherBatchSize) {
      AesCipher::CryptBatch(batch_frames);
      batch_count = 0;
    }
    offset += length;
    out += kHeaderSize + length;
  }
  if (batch_count > 0) {
    AesCipher::CryptBatch(
        std::span<const AesBatchFrame>(batch_frames.data(), batch_count));
  }
  return packets;
}

void ClientSocket::CloseNow() {
  if (closed_) {
    return;
  }
  closed_ = true;
  {
    const std::scoped_lock lock(send_mutex_);
    send_closed_ = true;
    util::BufferPool::Release(std::move(pending_));
  }
  idle_timer_.cancel();
  resume_timer_.cancel();
  asio::error_code error;
  socket_.shutdown(asio::ip::tcp::socket::shutdown_both, error);
  socket_.close(error);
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
  util::LogInfo("[{}] Listening on {}:{}.", name_,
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
      util::LogWarn("[{}] Accept failed: {}.", name_, error.message());
      continue;
    }
    try {
      std::make_shared<ClientSocket>(std::move(socket), handler_context_,
                                     handler_, options_, name_, stopped_)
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

namespace {

asio::awaitable<void> SendStatsLoop(const std::chrono::seconds interval) {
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
    if (stats.flushes == 0) {
      continue;
    }
    util::LogDebug(
        "[Net] {} packets/s in {} flushes/s ({:.2f} packets, {} bytes each), "
        "{} flush posts/s",
        stats.packets / seconds, stats.flushes / seconds,
        static_cast<double>(stats.packets) / static_cast<double>(stats.flushes),
        stats.bytes / stats.flushes, stats.flush_posts / seconds);
  }
}

}  // namespace

void StartSendStatsLog(asio::io_context& context,
                       const std::chrono::seconds interval) {
  asio::co_spawn(context, SendStatsLoop(interval), asio::detached);
}

}  // namespace lonems::net

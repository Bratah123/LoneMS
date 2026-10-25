#include "net/client_socket.h"

#include <algorithm>
#include <array>
#include <asio/as_tuple.hpp>
#include <asio/buffer.hpp>
#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/dispatch.hpp>
#include <asio/post.hpp>
#include <asio/read.hpp>
#include <asio/redirect_error.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "net/client_version.h"
#include "net/crypto.h"
#include "net/packet.h"
#include "util/buffer_pool.h"
#include "util/log.h"

namespace lonems::net {
namespace {

constexpr uint16_t kSendVersion = static_cast<uint16_t>(~kVersion);
constexpr uint16_t kHandshakeLength =
    static_cast<uint16_t>(2 + 2 + kMinorVersion.size() + 4 + 4 + 1);
constexpr size_t kMaxPacketSize = 0xFFFF;
constexpr size_t kMaxDumpedBytes = 256;

Iv RandomIv() {
  thread_local std::mt19937 engine{std::random_device{}()};
  const uint32_t value = engine();
  return {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
          static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};
}

}  // namespace

ClientSocket::ClientSocket(asio::ip::tcp::socket socket,
                           asio::io_context& handler_context,
                           PacketHandler& handler)
    : socket_(std::move(socket)),
      handler_context_(handler_context),
      handler_(handler),
      send_iv_(RandomIv()),
      recv_iv_(RandomIv()),
      pending_(util::BufferPool::Acquire()),
      flushing_(util::BufferPool::Acquire()),
      write_buffer_(util::BufferPool::Acquire()) {
  asio::error_code error;
  const asio::ip::tcp::endpoint endpoint = socket_.remote_endpoint(error);
  address_ = error ? "unknown" : endpoint.address().to_string();
  socket_.set_option(asio::ip::tcp::no_delay(true), error);
}

void ClientSocket::Start() {
  asio::dispatch(socket_.get_executor(), [self = shared_from_this()] {
    self->SendHandshake();
    asio::post(self->handler_context_, [self] { self->handler_.OnConnect(*self); });
    asio::co_spawn(self->socket_.get_executor(), ReadLoop(self), asio::detached);
  });
}

void ClientSocket::SendPacket(std::span<const uint8_t> packet) {
  if (packet.size() > kMaxPacketSize) {
    util::LogError("[ClientSocket] Dropped a {} byte packet to {}: over the 16-bit length limit.",
                   packet.size(), address_);
    return;
  }
  bool schedule_flush = false;
  {
    const std::scoped_lock lock(send_mutex_);
    if (send_closed_) {
      return;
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
    asio::post(socket_.get_executor(), [self = shared_from_this()] { self->Flush(); });
  }
}

void ClientSocket::Close() {
  asio::dispatch(socket_.get_executor(),
                 [self = shared_from_this()] { self->CloseNow(); });
}

asio::awaitable<void> ClientSocket::ReadLoop(std::shared_ptr<ClientSocket> self) {
  constexpr auto kNoThrow = asio::as_tuple(asio::use_awaitable);
  std::array<uint8_t, kHeaderSize> header;
  while (!self->closed_) {
    auto [header_error, header_read] =
        co_await asio::async_read(self->socket_, asio::buffer(header), kNoThrow);
    if (header_error) {
      break;
    }
    const Iv& iv = self->recv_iv_;
    const uint16_t version =
        static_cast<uint16_t>((header[0] ^ iv[2]) | ((header[1] ^ iv[3]) << 8));
    if (version != kVersion) {
      util::LogWarn("[ClientSocket] {} sent an invalid header (version {}).",
                    self->address_, version);
      break;
    }
    const uint16_t length = static_cast<uint16_t>(
        (header[0] ^ header[2]) | ((header[1] ^ header[3]) << 8));
    if (length < sizeof(uint16_t)) {
      util::LogWarn("[ClientSocket] {} sent a packet too short to hold an opcode.",
                    self->address_);
      break;
    }
    util::Buffer body = util::BufferPool::Acquire();
    body.resize(length);
    auto [body_error, body_read] =
        co_await asio::async_read(self->socket_, asio::buffer(body), kNoThrow);
    if (body_error) {
      util::BufferPool::Release(std::move(body));
      break;
    }
    AesCipher::Crypt(body, self->recv_iv_);
    IgCipher::InnoHash(self->recv_iv_);
    asio::post(self->handler_context_, [self, body = std::move(body)]() mutable {
      InPacket packet(body);
      self->handler_.OnPacket(*self, packet);
      util::BufferPool::Release(std::move(body));
    });
  }
  self->CloseNow();
  asio::post(self->handler_context_, [self] { self->handler_.OnClose(*self); });
}

void ClientSocket::SendHandshake() {
  OutPacket handshake;
  handshake.Encode2(kHandshakeLength);
  handshake.Encode2(kVersion);
  handshake.EncodeStr(kMinorVersion);
  handshake.EncodeBuffer(recv_iv_);
  handshake.EncodeBuffer(send_iv_);
  handshake.Encode1(kLocale);
  {
    const std::scoped_lock lock(send_mutex_);
    flush_scheduled_ = true;
  }
  const std::span<const uint8_t> bytes = handshake.data();
  write_buffer_.assign(bytes.begin(), bytes.end());
  asio::async_write(socket_, asio::buffer(write_buffer_),
                    [self = shared_from_this()](asio::error_code error, size_t) {
                      self->write_buffer_.clear();
                      if (error) {
                        self->CloseNow();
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
  EncodePending();
  asio::async_write(socket_, asio::buffer(write_buffer_),
                    [self = shared_from_this()](asio::error_code error, size_t) {
                      self->write_buffer_.clear();
                      if (error) {
                        self->CloseNow();
                        return;
                      }
                      self->Flush();
                    });
}

void ClientSocket::EncodePending() {
  size_t offset = 0;
  while (offset < flushing_.size()) {
    uint16_t length;
    std::memcpy(&length, flushing_.data() + offset, kLengthPrefixSize);
    offset += kLengthPrefixSize;
    const uint16_t sequence =
        static_cast<uint16_t>((send_iv_[2] | (send_iv_[3] << 8)) ^ kSendVersion);
    const uint16_t masked_length = static_cast<uint16_t>(length ^ sequence);
    const size_t start = write_buffer_.size();
    write_buffer_.resize(start + kHeaderSize + length);
    uint8_t* out = write_buffer_.data() + start;
    out[0] = static_cast<uint8_t>(sequence);
    out[1] = static_cast<uint8_t>(sequence >> 8);
    out[2] = static_cast<uint8_t>(masked_length);
    out[3] = static_cast<uint8_t>(masked_length >> 8);
    std::memcpy(out + kHeaderSize, flushing_.data() + offset, length);
    AesCipher::Crypt({out + kHeaderSize, length}, send_iv_);
    IgCipher::InnoHash(send_iv_);
    offset += length;
  }
  flushing_.clear();
}

void ClientSocket::CloseNow() {
  if (closed_) {
    return;
  }
  closed_ = true;
  {
    const std::scoped_lock lock(send_mutex_);
    send_closed_ = true;
    pending_.clear();
  }
  asio::error_code error;
  socket_.shutdown(asio::ip::tcp::socket::shutdown_both, error);
  socket_.close(error);
}

TcpServer::TcpServer(std::string name, IoContextPool& network_pool,
                     asio::io_context& handler_context, uint16_t port,
                     PacketHandler& handler)
    : name_(std::move(name)),
      network_pool_(network_pool),
      handler_context_(handler_context),
      port_(port),
      handler_(handler),
      acceptor_(network_pool.Main()) {}

void TcpServer::Start() {
  const asio::ip::tcp::endpoint endpoint(asio::ip::tcp::v4(), port_);
  acceptor_.open(endpoint.protocol());
  acceptor_.set_option(asio::ip::tcp::acceptor::reuse_address(true));
  acceptor_.bind(endpoint);
  acceptor_.listen();
  util::LogInfo("[{}] Listening on port {}.", name_, port_);
  asio::co_spawn(acceptor_.get_executor(), AcceptLoop(), asio::detached);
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
    std::make_shared<ClientSocket>(std::move(socket), handler_context_, handler_)
        ->Start();
  }
}

void LogUnhandledPacket(std::string_view server_name, const ClientSocket& socket,
                        uint16_t opcode, const InPacket& packet) {
  const std::span<const uint8_t> payload = packet.unread();
  const std::span<const uint8_t> dumped =
      payload.first(std::min(payload.size(), kMaxDumpedBytes));
  util::LogInfo("[{}] Unhandled opcode 0x{:04X} ({} bytes) from {}: {}{}",
                server_name, opcode, payload.size(), socket.address(),
                util::HexDump(dumped), dumped.size() < payload.size() ? " ..." : "");
}

}  // namespace lonems::net

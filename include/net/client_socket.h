#ifndef LONEMS_NET_CLIENT_SOCKET_H_
#define LONEMS_NET_CLIENT_SOCKET_H_

#include <asio/awaitable.hpp>
#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>

#include "net/crypto.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "util/buffer_pool.h"

namespace lonems::net {

class ClientSocket;

class PacketHandler {
 public:
  virtual ~PacketHandler() = default;
  virtual void OnConnect(ClientSocket& socket) = 0;
  virtual void OnPacket(ClientSocket& socket, InPacket& packet) = 0;
  virtual void OnClose(ClientSocket& socket) = 0;
};

class ClientSocket : public std::enable_shared_from_this<ClientSocket> {
 public:
  ClientSocket(asio::ip::tcp::socket socket, asio::io_context& handler_context,
               PacketHandler& handler);

  ClientSocket(const ClientSocket&) = delete;
  ClientSocket& operator=(const ClientSocket&) = delete;

  void Start();
  void SendPacket(std::span<const uint8_t> packet);
  void SendPacket(const OutPacket& packet) { SendPacket(packet.data()); }
  void Close();

  const std::string& address() const { return address_; }

 private:
  static constexpr size_t kHeaderSize = 4;
  static constexpr size_t kLengthPrefixSize = 2;

  static asio::awaitable<void> ReadLoop(std::shared_ptr<ClientSocket> self);

  void SendHandshake();
  void Flush();
  void EncodePending();
  void CloseNow();

  asio::ip::tcp::socket socket_;
  asio::io_context& handler_context_;
  PacketHandler& handler_;
  std::string address_;
  Iv send_iv_;
  Iv recv_iv_;

  std::mutex send_mutex_;
  util::Buffer pending_;
  bool flush_scheduled_ = false;
  bool send_closed_ = false;

  util::Buffer flushing_;
  util::Buffer write_buffer_;
  bool closed_ = false;
};

class TcpServer {
 public:
  TcpServer(std::string name, IoContextPool& network_pool,
            asio::io_context& handler_context, uint16_t port,
            PacketHandler& handler);

  TcpServer(const TcpServer&) = delete;
  TcpServer& operator=(const TcpServer&) = delete;

  void Start();

  const std::string& name() const { return name_; }
  uint16_t port() const { return port_; }

 private:
  asio::awaitable<void> AcceptLoop();

  std::string name_;
  IoContextPool& network_pool_;
  asio::io_context& handler_context_;
  uint16_t port_;
  PacketHandler& handler_;
  asio::ip::tcp::acceptor acceptor_;
};

void LogUnhandledPacket(std::string_view server_name, const ClientSocket& socket,
                        uint16_t opcode, const InPacket& packet);

}  // namespace lonems::net

#endif  // LONEMS_NET_CLIENT_SOCKET_H_

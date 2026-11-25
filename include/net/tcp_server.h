#ifndef LONEMS_NET_TCP_SERVER_H_
#define LONEMS_NET_TCP_SERVER_H_

#include <asio/awaitable.hpp>
#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

#include "net/client_socket.h"
#include "net/io_context_pool.h"

namespace lonems::net {

[[nodiscard]] std::shared_ptr<ClientSocket> MakeClientSocket(
    asio::ip::tcp::socket socket, asio::io_context& handler_context,
    PacketHandler& handler, const SocketOptions& options,
    std::string server_name = {},
    std::shared_ptr<const std::atomic<bool>> stopped = nullptr);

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

}  // namespace lonems::net

#endif  // LONEMS_NET_TCP_SERVER_H_

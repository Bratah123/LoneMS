#ifndef LONEMS_SERVER_CASH_SHOP_CASH_SHOP_SERVER_H_
#define LONEMS_SERVER_CASH_SHOP_CASH_SHOP_SERVER_H_

#include <asio/io_context.hpp>

#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "server/client_table.h"
#include "user/user.h"

namespace lonems::server {

class CashShopServer : public net::PacketHandler {
 public:
  using Client = user::User;

  CashShopServer(net::IoContextPool& network_pool,
                 net::IoContextPool& game_pool);

  void Start();
  void StopNetwork();

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

 private:
  asio::io_context& game_context_;
  ClientTable<user::User> users_;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CASH_SHOP_CASH_SHOP_SERVER_H_

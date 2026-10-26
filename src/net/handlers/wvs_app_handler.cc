#include <string_view>
#include <utility>

#include "client/client_environment.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/cash_shop_server.h"
#include "server/channel_server.h"
#include "server/login_server.h"
#include "util/log.h"

namespace lonems::server {

namespace {

template <typename Client>
void OnUpdateClientEnvironment(std::string_view server_name, Client& client,
                               net::InPacket& packet) {
  client::ClientEnvironment environment;
  environment.Decode(packet);
  if (packet.failed()) {
    util::LogWarn("[{}] {} sent a malformed client environment.", server_name,
                  client.socket().address());
    return;
  }
  client.set_client_environment(std::move(environment));
}

}  // namespace

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kUpdateClientEnvironment) {
  OnUpdateClientEnvironment("LoginServer", client, packet);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUpdateClientEnvironment) {
  OnUpdateClientEnvironment("ChannelServer", client, packet);
}

LONEMS_PACKET_HANDLER(CashShopServer,
                      opcode::Client::kUpdateClientEnvironment) {
  OnUpdateClientEnvironment("CashShopServer", client, packet);
}

}  // namespace lonems::server

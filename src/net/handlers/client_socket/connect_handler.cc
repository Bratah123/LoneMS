#include <cstdint>

#include "net/client_socket.h"
#include "net/client_version.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "server/login/login_server.h"
#include "util/log.h"

namespace lonems::server {

namespace {

void OnPermissionRequest(const std::string_view server_name,
                         net::ClientSocket& socket, net::InPacket& packet) {
  const uint8_t locale = packet.Decode1();
  const uint16_t version = packet.Decode2();
  const uint16_t minor_version = packet.Decode2();
  if (packet.failed() || locale != net::kLocale || version != net::kVersion ||
      minor_version != net::kMinorVersionNumber) {
    util::LogWarn(
        "[{}] {} sent a bad permission request (locale {}, version {}.{}).",
        server_name, socket.address(), locale, version, minor_version);
    socket.Close();
  }
}

}  // namespace

LONEMS_SOCKET_PACKET_HANDLER(LoginServer, opcode::Client::kPermissionRequest) {
  OnPermissionRequest("LoginServer", socket, packet);
}

LONEMS_SOCKET_PACKET_HANDLER(ChannelServer,
                             opcode::Client::kPermissionRequest) {
  OnPermissionRequest("ChannelServer", socket, packet);
}

LONEMS_SOCKET_PACKET_HANDLER(CashShopServer,
                             opcode::Client::kPermissionRequest) {
  OnPermissionRequest("CashShopServer", socket, packet);
}

LONEMS_SOCKET_PACKET_HANDLER(LoginServer,
                             opcode::Client::kSecurityClientLocale) {}

LONEMS_SOCKET_PACKET_HANDLER(ChannelServer,
                             opcode::Client::kSecurityClientLocale) {}

LONEMS_SOCKET_PACKET_HANDLER(CashShopServer,
                             opcode::Client::kSecurityClientLocale) {}

}  // namespace lonems::server

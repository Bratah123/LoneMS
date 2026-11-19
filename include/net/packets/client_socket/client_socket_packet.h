#ifndef LONEMS_NET_PACKETS_CLIENT_SOCKET_CLIENT_SOCKET_PACKET_H_
#define LONEMS_NET_PACKETS_CLIENT_SOCKET_CLIENT_SOCKET_PACKET_H_

#include <array>
#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::client_socket {

[[nodiscard]] uint32_t PrivateServerAuthKey(uint32_t request);

[[nodiscard]] OutPacket PrivateServerAuth(uint32_t request);

[[nodiscard]] OutPacket CheckAliveAck();

// get_dest_server_name 0x63FE40 (KMST DEST_SERVER_*). It only names the stage
enum class DestServerType : uint32_t {
  kGamePvE = 0,
  kGamePvP = 1,
  kCashShop = 2,
  kGameIndun = 3,
  kSocial = 4,
  kHub = 5,
  kCashShopFromHub = 6,
  kItc = 7,
};

// CClientSocket::OnMigrateCommand 0x60EB70: reconnect to address and port
[[nodiscard]] OutPacket MigrateCommand(const std::array<uint8_t, 4>& address,
                                       uint16_t port,
                                       DestServerType dest_server_type);

}  // namespace lonems::net::packets::client_socket

#endif  // LONEMS_NET_PACKETS_CLIENT_SOCKET_CLIENT_SOCKET_PACKET_H_

#ifndef LONEMS_NET_PACKETS_CLIENT_SOCKET_PACKET_H_
#define LONEMS_NET_PACKETS_CLIENT_SOCKET_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::client_socket {

[[nodiscard]] uint32_t PrivateServerAuthKey(uint32_t request);

[[nodiscard]] OutPacket PrivateServerAuth(uint32_t request);

[[nodiscard]] OutPacket AliveReq();

}  // namespace lonems::net::packets::client_socket

#endif  // LONEMS_NET_PACKETS_CLIENT_SOCKET_PACKET_H_

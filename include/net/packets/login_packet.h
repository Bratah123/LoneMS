#ifndef LONEMS_NET_PACKETS_LOGIN_PACKET_H_
#define LONEMS_NET_PACKETS_LOGIN_PACKET_H_

#include "net/packet.h"
#include "world/world_information.h"

namespace lonems::net::packets::login {

[[nodiscard]] net::OutPacket AuthServer(bool use_auth_server);

[[nodiscard]] net::OutPacket WorldInformation(
    const world::WorldInformation& world);

[[nodiscard]] net::OutPacket WorldInformationEnd();

}  // namespace lonems::net::packets::login

#endif  // LONEMS_NET_PACKETS_LOGIN_PACKET_H_

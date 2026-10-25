#include "net/packets/login_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"
#include "world/world_information.h"

namespace lonems::net::packets::login {

namespace {

constexpr uint8_t kWorldInformationEndId = 0xFF;

}  // namespace

net::OutPacket AuthServer(const bool use_auth_server) {
  net::OutPacket packet(net::opcode::Server::kAuthServer);
  packet.Encode1(use_auth_server ? 1 : 0);
  return packet;
}

net::OutPacket WorldInformation(const world::WorldInformation& world) {
  net::OutPacket packet(net::opcode::Server::kWorldInformation);
  world.Encode(packet);
  return packet;
}

net::OutPacket WorldInformationEnd() {
  net::OutPacket packet(net::opcode::Server::kWorldInformation);
  packet.Encode1(kWorldInformationEndId);
  packet.Encode1(0);
  return packet;
}

}  // namespace lonems::net::packets::login

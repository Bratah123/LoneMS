#include "net/packets/login_packet.h"

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::login {

net::OutPacket AuthServer(const bool use_auth_server) {
  net::OutPacket packet(net::opcode::Server::kAuthServer);
  packet.Encode1(use_auth_server ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::login

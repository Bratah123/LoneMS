#include "net/packets/client_socket_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::client_socket {

// KMST OnPrivateServerAuth 0x6E9D80: accepts (thread id ^ 0x86) ^ its opcode.
uint32_t PrivateServerAuthKey(uint32_t request) {
  return request ^
         static_cast<uint32_t>(net::opcode::Server::kPrivateServerAuth);
}

net::OutPacket PrivateServerAuth(uint32_t request) {
  net::OutPacket packet(net::opcode::Server::kPrivateServerAuth);
  packet.Encode4(PrivateServerAuthKey(request));
  return packet;
}

net::OutPacket AliveReq() {
  return net::OutPacket(net::opcode::Server::kAliveReq);
}

}  // namespace lonems::net::packets::client_socket

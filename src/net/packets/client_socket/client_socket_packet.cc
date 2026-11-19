#include "net/packets/client_socket/client_socket_packet.h"

#include <array>
#include <cstdint>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::client_socket {

namespace {

// CClientSocket::OnMigrateCommand 0x60EB70 disconnects (0x21000002) on 0
constexpr uint8_t kMigrateCommandSuccess = 1;

}  // namespace

// KMST OnPrivateServerAuth 0x6E9D80: accepts (thread id ^ 0x86) ^ its opcode
uint32_t PrivateServerAuthKey(const uint32_t request) {
  return request ^ std::to_underlying(opcode::Server::kPrivateServerAuth);
}

OutPacket PrivateServerAuth(const uint32_t request) {
  OutPacket packet(opcode::Server::kPrivateServerAuth);
  packet.Encode4(PrivateServerAuthKey(request));
  return packet;
}

OutPacket CheckAliveAck() { return OutPacket(opcode::Server::kCheckAliveAck); }

// The address u32 is copied into sin_addr as is, so the bytes go in order
OutPacket MigrateCommand(const std::array<uint8_t, 4>& address,
                         const uint16_t port,
                         const DestServerType dest_server_type) {
  OutPacket packet(opcode::Server::kMigrateCommand);
  packet.Encode1(kMigrateCommandSuccess);
  packet.EncodeBuffer(address);
  packet.Encode2(port);
  packet.Encode4(std::to_underlying(dest_server_type));
  return packet;
}

}  // namespace lonems::net::packets::client_socket

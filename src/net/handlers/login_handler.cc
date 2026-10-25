#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/login_packet.h"
#include "server/login_server.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kUseAuthServer) {
  socket.SendPacket(net::packets::login::AuthServer(false));
}

}  // namespace lonems::server

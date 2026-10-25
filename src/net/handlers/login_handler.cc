#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/login_packet.h"
#include "server/login_server.h"
#include "world/world.h"

namespace lonems::server {

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kUseAuthServer) {
  socket.SendPacket(net::packets::login::AuthServer(false));
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kWorldRequest) {
  for (const world::World& world : server.worlds()) {
    socket.SendPacket(
        net::packets::login::WorldInformation(world.MakeWorldInformation()));
  }
  socket.SendPacket(net::packets::login::WorldInformationEnd());
}

}  // namespace lonems::server

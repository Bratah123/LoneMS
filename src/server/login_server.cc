#include "server/login_server.h"

#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include "db/database.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/server_config.h"
#include "util/log.h"
#include "world/world_information.h"

namespace lonems::server {

namespace {

std::vector<world::WorldInformation> MakeWorldInformation() {
  std::vector<world::WorldInformation> worlds;
  worlds.reserve(kWorldCount);
  for (uint8_t world_id = 0; world_id < kWorldCount; ++world_id) {
    world::WorldInformation& world = worlds.emplace_back();
    world.world_id = world_id;
    world.name = std::string(kWorldNames[world_id]);
    world.channels.reserve(kChannelsPerWorld);
    for (uint8_t channel_id = 0; channel_id < kChannelsPerWorld; ++channel_id) {
      world::ChannelItem& channel = world.channels.emplace_back();
      channel.name = std::format("{}-{}", world.name, channel_id + 1);
      channel.world_id = world_id;
      channel.channel_id = channel_id;
    }
  }
  return worlds;
}

}  // namespace

LoginServer::LoginServer(net::IoContextPool& network_pool,
                         net::IoContextPool& game_pool, db::Database& database)
    : game_context_(game_pool.Next()),
      database_(database),
      worlds_(MakeWorldInformation()),
      tcp_server_("LoginServer", network_pool, game_context_, kLoginPort,
                  *this) {}

void LoginServer::Start() {
  net::PacketHandlerRegistry<LoginServer>::Instance().LogRegistrations(
      tcp_server_.name());
  tcp_server_.Start();
}

void LoginServer::OnConnect(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void LoginServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

void LoginServer::OnClose(net::ClientSocket& socket) {
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server

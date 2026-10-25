#include <asio/signal_set.hpp>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <memory>
#include <thread>
#include <vector>

#include "db/connection.h"
#include "db/database.h"
#include "net/client_version.h"
#include "net/crypto.h"
#include "net/io_context_pool.h"
#include "server/cash_shop_server.h"
#include "server/channel_server.h"
#include "server/login_server.h"
#include "server/server_config.h"
#include "util/log.h"
#include "world/channel.h"
#include "world/world.h"
#include "wz/game_data.h"

namespace {

namespace db = lonems::db;
namespace net = lonems::net;
namespace server = lonems::server;
namespace util = lonems::util;
namespace world = lonems::world;
namespace wz = lonems::wz;

int Run() {
  const size_t hardware_threads = std::thread::hardware_concurrency();
  net::IoContextPool network_pool("Network",
                                  server::NetworkThreadCount(hardware_threads));
  net::IoContextPool game_pool("Game",
                               server::GameThreadCount(hardware_threads));
  util::LogInfo(
      "LoneMS v{}.{} starting: {} network threads, {} game threads, AES-NI {}.",
      net::kVersion, net::kMinorVersion, network_pool.size(), game_pool.size(),
      net::AesCipher::UsesAesNi() ? "on" : "off");

  const wz::GameData game_data(wz::WzConfig::FromEnvironment());

  db::Database database(db::DbConfig::FromEnvironment(),
                        server::kDatabaseConnectionCount);

  const std::vector<world::World> worlds = world::MakeWorlds();

  server::LoginServer login_server(network_pool, game_pool, database, worlds);
  login_server.Start();

  std::vector<std::unique_ptr<server::ChannelServer>> channel_servers;
  channel_servers.reserve(size_t{server::kWorldCount} *
                          server::kChannelsPerWorld);
  for (const world::World& world : worlds) {
    for (const world::Channel& channel : world.channels()) {
      channel_servers.push_back(std::make_unique<server::ChannelServer>(
          network_pool, game_pool, channel));
      channel_servers.back()->Start();
    }
  }

  server::CashShopServer cash_shop_server(network_pool, game_pool);
  cash_shop_server.Start();

  asio::signal_set signals(network_pool.Main(), SIGINT, SIGTERM);
  signals.async_wait([&](const asio::error_code&, int) {
    util::LogInfo("Shutting down.");
    network_pool.Stop();
    game_pool.Stop();
  });

  database.Start();
  game_pool.Start();
  network_pool.Start();
  network_pool.Join();
  game_pool.Join();
  database.Shutdown();
  return EXIT_SUCCESS;
}

}  // namespace

int main() {
  try {
    return Run();
  } catch (const std::exception& exception) {
    util::LogError("LoneMS failed to start: {}", exception.what());
    return EXIT_FAILURE;
  }
}

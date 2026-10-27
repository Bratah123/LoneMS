#include <asio/signal_set.hpp>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>

#include "db/connection.h"
#include "db/database.h"
#include "net/client_version.h"
#include "net/crypto.h"
#include "net/io_context_pool.h"
#include "script/binding/declarations.h"
#include "script/script_library.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "server/login/login_server.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/server_config.h"
#include "util/log.h"
#include "world/channel.h"
#include "world/party/party_service.h"
#include "world/world.h"
#include "wz/game_data.h"

namespace {

namespace db = lonems::db;
namespace net = lonems::net;
namespace party = lonems::world::party;
namespace script = lonems::script;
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

  script::ScriptLibrary script_library(
      script::ScriptLibrary::RootFromEnvironment());
  const script::ScriptLoadResult scripts = script_library.Load();
  for (const script::ScriptLoadError& error : scripts.errors) {
    util::LogError("[Script] {}: {}", error.path, error.message);
  }
  if (!scripts.errors.empty()) {
    throw std::runtime_error("scripts failed to compile");
  }
  util::LogInfo("Scripts: {} scripts and {} modules compiled from {}.",
                scripts.snapshot->scripts.size(),
                scripts.snapshot->modules.size(),
                script_library.root().generic_string());

  db::Database database(db::DbConfig::FromEnvironment(),
                        server::kDatabaseConnectionCount);

  const std::vector<world::World> worlds = world::MakeWorlds();
  server::AccountSessions sessions;
  server::MigrationRegistry migrations(sessions, database);

  party::PartyServices parties;
  for (const world::World& world : worlds) {
    static_cast<void>(parties.Add(game_pool.Next(), database,
                                  static_cast<uint8_t>(world.world_id())));
  }
  migrations.set_on_game_ticket_abandoned(
      [&parties](const server::MigrationTicket& ticket) {
        if (party::PartyService* service =
                parties.Find(static_cast<uint8_t>(ticket.target.world_id))) {
          service->OnUserLeave(ticket.character_id);
        }
      });

  server::LoginServer login_server(network_pool, game_pool, database, worlds,
                                   sessions, migrations, parties);
  login_server.Start();

  std::vector<std::unique_ptr<server::ChannelServer>> channel_servers;
  channel_servers.reserve(size_t{server::kWorldCount} *
                          server::kChannelsPerWorld);
  for (const world::World& world : worlds) {
    for (const world::Channel& channel : world.channels()) {
      channel_servers.push_back(std::make_unique<server::ChannelServer>(
          network_pool, game_pool, world, channel, sessions, migrations,
          database, *parties.Find(static_cast<uint8_t>(world.world_id())),
          scripts.snapshot));
      channel_servers.back()->Start();
    }
  }

  server::CashShopServer cash_shop_server(network_pool, game_pool);
  cash_shop_server.Start();

  asio::signal_set signals(network_pool.Main(), SIGINT, SIGTERM);
  signals.async_wait([&](const asio::error_code&, int) {
    util::LogInfo("Shutting down.");
    login_server.StopNetwork();
    cash_shop_server.StopNetwork();
    for (const std::unique_ptr<server::ChannelServer>& channel_server :
         channel_servers) {
      channel_server->StopNetwork();
    }
    for (const std::unique_ptr<server::ChannelServer>& channel_server :
         channel_servers) {
      channel_server->Shutdown();
    }
    migrations.ExpireAll();
    parties.Drain();
    game_pool.Stop();
    network_pool.Stop();
  });

  parties.Start();
  database.Start();
  game_pool.Start();
  network_pool.Start();
  network_pool.Join();
  game_pool.Join();
  migrations.ExpireAll();
  database.Shutdown();
  return EXIT_SUCCESS;
}

}  // namespace

int main(const int argc, char** argv) {
  const std::span<char*> arguments(argv, static_cast<size_t>(argc));
  try {
    if (arguments.size() > 1 &&
        std::string_view(arguments[1]) == "--emit-script-types") {
      script::WriteDeclarationFiles(
          script::ScriptLibrary::RootFromEnvironment() / "types");
      return EXIT_SUCCESS;
    }
    util::OpenLogFile(util::LogDirectoryFromEnvironment());
    util::InstallCrashLogging();
    return Run();
  } catch (const std::exception& exception) {
    util::LogError("LoneMS failed to start: {}", exception.what());
    return EXIT_FAILURE;
  }
}

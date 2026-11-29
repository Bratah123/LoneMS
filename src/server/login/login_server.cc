#include "server/login/login_server.h"

#include <asio/error_code.hpp>
#include <asio/post.hpp>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "account/account.h"
#include "db/database.h"
#include "game/alba/alba.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/alba_reward_library.h"
#include "server/login/login_client.h"
#include "server/migration/account_sessions.h"
#include "server/migration/migration.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "util/log.h"
#include "world/world.h"

namespace lonems::server {

LoginServer::LoginServer(net::IoContextPool& network_pool,
                         net::IoContextPool& game_pool, db::Database& database,
                         PasswordHasher& password_hasher,
                         std::span<const world::World> worlds,
                         AccountSessions& sessions,
                         MigrationRegistry& migrations,
                         world::party::PartyServices& parties)
    : game_pool_(game_pool),
      game_context_(game_pool.Next()),
      database_(database),
      password_hasher_(password_hasher),
      worlds_(worlds),
      sessions_(sessions),
      migrations_(migrations),
      parties_(parties),
      alba_rewards_(std::make_shared<const game::alba::AlbaRewardTable>()),
      sweep_timer_(game_context_),
      tcp_server_("LoginServer", network_pool, game_context_,
                  GetServerSettings().login_port, *this,
                  net::SocketOptions{
                      .idle_timeout = kIdleTimeout,
                      .alive_interval = kAliveInterval,
                      .log_packets = LogPacketsEnabled(),
                      .log_quiet_packets = LogMovementPacketsEnabled()}) {}

void LoginServer::set_alba_reward_library(AlbaRewardLibrary& library) {
  alba_rewards_ = library.current();
  library.Subscribe(
      game_context_,
      [this](std::shared_ptr<const game::alba::AlbaRewardTable> rewards) {
        alba_rewards_ = std::move(rewards);
      });
}

void LoginServer::Start() {
  net::PacketHandlerRegistry<LoginServer>::Instance().LogRegistrations(
      tcp_server_.name());
  tcp_server_.Start();
  ScheduleSweep();
  sessions_.AddCloser([this](const uint32_t account_id) {
    asio::post(game_context_, [this, account_id] {
      clients_.ForEach([account_id](const LoginClient& client) {
        const account::Account* account = client.account();
        if (account != nullptr && account->id() == account_id) {
          util::LogInfo("[LoginServer] Closing account {} on request.",
                        account_id);
          client.socket().Close();
        }
      });
    });
  });
}

void LoginServer::StopNetwork() { tcp_server_.Stop(); }

size_t LoginServer::Shutdown() {
  const auto shutdown_now = [this] -> size_t {
    stopped_ = true;
    sweep_timer_.cancel();
    std::vector<std::shared_ptr<net::ClientSocket>> sockets;
    sockets.reserve(clients_.size());
    clients_.ForEach([&sockets](const LoginClient& client) {
      sockets.push_back(client.socket().shared_from_this());
    });
    for (const std::shared_ptr<net::ClientSocket>& socket : sockets) {
      try {
        OnClose(*socket);
      } catch (const std::exception& error) {
        util::LogError("[{}] Closing {} at shutdown threw: {}",
                       tcp_server_.name(), socket->address(), error.what());
      } catch (...) {
        util::LogError("[{}] Closing {} at shutdown threw.", tcp_server_.name(),
                       socket->address());
      }
      socket->Close();
    }
    return sockets.size();
  };
  if (game_context_.get_executor().running_in_this_thread() ||
      !game_pool_.started() || game_context_.stopped()) {
    return shutdown_now();
  }
  std::promise<size_t> done;
  asio::post(game_context_,
             [&shutdown_now, &done] { done.set_value(shutdown_now()); });
  return done.get_future().get();
}

void LoginServer::ScheduleSweep() {
  if (stopped_) {
    return;
  }
  sweep_timer_.expires_after(kMigrationSweepInterval);
  sweep_timer_.async_wait([this](const asio::error_code& error) {
    if (error || stopped_) {
      return;
    }
    migrations_.Sweep(MigrationClock::now());
    ScheduleSweep();
  });
}

std::optional<SessionId> LoginServer::TryClaimAccount(
    const uint32_t account_id) {
  std::optional<SessionId> session = sessions_.TryClaim(account_id);
  if (!session && migrations_.AbandonUntaken(account_id)) {
    session = sessions_.TryClaim(account_id);
  }
  return session;
}

void LoginServer::ReleaseAccount(LoginClient& client) {
  const account::Account* account = client.account();
  if (const std::optional<SessionId> session = client.session();
      account != nullptr && session) {
    sessions_.Release(account->id(), *session);
    client.state() = LoginConnected{};
  }
}

void LoginServer::OnConnect(net::ClientSocket& socket) {
  if (stopped_) {
    socket.Close();
    return;
  }
  clients_.Attach(socket,
                  std::make_shared<LoginClient>(socket.shared_from_this()));
  util::LogInfo("[{}] {} connected.", tcp_server_.name(), socket.address());
}

void LoginServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  if (stopped_) {
    return;
  }
  net::DispatchPacket(*this, tcp_server_.name(), socket, packet);
}

void LoginServer::OnClose(net::ClientSocket& socket) {
  if (const auto client = clients_.Detach(socket)) {
    if (const auto* migrating = std::get_if<LoginMigrating>(&client->state())) {
      migrations_.OnIssuerClosed(migrating->character_id, migrating->session);
    }
    ReleaseAccount(*client);
  }
  util::LogInfo("[{}] {} disconnected.", tcp_server_.name(), socket.address());
}

}  // namespace lonems::server

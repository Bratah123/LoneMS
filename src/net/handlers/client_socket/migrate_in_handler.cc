#include <asio/post.hpp>
#include <memory>
#include <optional>
#include <utility>
#include <variant>

#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "server/migration/migration.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

std::optional<MigrationTarget> TargetFor(const ChannelServer& server,
                                         const MigrateInRequest& /*request*/) {
  return server.migration_target();
}

std::optional<MigrationTarget> TargetFor(const CashShopServer& server,
                                         const MigrateInRequest& request) {
  return server.migration_target(request);
}

void Enter(ChannelServer& server,
           const std::shared_ptr<net::ClientSocket>& socket,
           MigrationTicket ticket) {
  server.EnterGame(socket, std::move(ticket));
}

void Enter(CashShopServer& server,
           const std::shared_ptr<net::ClientSocket>& socket,
           MigrationTicket ticket) {
  server.EnterCashShop(socket, std::move(ticket));
}

template <typename Server>
MigrationResume ResumeOn(Server& server,
                         const std::weak_ptr<net::ClientSocket>& weak) {
  return [&server, weak](MigrationTicket ticket) {
    asio::post(server.game_context(),
               [&server, weak, ticket = std::move(ticket)] mutable {
                 const std::shared_ptr<net::ClientSocket> socket = weak.lock();
                 if (socket == nullptr) {
                   server.migrations().Abandon(std::move(ticket));
                   return;
                 }
                 Enter(server, socket, std::move(ticket));
               });
  };
}

// CClientSocket::OnConnect migrate branch 0x6110FF, for a channel or the shop
template <typename Server>
void HandleMigrateIn(Server& server, net::ClientSocket& socket,
                     net::InPacket& packet) {
  if (socket.context<user::User>() != nullptr) {
    util::LogWarn("[{}] {} sent MigrateIn twice.", server.name(),
                  socket.address());
    return;
  }
  MigrateInRequest request;
  request.Decode(packet);
  if (packet.failed()) {
    socket.Close();
    return;
  }
  const std::optional<MigrationTarget> target = TargetFor(server, request);
  if (!target) {
    util::LogWarn("[{}] MigrateIn of character {} from {} names world {}.",
                  server.name(), request.character_id, socket.address(),
                  request.world_id);
    socket.Close();
    return;
  }
  const std::shared_ptr<net::ClientSocket> shared = socket.shared_from_this();
  MigrationTake taken = server.migrations().Take(
      request, *target, ResumeOn(server, shared), MigrationClock::now());
  if (auto* ticket = std::get_if<MigrationTicket>(&taken)) {
    Enter(server, shared, std::move(*ticket));
    return;
  }
  if (const auto* rejected = std::get_if<MigrationRejected>(&taken)) {
    util::LogWarn("[{}] MigrateIn of character {} from {} refused: {}.",
                  server.name(), request.character_id, socket.address(),
                  rejected->reason);
    socket.Close();
  }
}

}  // namespace

LONEMS_SOCKET_PACKET_HANDLER(ChannelServer, opcode::Client::kMigrateIn) {
  HandleMigrateIn(server, socket, packet);
}

LONEMS_SOCKET_PACKET_HANDLER(CashShopServer, opcode::Client::kMigrateIn) {
  HandleMigrateIn(server, socket, packet);
}

}  // namespace lonems::server

#include <asio/post.hpp>
#include <memory>
#include <utility>
#include <variant>

#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/migration/migration.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

MigrationResume ResumeOnChannel(ChannelServer& server,
                                const std::weak_ptr<net::ClientSocket>& weak) {
  return [&server, weak](MigrationTicket ticket) {
    asio::post(server.game_context(),
               [&server, weak, ticket = std::move(ticket)] mutable {
                 const std::shared_ptr<net::ClientSocket> socket = weak.lock();
                 if (socket == nullptr) {
                   server.migrations().Abandon(std::move(ticket));
                   return;
                 }
                 server.EnterGame(socket, std::move(ticket));
               });
  };
}

}  // namespace

LONEMS_SOCKET_PACKET_HANDLER(ChannelServer, opcode::Client::kMigrateIn) {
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
  const std::shared_ptr<net::ClientSocket> shared = socket.shared_from_this();
  MigrationTake taken = server.migrations().Take(
      request, server.migration_target(), ResumeOnChannel(server, shared),
      MigrationClock::now());
  if (auto* ticket = std::get_if<MigrationTicket>(&taken)) {
    server.EnterGame(shared, std::move(*ticket));
    return;
  }
  if (const auto* rejected = std::get_if<MigrationRejected>(&taken)) {
    util::LogWarn("[{}] MigrateIn of character {} from {} refused: {}.",
                  server.name(), request.character_id, socket.address(),
                  rejected->reason);
    socket.Close();
  }
}

}  // namespace lonems::server

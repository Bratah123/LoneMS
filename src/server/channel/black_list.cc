#include "server/channel/black_list.h"

#include <asio/io_context.hpp>
#include <optional>
#include <string_view>

#include "account/account.h"
#include "db/character_repository.h"
#include "db/database.h"
#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/black_list_packet.h"
#include "server/channel/channel_server.h"
#include "user/social/user_friends.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using net::packets::wvs_context::BlackListResult;

BlackListResult BlackListLookupResult(
    const db::Result<std::optional<db::BlackListTargetRow>>& found) {
  if (!found || !found->has_value()) {
    return BlackListResult::kRequestFailed;
  }
  if (((*found)->grade_code & account::kGradeCodeAdmin) != 0) {
    return BlackListResult::kAdminTarget;
  }
  return BlackListResult::kInsertDone;
}

}  // namespace

void RequestBlackListInsert(ChannelServer& server, user::User& user,
                            const std::string_view target_ign) {
  if (!user.friends().BeginBlackListInsert(target_ign)) {
    return;
  }
  game::character::RecordName name;
  name.assign(target_ign);
  server.database().Run(
      user.character_id(), server.game_context().get_executor(),
      [name, world_id =
                 user.character_data().world_id()](db::Connection& connection) {
        return db::FindBlackListTarget(connection, name.view(), world_id);
      },
      [weak = user.weak_from_this()](
          const db::Result<std::optional<db::BlackListTargetRow>>& found) {
        const auto player = weak.lock();
        if (!player || player->socket().closing() ||
            player->socket().handler_closed()) {
          return;
        }
        if (!found) {
          util::LogWarn("[BlackList] Character {} lookup failed: {}",
                        player->character_id(), found.error().message);
        }
        const BlackListResult result = BlackListLookupResult(found);
        player->friends().FinishBlackListInsert(
            result, result == BlackListResult::kInsertDone
                        ? (*found)->name.view()
                        : std::string_view{});
      });
}

}  // namespace lonems::server

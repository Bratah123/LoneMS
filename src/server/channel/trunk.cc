#include "server/channel/trunk.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "db/connection.h"
#include "db/database.h"
#include "db/trunk_repository.h"
#include "game/field/field.h"
#include "game/field/pool/npc_pool.h"
#include "game/npc/npc.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/character_save.h"
#include "user/inventory/user_trunk.h"
#include "user/migration/user_save.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/npc_info.h"

namespace lonems::server {

void OpenTrunk(ChannelServer& server, user::User& user,
               const int32_t npc_template_id) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t npc_object_id = user.conversation().selected_npc_object_id();
  const game::npc::Npc* npc = field->npc_pool().Find(npc_object_id);
  const wz::NpcTemplate* source =
      wz::NpcInfo::Get().GetNpcTemplate(npc_template_id);
  if (npc == nullptr || npc->template_id() != npc_template_id ||
      source == nullptr) {
    util::LogDebug("[Trunk] {} is not at npc {}", user.character_id(),
                   npc_template_id);
    return;
  }
  const std::optional<uint64_t> load =
      user.trunk().BeginTrunkLoad({.npc_template_id = npc_template_id,
                                   .npc_object_id = npc_object_id,
                                   .cost_get = source->trunk_get(),
                                   .cost_put = source->trunk_put()});
  if (!load) {
    return;
  }
  const uint32_t account_id = user.account_id();
  const uint8_t world_id = user.character_data().world_id();
  server.database().Run(
      user.character_id(), server.game_context().get_executor(),
      [account_id, world_id](db::Connection& connection) {
        return connection.Transaction(
            [&] { return db::LoadTrunk(connection, account_id, world_id); });
      },
      [&server, weak = user.weak_from_this(),
       load = *load](db::Result<db::TrunkRows> rows) {
        net::RunForClient(server.name(), weak, [&](user::User& loaded) {
          if (!rows) {
            util::LogError("[Trunk] Load of account {} failed: {}",
                           loaded.account_id(), rows.error().message);
          }
          loaded.trunk().FinishTrunkLoad(load, rows ? &*rows : nullptr);
        });
      });
}

void SaveTrunkMove(ChannelServer& server, user::User& user,
                   const std::optional<user::TrunkReply>& reply) {
  if (!reply) {
    return;
  }
  const uint64_t edit_seq = user.trunk().BeginTrunkSave();
  user::SaveCharacter(
      server.database(), server.game_context().get_executor(),
      user.save().SnapshotCharacterData(std::chrono::steady_clock::now()),
      [&server, weak = user.weak_from_this(), edit_seq,
       reply = *reply](const bool committed) {
        net::RunForClient(server.name(), weak, [&](user::User& saved) {
          saved.trunk().FinishTrunkSave(reply, edit_seq, committed);
        });
      });
}

}  // namespace lonems::server

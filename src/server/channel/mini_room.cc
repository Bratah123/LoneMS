#include "server/channel/mini_room.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/database.h"
#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/mini_room/shop/entrusted_shop.h"
#include "user/character_save.h"
#include "user/migration/user_save.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

struct SavedUser {
  std::weak_ptr<user::User> user;
  uint64_t edit_seq = 0;
};

}  // namespace

void SaveMiniRoom(ChannelServer& server, const game::field::Field& field,
                  std::optional<game::mini_room::MiniRoomSave> save) {
  if (!save) {
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  std::vector<user::CharacterSnapshot> snapshots;
  std::vector<SavedUser> saved;
  for (const uint32_t character_id :
       std::span(save->character_ids).first(save->character_count)) {
    user::User* user = field.user_pool().Find(character_id);
    if (user == nullptr) {
      continue;
    }
    saved.push_back({.user = user->weak_from_this(),
                     .edit_seq = user->mini_room().BeginMiniRoomSave()});
    snapshots.push_back(user->save().SnapshotCharacterData(now));
  }
  std::shared_ptr<const game::mini_room::EntrustedShopSnapshot> shop;
  if (save->shop) {
    shop = std::make_shared<const game::mini_room::EntrustedShopSnapshot>(
        std::move(*save->shop));
  }
  user::SaveCharacters(
      server.database(), save->shard_key, server.game_context().get_executor(),
      std::move(snapshots),
      [shop](db::Connection& connection) -> db::Status {
        return shop != nullptr ? WriteShop(connection, *shop) : db::Status{};
      },
      [&server, saved = std::move(saved), shop,
       shard_key = save->shard_key](const bool committed) {
        if (!committed) {
          util::LogError("[MiniRoom] Save on {} failed", shard_key);
          if (shop != nullptr) {
            RetryStoreWrite(server, shard_key, shop);
          }
        }
        for (const SavedUser& entry : saved) {
          net::RunForClient(server.name(), entry.user, [&](user::User& user) {
            user.mini_room().FinishMiniRoomSave(entry.edit_seq, committed);
          });
        }
      });
}

}  // namespace lonems::server

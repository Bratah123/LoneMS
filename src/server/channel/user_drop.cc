#include "server/channel/user_drop.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/item/item_slot.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/character_save.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

void DropAfterSave(ChannelServer& server, user::User& user,
                   std::optional<game::item::ItemSlot> item,
                   const int32_t meso) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    user.ReturnFailedDrop(item, meso);
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  user::SaveCharacter(
      server.database(), server.game_context().get_executor(),
      user.SnapshotCharacterData(now),
      [&server, weak = user.weak_from_this(), key = field->key(),
       position = user.position(), character_id = user.character_id(),
       item = std::move(item), meso](const bool committed) mutable {
        if (!committed) {
          bool returned = false;
          net::RunForClient(server.name(), weak, [&](user::User& dropper) {
            if (!dropper.socket().handler_closed()) {
              dropper.ReturnFailedDrop(item, meso);
              returned = true;
            }
          });
          if (!returned) {
            util::LogError("[Drop] Save of {} failed, its drop is lost",
                           character_id);
          }
          return;
        }
        game::field::Field* target = server.field_manager().Find(key);
        if (target == nullptr ||
            !target->DropFromCharacter(std::move(item), meso, character_id,
                                       position.x, position.y,
                                       std::chrono::steady_clock::now())) {
          util::LogWarn("[Drop] Field {} lost the drop of {}", key.field_id,
                        character_id);
        }
      });
}

}  // namespace lonems::server

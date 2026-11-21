#include "server/channel/user_drop.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/item/item_slot.h"
#include "net/packet_handler.h"
#include "net/packets/user/user_packet.h"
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

void DropCashItem(ChannelServer& server, user::User& user,
                  const int32_t item_id, const int32_t position,
                  const int64_t sn, const int32_t count) {
  using net::packets::user::ChatLogType;
  using net::packets::user::UserChatMsg;
  if (user.save_in_flight()) {
    user.socket().SendPacket(
        UserChatMsg(ChatLogType::kSystem,
                    "Please try again when your character finishes saving."));
    return;
  }
  const auto plan = user.PlanCashItemDrop(item_id, position, sn, count);
  if (!plan) {
    user.socket().SendPacket(UserChatMsg(ChatLogType::kSystem, plan.error()));
    return;
  }
  // A logout or migration during the save must carry the still-owned item
  user.MarkDirty();
  const uint64_t edit_seq = user.BeginSave();
  auto snapshot = user.SnapshotCharacterData(std::chrono::steady_clock::now());
  const auto& remove = plan->operations().front();
  snapshot.character->mutable_inventory(remove.tab).Remove(remove.position);
  const uint64_t save_seq = snapshot.save_seq;
  auto charges = snapshot.cash_charges;
  user::SaveCharacter(
      server.database(), server.game_context().get_executor(),
      std::move(snapshot),
      [&server, weak = user.weak_from_this(), field_key = user.field_key(),
       key = user.field()->key(), edit_seq, save_seq, item_id, position, sn,
       count, charges = std::move(charges)](const bool committed) {
        net::RunForClient(server.name(), weak, [&](user::User& dropper) {
          if (committed) {
            dropper.mutable_account().ForgetCashCharges(charges);
          }
          if (!dropper.in_field() || dropper.socket().handler_closed()) {
            dropper.FinishSave(edit_seq, false);
            return;
          }
          const auto current =
              dropper.PlanCashItemDrop(item_id, position, sn, count);
          const bool latest = dropper.character_data().save_seq() == save_seq;
          const bool publish = committed && current && latest &&
                               dropper.field_key() == field_key &&
                               dropper.field()->key() == key;
          dropper.FinishSave(edit_seq, publish);
          if (!publish) {
            if (latest) {
              user::SaveCharacter(server.database(),
                                  dropper.SnapshotCharacterData(
                                      std::chrono::steady_clock::now()));
            }
            dropper.socket().SendPacket(
                UserChatMsg(ChatLogType::kSystem,
                            "The cash item was not dropped. Please check your "
                            "inventory and try again."));
            return;
          }
          const auto& op = current->operations().front();
          auto item = dropper.character_data()
                          .inventory(op.tab)
                          .Find(op.position)
                          ->item;
          dropper.ApplyInventoryChange(*current, false);
          dropper.field()->DropFromCharacter(
              std::move(item), 0, dropper.character_id(), dropper.position().x,
              dropper.position().y, std::chrono::steady_clock::now(), sn);
        });
      });
}

}  // namespace lonems::server

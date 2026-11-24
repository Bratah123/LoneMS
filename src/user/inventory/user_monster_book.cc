#include "user/inventory/user_monster_book.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/combat/attack_handler.h"
#include "game/constants/mob/monster_book_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "game/monster_book/monster_book.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/monster_book_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/item_info.h"
#include "wz/monster_book_info.h"

namespace lonems::user {

namespace {}  // namespace

bool UserMonsterBook::PickUpMonsterCard(const int32_t item_id,
                                        const bool excl_request_sent) {
  const wz::MonsterBookInfo& book = wz::MonsterBookInfo::Get();
  const wz::MonsterCard* card = book.GetCard(item_id);
  if (card == nullptr) {
    util::LogWarn("[MonsterBook] {} picked up {}, which is not a card.",
                  user_.character_id(), item_id);
    if (excl_request_sent) {
      user_.inventory().ApplyInventoryChange({}, true);
    }
    return false;
  }
  if (game::monster_book::GetCount(user_.character_data(), item_id) >=
      game::constants::kMonsterCardMaxCount) {
    if (excl_request_sent) {
      user_.socket().SendPacket(
          net::packets::wvs_context::MonsterBookSetCardRefused());
      user_.inventory().ApplyInventoryChange({}, true);
    }
    return false;
  }
  user_.mutable_character_data().mutable_records().monster_book_cards.push_back(
      {.card_id =
           static_cast<uint16_t>(item_id - game::constants::kMonsterCardIdBase),
       .count = game::constants::kMonsterCardMaxCount});
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::wvs_context::MonsterBookSetCard(
      item_id, game::constants::kMonsterCardMaxCount));
  if (excl_request_sent) {
    user_.inventory().ApplyInventoryChange({}, true);
  }
  // Type 18 gives the mCardGet sound, type 28 the book its path cannot find
  user_.socket().SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kMonsterBookCardGet));
  user_.socket().SendPacket(net::packets::user::UserEffectLocalAvatarOriented(
      game::constants::kMonsterCardGetEffectPath));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(
        net::packets::user::UserEffectRemote(
            user_.character_id(),
            net::packets::user::UserEffectType::kMonsterBookCardGet),
        &user_);
    user_.field()->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteAvatarOriented(
            user_.character_id(), game::constants::kMonsterCardGetEffectPath),
        &user_);
  }

  int64_t exp = 0;
  bool completed = false;
  for (const uint16_t set_index : card->sets) {
    const wz::MonsterBookSet& set = book.sets()[set_index];
    if (game::monster_book::IsSetComplete(user_.character_data(), set)) {
      exp += set.exp;
      completed = true;
    }
  }
  if (completed) {
    static_cast<void>(user_.stat().IncExp(exp, true));
    RefreshCodexEquip(true);
  }
  return true;
}

void UserMonsterBook::SelectMonsterBookSet(
    const int32_t set_id, const std::chrono::steady_clock::time_point now) {
  if (now - last_monster_book_request_ <
      game::constants::kMonsterBookRequestInterval) {
    return;
  }
  last_monster_book_request_ = now;
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  if (set_id == ex.monster_book_selected_set_id ||
      !game::monster_book::CanSelectCompletedSet(user_.character_data(),
                                                 set_id)) {
    util::LogDebug("[MonsterBook] {} cannot select set {}.",
                   user_.character_id(), set_id);
    return;
  }
  ex.monster_book_selected_set_id = set_id;
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::wvs_context::MonsterBookSelectSetResult(set_id));
  RefreshCodexEquip(true);
}

void UserMonsterBook::OnMonsterBookTutorialShown(const uint32_t mode) {
  if (mode != game::constants::kMonsterCardTutorialMode &&
      mode != game::constants::kMonsterBookSetTutorialMode) {
    return;
  }
  const uint16_t quest_id =
      mode == game::constants::kMonsterCardTutorialMode
          ? game::constants::kMonsterCardTutorialQuestId
          : game::constants::kMonsterBookSetTutorialQuestId;
  if (user_.character_data().GetQuest(quest_id) !=
      game::constants::kMonsterBookTutorialShown) {
    user_.quests().SetQuestRecord(quest_id,
                                  game::constants::kMonsterBookTutorialShown);
  }
}

void UserMonsterBook::SyncMonsterBook(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_monster_book_request_ <
      game::constants::kMonsterBookRequestInterval) {
    return;
  }
  last_monster_book_request_ = now;
  using game::inventory::InventoryError;
  const int32_t score =
      game::monster_book::CalculateCompletedSetScore(user_.character_data());
  const uint32_t granted =
      game::monster_book::GetGrantedMedalBits(user_.character_data());
  uint32_t bits = granted;
  for (const wz::MonsterBookMedal& medal :
       wz::MonsterBookInfo::Get().medals()) {
    if (medal.min_score > score) {
      break;
    }
    if ((bits & medal.bit) != 0) {
      continue;
    }
    const std::array<ItemDelta, 1> gain{
        ItemDelta{.item_id = medal.item_id, .count = 1}};
    const std::optional<InventoryError> error =
        user_.inventory().ExchangeItems(gain, 0, true);
    if (error == InventoryError::kInventoryFull) {
      user_.socket().SendPacket(
          net::packets::wvs_context::MonsterBookMedalInventoryFull());
      break;
    }
    if (error && error != InventoryError::kOnlyItem) {
      util::LogWarn("[MonsterBook] {} medal {} refused: {}.",
                    user_.character_id(), medal.item_id,
                    static_cast<int>(std::to_underlying(*error)));
      break;
    }
    bits |= medal.bit;
  }
  if (bits != granted) {
    user_.quests().SetQuestRecord(game::constants::kMonsterBookMedalQuestId,
                                  std::to_string(bits));
  }
}

bool UserMonsterBook::TakeMonsterBookMobInfoRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_monster_book_mob_info_ <
      game::constants::kMonsterBookMobInfoInterval) {
    return false;
  }
  last_monster_book_mob_info_ = now;
  return true;
}

bool UserMonsterBook::ActivateMonsterBookSet(const int32_t set_id) {
  const wz::MonsterBookSet* set = wz::MonsterBookInfo::Get().GetSet(set_id);
  if (set == nullptr || !set->deactivated) {
    return false;
  }
  auto& activated = user_.mutable_character_data()
                        .mutable_records()
                        .monster_book_activated_sets;
  const auto id = static_cast<uint16_t>(set_id);
  if (std::ranges::contains(
          activated, id, &game::character::MonsterBookSetActivation::set_id)) {
    return false;
  }
  activated.push_back({.set_id = id});
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::wvs_context::MonsterBookSetActivationResult(set_id));
  RefreshCodexEquip(true);
  return true;
}

void UserMonsterBook::RefreshCodexEquip(const bool send) {
  const wz::ItemTemplate* source =
      wz::ItemInfo::Get().GetItem(game::constants::kCodexItemId);
  if (source == nullptr) {
    return;
  }
  game::inventory::Inventory& equips =
      user_.mutable_character_data().mutable_inventory(
          game::inventory::InventoryType::kEquip);
  const game::inventory::InventoryItem* slot =
      equips.Find(game::constants::kCodexPosition);
  const auto* current =
      slot != nullptr ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                      : nullptr;
  // LP 137 cannot fill an empty slot, so a late equip waits for the next enter
  if (current == nullptr && send) {
    return;
  }
  const std::optional<int64_t> sn = current != nullptr
                                        ? std::optional(current->sn)
                                        : user_.inventory().TakeSerialNumber();
  if (!sn) {
    util::LogWarn("[MonsterBook] {} has no Codex: no item serial left.",
                  user_.character_id());
    return;
  }
  game::item::ItemSlotEquip codex =
      game::monster_book::BuildCodexEquip(user_.character_data(), *source, *sn);
  if (current != nullptr &&
      game::monster_book::IsSameCodexEquip(*current, codex)) {
    return;
  }
  equips.Put({.position = game::constants::kCodexPosition,
              .sn = *sn,
              .item = std::move(codex)});
  user_.MarkDirty();
  if (!send) {
    return;
  }
  user_.socket().SendPacket(
      net::packets::wvs_context::MonsterBookCodexEquipUpdate(
          game::constants::kCodexPosition,
          equips.Find(game::constants::kCodexPosition)->item));
  user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
  if (const uint64_t clamped = user_.stat().ClampHpMpToMax(); clamped != 0) {
    user_.stat().SendStatChanged(clamped);
  }
}

UserMonsterBook::UserMonsterBook(User& user) : user_(user) {}

}  // namespace lonems::user

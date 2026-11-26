#include <algorithm>
#include <chrono>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/profession/item_pot_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/profession/item_pot.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/item_pot_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/profession/user_profession.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/item_pot_life_info.h"
#include "wz/string_info.h"

namespace lonems::user {

namespace {

namespace pc = game::constants::profession;
namespace profession = game::profession;
using game::character::ItemPotSlot;
using game::inventory::InventoryType;
using pc::ItemPotState;

std::vector<ItemPotSlot>& PotSlots(User& user) {
  return user.mutable_character_data().mutable_records().item_pot_slots;
}

void SendItemPotChat(const User& user, const std::string_view text) {
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

std::string_view LifeName(const int32_t life_id) {
  const wz::ItemPotLife* life = wz::ItemPotLifeInfo::Get().Find(life_id);
  return life != nullptr
             ? wz::StringInfo::Get().GetItemName(life->consume_item_id)
             : std::string_view{};
}

std::optional<int16_t> ItemPotPosition(const uint32_t position) {
  if (position == 0 || position > std::numeric_limits<int16_t>::max()) {
    return std::nullopt;
  }
  return static_cast<int16_t>(position);
}

bool IsPotSlotIndex(const uint32_t pot_slot) {
  return pot_slot >= pc::kFirstItemPotSlot && pot_slot <= pc::kMaxItemPotSlot;
}

void InsertPotSlot(std::vector<ItemPotSlot>& slots, const ItemPotSlot& slot) {
  slots.insert(
      std::ranges::upper_bound(slots, slot.slot, {}, &ItemPotSlot::slot), slot);
}

// CWvsContext::RequestIncItemPotLifeSatiety 0x17217D0 food checks
int32_t ItemPotFoodLevel(const game::item::ItemSlot& item,
                         const wz::ItemTemplate& source,
                         const InventoryType tab) {
  const int32_t item_id = source.item_id();
  if (game::item::Base(item).IsCashItem() || game::item::IsProtected(item) ||
      game::item::Base(item).date_expire != 0 ||
      source.expire_on_logout() != 0 || game::item::IsMedalItem(item_id) ||
      game::item::IsSocketBlockedRing(item_id) ||
      game::item::IsAndroidItem(item_id) ||
      game::item::IsMachineHeart(item_id) ||
      game::item::IsUnbreakableSubWeapon(item_id)) {
    return 0;
  }
  if (tab == InventoryType::kEquip) {
    const wz::EquipItem* equip = wz::ItemInfo::Get().GetEquipItem(source);
    return equip != nullptr ? equip->req_level : 0;
  }
  return source.lv();
}

}  // namespace

UserProfession::ItemPotSnapshot UserProfession::SnapshotItemPots() const {
  ItemPotSnapshot snapshot;
  const std::vector<ItemPotSlot>& slots = PotSlots(user_);
  for (const ItemPotSlot& slot : slots) {
    if (IsPotSlotIndex(slot.slot)) {
      snapshot.slots.at(slot.slot) = slot;
      snapshot.infos.at(slot.slot) = profession::MakeRequestInfo(slot, slots);
    }
  }
  return snapshot;
}

void UserProfession::SendItemPotChanges(const ItemPotSnapshot& before,
                                        const uint8_t answered_slot) const {
  const std::vector<ItemPotSlot>& slots = PotSlots(user_);
  bool answered = false;
  for (uint8_t index = pc::kFirstItemPotSlot; index <= pc::kMaxItemPotSlot;
       ++index) {
    const std::optional<ItemPotSlot>& old = before.slots.at(index);
    const ItemPotSlot* now = profession::FindItemPotSlot(slots, index);
    const bool excl = index == answered_slot;
    if (now == nullptr) {
      if (old) {
        user_.socket().SendPacket(net::packets::wvs_context::ItemPotChange(
            excl, index, pc::item_pot_change::kRemove, *old, {}));
        answered |= excl;
      }
      continue;
    }
    const profession::ItemPotRequestInfo info =
        profession::MakeRequestInfo(*now, slots);
    const uint32_t flags = old ? profession::ItemPotChangeFlags(
                                     *old, before.infos.at(index), *now, info)
                               : pc::item_pot_change::kAll;
    if (flags == 0) {
      continue;
    }
    user_.socket().SendPacket(net::packets::wvs_context::ItemPotChange(
        excl, index, flags, *now, info));
    answered |= excl;
  }
  if (answered_slot != 0 && !answered) {
    user_.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  }
}

void UserProfession::SendItemPotNotices(
    const profession::ItemPotNotices& notices) const {
  using profession::ItemPotNoticeType;
  for (const profession::ItemPotNotice& notice : notices.view()) {
    const std::string_view name = LifeName(notice.life_id);
    switch (notice.type) {
      case ItemPotNoticeType::kHungry:
        SendItemPotChat(user_, std::format("{} in pot {} is hungry. Please "
                                           "feed it before it's fullness "
                                           "drops.",
                                           name, notice.slot));
        break;
      case ItemPotNoticeType::kEmergencyFood:
        SendItemPotChat(user_, std::format("Pot {} was hungry and ate "
                                           "emergency food. [Emergency Food "
                                           "Left: {}]",
                                           notice.slot, notice.value));
        break;
      case ItemPotNoticeType::kSick:
        SendItemPotChat(
            user_, std::format("{} in pot {} is sick.", name, notice.slot));
        break;
      case ItemPotNoticeType::kAwake:
        SendItemPotChat(user_, std::format("{} in pot {} has awakened. Feed "
                                           "it to make it happy.",
                                           name, notice.slot));
        break;
      case ItemPotNoticeType::kWithered:
        SendItemPotChat(user_, std::format("{} in pot {} has withered. Press "
                                           "the RESET button to empty this "
                                           "pot.",
                                           name, notice.slot));
        break;
      case ItemPotNoticeType::kComplete:
        SendItemPotChat(user_, std::format("{} in pot {} is fully grown.", name,
                                           notice.slot));
        break;
    }
  }
}

void UserProfession::RefuseItemPotRequest(const std::string_view request,
                                          const std::string_view why) const {
  util::LogDebug("[ItemPot] {} {} refused: {}", user_.character_id(), request,
                 why);
  user_.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
}

bool UserProfession::CheckItemPotRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now - profession_state_.last_item_pot_request <
      pc::kItemPotRequestInterval) {
    return false;
  }
  profession_state_.last_item_pot_request = now;
  return user_.field() != nullptr && user_.field()->rng() != nullptr &&
         !user_.dead();
}

void UserProfession::SendItemPotInit() const {
  const std::vector<ItemPotSlot>& slots = PotSlots(user_);
  for (const ItemPotSlot& slot : slots) {
    if (IsPotSlotIndex(slot.slot)) {
      user_.socket().SendPacket(net::packets::wvs_context::ItemPotChange(
          false, slot.slot, pc::item_pot_change::kAll, slot,
          profession::MakeRequestInfo(slot, slots)));
    }
  }
}

void UserProfession::UpdateItemPots(const int64_t now_unix_millis,
                                    const bool notify) {
  if (PotSlots(user_).empty() || user_.field() == nullptr ||
      user_.field()->rng() == nullptr) {
    return;
  }
  const ItemPotSnapshot before = SnapshotItemPots();
  profession::ItemPotNotices notices;
  if (profession::AdvanceItemPots(PotSlots(user_), now_unix_millis,
                                  *user_.field()->rng(), notices)) {
    user_.MarkDirty();
  }
  if (notify) {
    SendItemPotChanges(before, 0);
    SendItemPotNotices(notices);
  }
}

// CWvsContext::RequestCreateItemPotLifeSlot 0x1721040
void UserProfession::OnCreateItemPotLifeSlot(
    const int32_t item_id, const uint32_t position, const uint32_t pot_slot,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    RefuseItemPotRequest(std::format("create {} at {}", item_id, pot_slot),
                         why);
  };
  if (!CheckItemPotRequest(now)) {
    refuse("too fast, dead or in no field");
    return;
  }
  const int64_t now_unix = util::NowUnixMillis();
  UpdateItemPots(now_unix, true);
  const std::optional<int16_t> slot_position = ItemPotPosition(position);
  const game::character::CharacterData& character = user_.character_data();
  const game::item::ItemSlot* item =
      slot_position ? character.GetItem(InventoryType::kConsume, *slot_position)
                    : nullptr;
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (game::item::ItemSubType(item_id) != pc::kItemPotCreateCategory ||
      !slot_position || item == nullptr ||
      game::item::Base(*item).item_id != item_id || source == nullptr) {
    refuse("no create item at the position");
    return;
  }
  if (character.character_stat().level < source->req_level()) {
    refuse("level");
    return;
  }
  const wz::ItemPotLife* life =
      wz::ItemPotLifeInfo::Get().Find(source->spec_life_id());
  const pc::ItemPotKind kind = life != nullptr
                                   ? profession::GetItemPotKind(life->life_id)
                                   : pc::ItemPotKind::kNone;
  if (life == nullptr ||
      (kind != pc::ItemPotKind::kHerb && kind != pc::ItemPotKind::kMine &&
       kind != pc::ItemPotKind::kBuff) ||
      life->life() != (kind != pc::ItemPotKind::kBuff)) {
    refuse("no profession or functional life");
    return;
  }
  const std::vector<ItemPotSlot>& slots = PotSlots(user_);
  const uint8_t open = profession::OpenItemPotSlots(character);
  const int32_t side = life->sub_info.direction % pc::kBuffPotDirectionSides;
  const auto reaches_a_pot = [&](const uint8_t index) {
    return life->life() ||
           (life->sub_info.direction >= 0 &&
            (index != pc::kFirstItemPotSlot || side != pc::kBuffPotLeft) &&
            (index != open || side != pc::kBuffPotRight));
  };
  uint8_t target = 0;
  if (pot_slot == pc::kItemPotAutoSlot) {
    for (uint8_t index = pc::kFirstItemPotSlot; index <= open; ++index) {
      if (profession::FindItemPotSlot(slots, index) == nullptr &&
          reaches_a_pot(index)) {
        target = index;
        break;
      }
    }
  } else if (pot_slot <= open &&
             profession::FindItemPotSlot(
                 slots, static_cast<uint8_t>(pot_slot)) == nullptr) {
    target = static_cast<uint8_t>(pot_slot);
  }
  if (target == 0) {
    refuse("no open empty slot");
    return;
  }
  const bool cools = source->limit_min() > 0;
  if (cools &&
      std::ranges::any_of(character.records().consume_item_limits,
                          [&](const game::character::ConsumeItemLimit& limit) {
                            return limit.item_id == item_id &&
                                   limit.limit_at > now_unix;
                          })) {
    refuse("cooltime");
    return;
  }
  if (!life->life()) {
    const int32_t direction = life->sub_info.direction;
    if (profession::FindBuffPot(slots) != nullptr || !reaches_a_pot(target)) {
      refuse("a functional pot is placed, or the direction leads nowhere");
      return;
    }
    const int32_t wake_up = life->sub_info.wake_up;
    for (const ItemPotSlot& pot : slots) {
      if (wake_up <= 0 || profession::StateOf(pot) != ItemPotState::kSleep ||
          !profession::BuffPotReaches(target, direction, pot.slot)) {
        continue;
      }
      const int64_t left = profession::WakeAt(pot, slots) - now_unix;
      if (profession::SleepMinutesAt(pot.level) < wake_up ||
          left <= int64_t{wake_up} * util::kMillisPerMinute) {
        refuse(std::format("pot {} wakes within the alarm", pot.slot));
        return;
      }
    }
  }
  const auto change = game::inventory::PlanUse(
      character, InventoryType::kConsume, *slot_position, item_id, 1, now_unix);
  if (!change) {
    refuse("item use");
    return;
  }
  const ItemPotSnapshot before = SnapshotItemPots();
  user_.inventory().ApplyInventoryChange(*change, false);
  std::vector<ItemPotSlot>& pots = PotSlots(user_);
  InsertPotSlot(pots, profession::MakeItemPotSlot(*life, target, now_unix));
  if (!life->life()) {
    for (ItemPotSlot& pot : pots) {
      if (profession::BuffPotReaches(target, life->sub_info.direction,
                                     pot.slot) &&
          profession::LifeOf(pot) != nullptr &&
          profession::LifeOf(pot)->life()) {
        pot.consumed_last_at = now_unix;
      }
    }
  }
  if (cools) {
    std::vector<game::character::ConsumeItemLimit>& limits =
        user_.mutable_character_data().mutable_records().consume_item_limits;
    std::erase_if(limits, [item_id](const auto& limit) {
      return limit.item_id == item_id;
    });
    limits.push_back({.item_id = item_id,
                      .limit_at = now_unix + (int64_t{source->limit_min()} *
                                              util::kMillisPerMinute)});
    user_.socket().SendPacket(
        net::packets::wvs_context::SetItemCoolTime(item_id));
  }
  user_.MarkDirty();
  SendItemPotChanges(before, target);
  util::LogInfo("[ItemPot] {} planted life {} in pot {}", user_.character_id(),
                life->life_id, target);
}

// CWvsContext::RequestRemoveItemPotLifeSlot 0x1720B00
void UserProfession::OnRemoveItemPotLifeSlot(
    const uint32_t pot_slot, const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    RefuseItemPotRequest(std::format("remove {}", pot_slot), why);
  };
  if (!CheckItemPotRequest(now)) {
    refuse("too fast, dead or in no field");
    return;
  }
  UpdateItemPots(util::NowUnixMillis(), true);
  const ItemPotSlot* pot =
      IsPotSlotIndex(pot_slot)
          ? profession::FindItemPotSlot(PotSlots(user_),
                                        static_cast<uint8_t>(pot_slot))
          : nullptr;
  if (pot == nullptr) {
    refuse("empty slot");
    return;
  }
  const wz::ItemPotLife* life = profession::LifeOf(*pot);
  if (life != nullptr && life->life() &&
      profession::StateOf(*pot) == ItemPotState::kComplete) {
    refuse("a complete pot is harvested, not emptied");
    return;
  }
  const ItemPotSnapshot before = SnapshotItemPots();
  const uint32_t life_id = pot->life_id;
  std::erase_if(PotSlots(user_), [pot_slot](const ItemPotSlot& slot) {
    return slot.slot == pot_slot;
  });
  user_.MarkDirty();
  SendItemPotChanges(before, static_cast<uint8_t>(pot_slot));
  util::LogInfo("[ItemPot] {} emptied pot {} (life {})", user_.character_id(),
                pot_slot, life_id);
}

// CWvsContext::RequestIncItemPotLifeSatiety 0x17217D0
void UserProfession::OnIncItemPotLifeSatiety(
    const int32_t item_id, const uint32_t position, const uint32_t pot_slot,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    RefuseItemPotRequest(std::format("feed {} to {}", item_id, pot_slot), why);
  };
  if (!CheckItemPotRequest(now)) {
    refuse("too fast, dead or in no field");
    return;
  }
  const int64_t now_unix = util::NowUnixMillis();
  UpdateItemPots(now_unix, true);
  const game::character::CharacterData& character = user_.character_data();
  const ItemPotSlot* pot =
      IsPotSlotIndex(pot_slot) &&
              pot_slot <= profession::OpenItemPotSlots(character)
          ? profession::FindItemPotSlot(PotSlots(user_),
                                        static_cast<uint8_t>(pot_slot))
          : nullptr;
  const wz::ItemPotLife* life =
      pot != nullptr ? profession::LifeOf(*pot) : nullptr;
  if (life == nullptr || !life->life() ||
      (profession::StateOf(*pot) != ItemPotState::kGood &&
       profession::StateOf(*pot) != ItemPotState::kBad)) {
    refuse("no hungry or happy life pot in an open slot");
    return;
  }
  const InventoryType tab =
      game::item::GetInventoryType(item_id).value_or(InventoryType::kHeld);
  const std::optional<int16_t> slot_position = ItemPotPosition(position);
  const game::item::ItemSlot* item =
      (tab == InventoryType::kEquip || tab == InventoryType::kEtc) &&
              slot_position
          ? character.GetItem(tab, *slot_position)
          : nullptr;
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (!slot_position || item == nullptr ||
      game::item::Base(*item).item_id != item_id || source == nullptr) {
    refuse("no food at the position");
    return;
  }
  const int32_t food_level = ItemPotFoodLevel(*item, *source, tab);
  if (food_level <= 0) {
    refuse("not food");
    return;
  }
  const int32_t level = character.character_stat().level;
  if (food_level < level - pc::kItemPotFoodLevelBelow ||
      food_level > level + pc::kItemPotFoodLevelAbove) {
    SendItemPotChat(user_,
                    "Item's level is too different from your level and cannot "
                    "be given as food.");
    refuse(
        std::format("food level {} at character level {}", food_level, level));
    return;
  }
  game::inventory::PlanBuilder builder(character);
  builder.RemoveAt(tab, *slot_position, item_id, 1);
  const auto change = builder.Finish(user_.inventory().available_item_sns());
  if (!change) {
    refuse("item use");
    return;
  }
  const ItemPotSnapshot before = SnapshotItemPots();
  user_.inventory().ApplyInventoryChange(*change, false);
  const auto index = static_cast<uint8_t>(pot_slot);
  const profession::ItemPotFeed feed = profession::ApplyFeed(
      PotSlots(user_), index,
      tab == InventoryType::kEquip ? pc::kItemPotEquipFoodSatiety
                                   : pc::kItemPotEtcFoodSatiety,
      now_unix);
  user_.MarkDirty();
  for (uint8_t other = pc::kFirstItemPotSlot; other <= pc::kMaxItemPotSlot;
       ++other) {
    const std::optional<ItemPotSlot>& heart = before.slots.at(other);
    const wz::ItemPotLife* heart_life =
        heart ? profession::LifeOf(*heart) : nullptr;
    if (feed.result != profession::ItemPotFeedResult::kBuffFriendly || !heart ||
        heart_life == nullptr || heart_life->life() ||
        heart_life->sub_info.add_friendly <= 0 ||
        profession::FindItemPotSlot(PotSlots(user_), other) != nullptr) {
      continue;
    }
    ItemPotSlot spent = *heart;
    spent.friendly = 0;
    // OnItemPotChange 0x1721EC0 prints SP 8803 only for the Friendly bit
    user_.socket().SendPacket(net::packets::wvs_context::ItemPotChange(
        false, other, pc::item_pot_change::kFriendly, spent,
        before.infos.at(other)));
  }
  SendItemPotChanges(before, index);
  const ItemPotSlot* fed = profession::FindItemPotSlot(PotSlots(user_), index);
  switch (feed.result) {
    case profession::ItemPotFeedResult::kAtrophied:
      SendItemPotChat(user_,
                      "An atrophied item pot's closeness will not increase "
                      "until it's grown.");
      break;
    case profession::ItemPotFeedResult::kOverfed:
      SendItemPotChat(user_,
                      std::format("Overfeeding will increase fullness, but not "
                                  "closeness. Try feeding again after {} min.",
                                  fed->remain_friendly_time));
      break;
    case profession::ItemPotFeedResult::kFriendly:
    case profession::ItemPotFeedResult::kBuffFriendly:
      break;
  }
  if (feed.regrew) {
    SendItemPotChat(user_,
                    "Atrophied item pots do not sleep until they're grown.");
  }
  if (feed.completed) {
    SendItemPotChat(user_, std::format("{} in pot {} is fully grown.",
                                       LifeName(life->life_id), index));
  }
}

// CWvsContext::RequestCureItemPotLifeSick 0x1720BC0
void UserProfession::OnCureItemPotLifeSick(
    const int32_t item_id, const uint32_t position, const uint32_t pot_slot,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    RefuseItemPotRequest(std::format("cure {} on {}", item_id, pot_slot), why);
  };
  if (!CheckItemPotRequest(now)) {
    refuse("too fast, dead or in no field");
    return;
  }
  const int64_t now_unix = util::NowUnixMillis();
  UpdateItemPots(now_unix, true);
  const game::character::CharacterData& character = user_.character_data();
  const std::optional<int16_t> slot_position = ItemPotPosition(position);
  const game::item::ItemSlot* item =
      slot_position ? character.GetItem(InventoryType::kEtc, *slot_position)
                    : nullptr;
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (game::item::ItemSubType(item_id) != pc::kItemPotCureCategory ||
      !slot_position || item == nullptr ||
      game::item::Base(*item).item_id != item_id || source == nullptr) {
    refuse("no cure at the position");
    return;
  }
  const uint8_t open = profession::OpenItemPotSlots(character);
  const auto sick = [&](const uint8_t index) {
    const ItemPotSlot* pot =
        profession::FindItemPotSlot(PotSlots(user_), index);
    const wz::ItemPotLife* life =
        pot != nullptr ? profession::LifeOf(*pot) : nullptr;
    return life != nullptr && life->life() &&
           profession::StateOf(*pot) == ItemPotState::kSick;
  };
  uint8_t target = 0;
  if (pot_slot == pc::kItemPotAutoSlot) {
    for (uint8_t index = pc::kFirstItemPotSlot; index <= open; ++index) {
      if (sick(index)) {
        target = index;
        break;
      }
    }
  } else if (pot_slot <= open && sick(static_cast<uint8_t>(pot_slot))) {
    target = static_cast<uint8_t>(pot_slot);
  }
  if (target == 0) {
    refuse("no sick pot");
    return;
  }
  const auto change = game::inventory::PlanUse(
      character, InventoryType::kEtc, *slot_position, item_id, 1, now_unix);
  if (!change) {
    refuse("item use");
    return;
  }
  const int32_t chance = source->spec_ints().Has(wz::ItemSpecInt::kProb)
                             ? source->spec_prob()
                             : util::kPercent32;
  if (!user_.field()->rng()->RollIfUncertain(chance, util::kPercent32)) {
    user_.inventory().ApplyInventoryChange(*change, true);
    SendItemPotChat(user_, "The cure had no effect. Try again.");
    util::LogInfo("[ItemPot] {} cure on pot {} missed", user_.character_id(),
                  target);
    return;
  }
  const ItemPotSnapshot before = SnapshotItemPots();
  user_.inventory().ApplyInventoryChange(*change, false);
  ItemPotSlot* pot = profession::FindItemPotSlot(PotSlots(user_), target);
  pot->last_state =
      std::to_underlying(profession::ItemPotStateForSatiety(pot->satiety));
  pot->last_dec_satiety_at = now_unix;
  user_.MarkDirty();
  SendItemPotChanges(before, target);
  util::LogInfo("[ItemPot] {} cured pot {}", user_.character_id(), target);
}

// CWvsContext::RequestComplateToItemPotLife 0x1720E80
void UserProfession::OnComplateToItemPotLife(
    const uint32_t pot_slot, const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    RefuseItemPotRequest(std::format("harvest {}", pot_slot), why);
  };
  if (!CheckItemPotRequest(now)) {
    refuse("too fast, dead or in no field");
    return;
  }
  UpdateItemPots(util::NowUnixMillis(), true);
  const ItemPotSlot* pot =
      IsPotSlotIndex(pot_slot)
          ? profession::FindItemPotSlot(PotSlots(user_),
                                        static_cast<uint8_t>(pot_slot))
          : nullptr;
  const wz::ItemPotLife* life =
      pot != nullptr ? profession::LifeOf(*pot) : nullptr;
  if (life == nullptr || !life->life() ||
      profession::StateOf(*pot) != ItemPotState::kComplete) {
    refuse("no complete life pot");
    return;
  }
  const int32_t reward = profession::GetHarvestReward(
      life->life_id, user_.character_data().character_stat().level,
      pot->friendly);
  if (reward == 0) {
    refuse("no harvest for the life");
    return;
  }
  game::inventory::PlanBuilder builder(user_.character_data());
  builder.Add(reward, 1, 0);
  const auto change = builder.Finish(user_.inventory().available_item_sns());
  if (!change) {
    refuse(std::format("reward {} does not fit", reward));
    return;
  }
  const ItemPotSnapshot before = SnapshotItemPots();
  std::erase_if(PotSlots(user_), [pot_slot](const ItemPotSlot& slot) {
    return slot.slot == pot_slot;
  });
  user_.inventory().ApplyInventoryChange(*change, false);
  user_.MarkDirty();
  SendItemPotChanges(before, static_cast<uint8_t>(pot_slot));
  SendItemPotChat(user_,
                  std::format("You got {} from the Item Pot.",
                              wz::StringInfo::Get().GetItemName(reward)));
  util::LogInfo("[ItemPot] {} harvested {} from pot {}", user_.character_id(),
                reward, pot_slot);
}

void UserProfession::RewindItemPots(const int32_t minutes) {
  const int64_t shift = int64_t{minutes} * util::kMillisPerMinute;
  for (ItemPotSlot& pot : PotSlots(user_)) {
    for (int64_t* time : {&pot.last_eat_at, &pot.last_sleep_start_at,
                          &pot.last_dec_satiety_at, &pot.consumed_last_at}) {
      if (*time != 0) {
        *time -= shift;
      }
    }
  }
  user_.MarkDirty();
  UpdateItemPots(util::NowUnixMillis(), true);
}

bool UserProfession::SetItemPotState(const uint8_t pot_slot,
                                     const ItemPotState state) {
  const ItemPotSlot* found =
      profession::FindItemPotSlot(PotSlots(user_), pot_slot);
  const wz::ItemPotLife* life =
      found != nullptr ? profession::LifeOf(*found) : nullptr;
  if (life == nullptr || !life->life()) {
    return false;
  }
  const ItemPotSnapshot before = SnapshotItemPots();
  ItemPotSlot* pot = profession::FindItemPotSlot(PotSlots(user_), pot_slot);
  const int64_t now_unix = util::NowUnixMillis();
  pot->last_state = std::to_underlying(state);
  profession::ItemPotNotices notices;
  if (state == ItemPotState::kComplete) {
    pot->level = life->max_level;
    pot->maximum_inc_level = life->max_level;
    pot->satiety = profession::MaxSatietyAt(pot->level);
    pot->maximum_inc_satiety = pot->satiety;
    notices.Push({.type = profession::ItemPotNoticeType::kComplete,
                  .slot = pot_slot,
                  .life_id = life->life_id,
                  .value = 0});
  } else if (state == ItemPotState::kSick) {
    pot->last_dec_satiety_at = now_unix;
    notices.Push({.type = profession::ItemPotNoticeType::kSick,
                  .slot = pot_slot,
                  .life_id = life->life_id,
                  .value = 0});
  } else if (state == ItemPotState::kSleep) {
    pot->last_sleep_start_at = now_unix;
  } else {
    pot->last_dec_satiety_at = now_unix;
  }
  user_.MarkDirty();
  SendItemPotChanges(before, 0);
  SendItemPotNotices(notices);
  return true;
}

bool UserProfession::SetItemPotFriendly(const uint8_t pot_slot,
                                        const int32_t friendly) {
  const ItemPotSlot* found =
      profession::FindItemPotSlot(PotSlots(user_), pot_slot);
  const wz::ItemPotLife* life =
      found != nullptr ? profession::LifeOf(*found) : nullptr;
  if (life == nullptr || !life->life()) {
    return false;
  }
  const ItemPotSnapshot before = SnapshotItemPots();
  profession::FindItemPotSlot(PotSlots(user_), pot_slot)->friendly =
      std::clamp(friendly, 0, pc::kItemPotMaxFriendly);
  user_.MarkDirty();
  SendItemPotChanges(before, 0);
  return true;
}

}  // namespace lonems::user

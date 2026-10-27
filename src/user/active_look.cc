#include "user/active_look.h"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/inventory.h"
#include "game/item/item_slot.h"
#include "user/user.h"

namespace lonems::user {

namespace {

using game::character::CharacterData;
using game::character::InventoryType;

constexpr int32_t kItemCategoryDivisor = 10000;

int32_t ParseQuestInt(const std::string_view value) {
  int32_t parsed = 0;
  std::from_chars(value.data(), value.data() + value.size(), parsed);
  return parsed;
}

bool HoldsItem(const CharacterData& character, const int16_t position,
               const int32_t item_id) {
  const game::item::ItemSlot* slot =
      character.GetItem(InventoryType::kInstall, position);
  return slot != nullptr && game::item::Base(*slot).item_id == item_id;
}

bool InInstallSlots(const CharacterData& character, const int32_t position) {
  return position >= 1 &&
         std::cmp_less_equal(
             position,
             character.inventory(InventoryType::kInstall).slot_count());
}

std::optional<int16_t> NickItemBagPosition(const int32_t position) {
  if (position < kNickItemBagPositionBase) {
    return std::nullopt;
  }
  const int32_t offset = position - kNickItemBagPositionBase;
  const int32_t bag = offset / kNickItemBagPositionStride;
  const int32_t slot = offset % kNickItemBagPositionStride;
  if (std::cmp_greater_equal(bag, game::character::kInstallBagCount) ||
      slot >= game::character::kBagSlotCount) {
    return std::nullopt;
  }
  return game::character::BagItemPosition(static_cast<uint8_t>(bag),
                                          static_cast<int16_t>(slot));
}

bool Throttled(const std::chrono::steady_clock::time_point last,
               const std::chrono::steady_clock::time_point now) {
  return now - last < kActiveLookChangeInterval;
}

}  // namespace

bool IsNickItem(const int32_t item_id) {
  return item_id / kItemCategoryDivisor == kNickItemCategory;
}

bool IsCustomizeEffectItem(const int32_t item_id) {
  return item_id / kItemCategoryDivisor == kCustomizeEffectItemCategory;
}

int32_t GetActiveNickItem(const CharacterData& character) {
  return ParseQuestInt(character.GetQuest(kActiveNickItemQuestId));
}

int32_t GetDamageSkin(const CharacterData& character) {
  const int32_t basic_eff_skin =
      character.ex().basic_eff_damage_skin.damage_skin_id;
  if (basic_eff_skin > 0) {
    return basic_eff_skin;
  }
  return ParseQuestInt(character.GetQuest(kDamageSkinQuestId));
}

CustomizeEffect GetCustomizeEffect(const CharacterData& character) {
  const int32_t item_id =
      ParseQuestInt(character.GetQuest(kCustomizeEffectQuestId));
  if (item_id != kHalloweenCustomizeEffectItem) {
    return CustomizeEffect{.item_id = item_id, .effect = {}};
  }
  const std::string_view effect =
      character.GetQuestEx(kHalloweenEffectQuestId, kHalloweenEffectKey);
  return CustomizeEffect{.item_id = item_id,
                         .effect = effect.size() >= kHalloweenEffectMinLength
                                       ? effect
                                       : kDefaultHalloweenEffect};
}

bool HasNickItemAt(const CharacterData& character, const int32_t item_id,
                   const int32_t position) {
  if (InInstallSlots(character, position)) {
    return HoldsItem(character, static_cast<int16_t>(position), item_id);
  }
  const std::optional<int16_t> bag_position = NickItemBagPosition(position);
  return bag_position && HoldsItem(character, *bag_position, item_id);
}

bool HasCustomizeEffectItemAt(const CharacterData& character,
                              const int32_t item_id, const int32_t position) {
  return InInstallSlots(character, position) &&
         HoldsItem(character, static_cast<int16_t>(position), item_id);
}

ActiveLookChange User::SetActiveNickItem(
    const int32_t item_id, const int32_t position,
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_nick_item_change_, now)) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0 && (!IsNickItem(item_id) ||
                       !HasNickItemAt(*character_data_, item_id, position))) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0) {
    last_nick_item_change_ = now;
  }
  if (GetActiveNickItem(*character_data_) == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  character_data_->SetQuest(kActiveNickItemQuestId, std::to_string(item_id));
  MarkDirty();
  return ActiveLookChange::kChanged;
}

ActiveLookChange User::SetActiveDamageSkin(const int32_t skin) {
  if (skin != 0 && skin != GetDamageSkin(*character_data_)) {
    return ActiveLookChange::kRejected;
  }
  const int32_t shown = active_damage_skin();
  active_damage_skin_ = skin;
  return shown == skin ? ActiveLookChange::kUnchanged
                       : ActiveLookChange::kChanged;
}

int32_t User::active_damage_skin() const {
  return active_damage_skin_.value_or(GetDamageSkin(*character_data_));
}

ActiveLookChange User::SetCustomizeEffect(
    const int32_t item_id, const int32_t position,
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_customize_effect_change_, now)) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0 &&
      (!IsCustomizeEffectItem(item_id) ||
       !HasCustomizeEffectItemAt(*character_data_, item_id, position))) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0) {
    last_customize_effect_change_ = now;
  }
  if (GetCustomizeEffect(*character_data_).item_id == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  character_data_->SetQuest(kCustomizeEffectQuestId, std::to_string(item_id));
  MarkDirty();
  return ActiveLookChange::kChanged;
}

}  // namespace lonems::user

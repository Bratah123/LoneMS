#include "game/item/zero_weapon.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <variant>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/potential.h"
#include "game/job/job.h"
#include "game/quest/quest_demand.h"
#include "util/rng.h"
#include "wz/item_info.h"

namespace lonems::game::item {

namespace {

// The stats ApplyEquipTemplate copies from Item.wz into a new equip
constexpr std::array kTemplateStats = {
    &ItemSlotEquipBase::str,    &ItemSlotEquipBase::dex,
    &ItemSlotEquipBase::int_,   &ItemSlotEquipBase::luk,
    &ItemSlotEquipBase::max_hp, &ItemSlotEquipBase::max_mp,
    &ItemSlotEquipBase::pad,    &ItemSlotEquipBase::mad,
    &ItemSlotEquipBase::pdd,    &ItemSlotEquipBase::mdd,
    &ItemSlotEquipBase::acc,    &ItemSlotEquipBase::eva,
    &ItemSlotEquipBase::craft,  &ItemSlotEquipBase::speed,
    &ItemSlotEquipBase::jump};

[[nodiscard]] const ItemSlotEquip* FindEquip(
    const character::CharacterData& character, const int16_t position) {
  const inventory::InventoryItem* slot =
      character.inventory(inventory::InventoryType::kEquip).Find(position);
  return slot != nullptr ? std::get_if<ItemSlotEquip>(&slot->item) : nullptr;
}

[[nodiscard]] int16_t ClampStat(const int32_t value) {
  return static_cast<int16_t>(
      std::clamp<int32_t>(value, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
}

}  // namespace

int32_t GetZeroWeaponTier(const int32_t item_id) {
  for (const int32_t base : {kLazuliItemIdBase, kLapisItemIdBase}) {
    if (item_id >= base && item_id < base + kZeroWeaponTierCount) {
      return item_id - base;
    }
  }
  return -1;
}

ZeroWeaponIds GetZeroWeaponIds(const int32_t tier) {
  return {.lazuli = kLazuliItemIdBase + tier, .lapis = kLapisItemIdBase + tier};
}

std::optional<int32_t> GetNextZeroWeaponLevel(const int32_t tier) {
  if (tier < 0 || tier + 1 >= kZeroWeaponTierCount) {
    return std::nullopt;
  }
  const ZeroWeaponIds next = GetZeroWeaponIds(tier + 1);
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemTemplate* lazuli = items.GetItem(next.lazuli);
  const wz::ItemTemplate* lapis = items.GetItem(next.lapis);
  if (lazuli == nullptr || lapis == nullptr) {
    return std::nullopt;
  }
  return std::max(lazuli->req_level(), lapis->req_level());
}

std::optional<ZeroWeaponPair> FindZeroWeaponPair(
    const character::CharacterData& character) {
  if (!job::IsZeroJob(character.character_stat().job)) {
    return std::nullopt;
  }
  const ItemSlotEquip* lazuli = FindEquip(character, kZeroLazuliPosition);
  const ItemSlotEquip* lapis = FindEquip(character, kZeroLapisPosition);
  if (lazuli == nullptr || lapis == nullptr ||
      GetZeroWeaponTier(lazuli->base.item_id) < 0 ||
      GetZeroWeaponTier(lapis->base.item_id) < 0 ||
      !IsZeroSubWeaponItem(lapis->base.item_id) ||
      IsZeroSubWeaponItem(lazuli->base.item_id)) {
    return std::nullopt;
  }
  return ZeroWeaponPair{.lazuli = *lazuli, .lapis = *lapis};
}

UpgradeRefusal CheckZeroWeaponUpgrade(const character::CharacterData& character,
                                      const int32_t position,
                                      const int16_t window_at) {
  if (!IsZeroWeaponPosition(position)) {
    return std::nullopt;
  }
  const ItemSlotEquip* equip =
      FindEquip(character, static_cast<int16_t>(position));
  if (equip == nullptr || !IsZeroWeaponItem(equip->base.item_id)) {
    return std::nullopt;
  }
  if (const UpgradeRefusal refused = CheckZeroWeaponWindow(character)) {
    return refused;
  }
  if (position != window_at) {
    return "the weapon window sends this to the other Zero weapon";
  }
  return std::nullopt;
}

UpgradeRefusal CheckZeroWeaponWindow(
    const character::CharacterData& character) {
  if (!job::IsZeroJob(character.character_stat().job)) {
    return "not a Zero";
  }
  if (quest::GetQuestState(character, kZeroWeaponWindowQuestId) !=
      quest::QuestState::kComplete) {
    return "the weapon window is locked until quest 40905";
  }
  if (!FindZeroWeaponPair(character)) {
    return "the Zero weapon pair is not worn";
  }
  return std::nullopt;
}

ItemSlotEquip MirrorZeroWeapon(const ItemSlotEquip& source,
                               const wz::ItemTemplate& source_item,
                               const ItemSlotEquip& target,
                               const wz::ItemTemplate& target_item) {
  ItemSlotEquipBase source_base;
  ItemSlotEquipBase target_base;
  ApplyEquipTemplate(source_item, source_base);
  ApplyEquipTemplate(target_item, target_base);
  ItemSlotEquip out = target;
  out.item = source.item;
  out.option = source.option;
  for (int16_t ItemSlotEquipBase::* const stat : kTemplateStats) {
    out.item.*stat = ClampStat(int32_t{target_base.*stat} +
                               (source.item.*stat - source_base.*stat));
  }
  out.item.ruc = static_cast<uint8_t>(std::clamp<int32_t>(
      int32_t{target_base.ruc} + source.item.ruc - source_base.ruc, 0,
      std::numeric_limits<uint8_t>::max()));
  return out;
}

std::optional<EgoEquipCost> GetEgoEquipCost(const uint32_t index) {
  switch (static_cast<EgoEquipCostIndex>(index)) {
    case EgoEquipCostIndex::kAdditionalOption:
      return kAdditionalOptionResetCost;
    case EgoEquipCostIndex::kPotential:
      return kPotentialResetCost;
  }
  return std::nullopt;
}

UpgradeRefusal CheckEgoEquipPotentialReset(const UpgradeTarget& target) {
  if (const UpgradeRefusal refused = CheckPotentialEquip(target)) {
    return refused;
  }
  const auto grade = static_cast<PotentialGrade>(target.equip.GetGrade());
  if (grade == PotentialGrade::kNone || !target.equip.IsReleased()) {
    return "no revealed potential";
  }
  if (grade == PotentialGrade::kLegendary) {
    return "Change Potential is off at Legendary";
  }
  return std::nullopt;
}

ItemSlotEquip RollEgoEquipPotentialReset(const UpgradeTarget& target,
                                         util::Rng& rng) {
  ItemSlotEquip out = target.equip;
  RevealPotential(out, target.equip_item, false, rng);
  return out;
}

UpgradeRefusal CheckEgoEquipUpgradeItem(const wz::ItemTemplate& item,
                                        const UpgradeTarget& lapis) {
  const int32_t item_id = item.item_id();
  if (!IsOnlyUpgradeItem(item_id, lapis.equip_item)) {
    return "the item is only for other equips";
  }
  if (!IsHyperUpgradeItem(item_id) && !IsExItemUpgradeItem(item_id) &&
      !IsCorrectUpgradeEquip(item_id, lapis.equip.base.item_id)) {
    return "the window selects this item without a check";
  }
  return std::nullopt;
}

}  // namespace lonems::game::item

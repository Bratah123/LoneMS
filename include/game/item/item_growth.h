#ifndef LONEMS_GAME_ITEM_ITEM_GROWTH_H_
#define LONEMS_GAME_ITEM_ITEM_GROWTH_H_

#include <cstdint>

#include "game/item/item_slot.h"
#include "util/rng.h"

namespace lonems::wz {
struct GrowthAbility;
struct GrowthLevelInfo;
struct GrowthOption;
}  // namespace lonems::wz

namespace lonems::game::item {

// CItemInfo::GetMaxLevel 0x986980, without the growth enchant option
[[nodiscard]] int32_t GetMaxLevel(const ItemSlotEquip& equip);
// CItemInfo::IsFixLevelGrowthItem 0x986A90
[[nodiscard]] bool IsFixLevelGrowthItem(const ItemSlotEquip& equip);
// CItemInfo::IsGrowthItem 0x98BCC0
[[nodiscard]] bool IsGrowthItem(const ItemSlotEquip& equip);
// CItemInfo::IsLevelUpByPoint: the item counts point, not EXP
[[nodiscard]] bool IsLevelUpByPoint(const ItemSlotEquip& equip);
// CItemInfo::GetLevelInfo 0x98C350: the info of the item's current level
[[nodiscard]] const wz::GrowthLevelInfo* GetLevelInfo(
    const ItemSlotEquip& equip);
// CItemInfo::GetLevelAbilityInfo 0x98C440
[[nodiscard]] const wz::GrowthAbility* GetLevelAbilityInfo(
    const ItemSlotEquip& equip);
// CItemInfo::GetFixLevelAbilityInfo 0x986C60
[[nodiscard]] const wz::GrowthAbility* GetFixLevelAbilityInfo(
    const ItemSlotEquip& equip);
// get_next_item_level_exp 0xD10970: NEXTLEVEL at the item's reqLevel
[[nodiscard]] int64_t GetNextItemLevelExp(const ItemSlotEquip& equip);
// GROWTHOPTION::PickLevelUpType 0x925AE0
[[nodiscard]] int32_t PickLevelUpType(const wz::GrowthOption& option,
                                      util::Rng& rng);
// CItemInfo::GetItemSlot 0x986E50: level 1, a level up type and no EXP
void InitGrowth(ItemSlotEquip& equip, util::Rng& rng);

// CUIMapleFriendsDungeonResult::Draw 0x107F474, one item's share of exp
[[nodiscard]] int64_t GetItemExpGain(int32_t exp_rate, int64_t exp,
                                     int32_t growth_items);

enum class ItemGrowthResult : uint8_t {
  kNone,
  kExp,
  kLevelUp,
};

// 0x107F4BB adds at most one level, with the left level's stats
[[nodiscard]] ItemGrowthResult AddItemExp(ItemSlotEquip& equip, int64_t gain,
                                          util::Rng& rng);
// One paid level with the left level's stats and no EXP, false at max level
[[nodiscard]] bool LevelUpGrowthItem(ItemSlotEquip& equip, util::Rng& rng);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_GROWTH_H_

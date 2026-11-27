#include "game/item/item_growth.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

#include "game/character/level.h"
#include "util/find.h"
#include "wz/item_info.h"

namespace lonems::game::item {
namespace {

// CUIMapleFriendsDungeonResult::Draw 0x107F474 adds 10 per extra item
constexpr int32_t kExpRatePerGrowthItem = 10;
// The same line divides the rate by 100
constexpr int64_t kExpRateDivisor = 100;

const wz::GrowthOption* FindGrowthOption(const ItemSlotEquip& equip) {
  return wz::ItemInfo::Get().GetGrowthOption(equip.base.item_id);
}

const wz::GrowthLevelInfo* FindLevel(const wz::GrowthOption& option,
                                     const int32_t level) {
  if (level <= 0 || std::cmp_greater(level, option.levels.size())) {
    return nullptr;
  }
  return &option.levels[static_cast<size_t>(level) - 1];
}

const wz::GrowthAbility* FindAbility(const wz::GrowthLevelInfo& level,
                                     const int32_t level_up_type) {
  return util::FindSorted(level.abilities, level_up_type,
                          &wz::GrowthAbility::level_up_type);
}

int16_t AddStat(const int16_t value, const int32_t amount) {
  return static_cast<int16_t>(
      std::clamp<int32_t>(value + amount, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
}

uint8_t AddRate(const uint8_t value, const int32_t amount) {
  return static_cast<uint8_t>(std::clamp<int32_t>(
      value + amount, 0, std::numeric_limits<uint8_t>::max()));
}

void AddIncStat(ItemSlotEquipBase& item, const wz::GrowthStat stat,
                const int32_t amount) {
  switch (stat) {
    case wz::GrowthStat::kMhp:
      item.max_hp = AddStat(item.max_hp, amount);
      return;
    case wz::GrowthStat::kMmp:
      item.max_mp = AddStat(item.max_mp, amount);
      return;
    case wz::GrowthStat::kStr:
      item.str = AddStat(item.str, amount);
      return;
    case wz::GrowthStat::kDex:
      item.dex = AddStat(item.dex, amount);
      return;
    case wz::GrowthStat::kInt:
      item.int_ = AddStat(item.int_, amount);
      return;
    case wz::GrowthStat::kLuk:
      item.luk = AddStat(item.luk, amount);
      return;
    case wz::GrowthStat::kPad:
      item.pad = AddStat(item.pad, amount);
      return;
    case wz::GrowthStat::kPdd:
      item.pdd = AddStat(item.pdd, amount);
      return;
    case wz::GrowthStat::kMad:
      item.mad = AddStat(item.mad, amount);
      return;
    case wz::GrowthStat::kMdd:
      item.mdd = AddStat(item.mdd, amount);
      return;
    case wz::GrowthStat::kAd:
      // incAD has no equip field of its own, it raises both attacks
      item.pad = AddStat(item.pad, amount);
      item.mad = AddStat(item.mad, amount);
      return;
    case wz::GrowthStat::kAcc:
      item.acc = AddStat(item.acc, amount);
      return;
    case wz::GrowthStat::kEva:
      item.eva = AddStat(item.eva, amount);
      return;
    case wz::GrowthStat::kCraft:
      item.craft = AddStat(item.craft, amount);
      return;
    case wz::GrowthStat::kSpeed:
      item.speed = AddStat(item.speed, amount);
      return;
    case wz::GrowthStat::kJump:
      item.jump = AddStat(item.jump, amount);
      return;
    case wz::GrowthStat::kBdr:
      item.bdr = AddRate(item.bdr, amount);
      return;
    case wz::GrowthStat::kImdr:
      item.imdr = AddRate(item.imdr, amount);
      return;
  }
}

// The stats of the level the item leaves, as max levels carry none
void StepGrowthLevel(ItemSlotEquip& equip, const wz::GrowthLevelInfo& left,
                     util::Rng& rng) {
  for (const wz::GrowthIncStat& stat : left.inc_stats) {
    AddIncStat(equip.item, stat.stat, rng.NextInt(stat.min, stat.max));
  }
  ++equip.item.level;
}

}  // namespace

int32_t GetMaxLevel(const ItemSlotEquip& equip) {
  const wz::GrowthOption* option = FindGrowthOption(equip);
  return option != nullptr ? static_cast<int32_t>(option->levels.size()) : 0;
}

bool IsFixLevelGrowthItem(const ItemSlotEquip& equip) {
  const wz::GrowthOption* option = FindGrowthOption(equip);
  return option != nullptr && option->fix_level;
}

bool IsGrowthItem(const ItemSlotEquip& equip) {
  return GetMaxLevel(equip) != 0 && !IsFixLevelGrowthItem(equip);
}

bool IsLevelUpByPoint(const ItemSlotEquip& equip) {
  const wz::GrowthOption* option = FindGrowthOption(equip);
  return option != nullptr && option->level_up_by_point;
}

const wz::GrowthLevelInfo* GetLevelInfo(const ItemSlotEquip& equip) {
  const wz::GrowthOption* option = FindGrowthOption(equip);
  if (option == nullptr || option->fix_level) {
    return nullptr;
  }
  return FindLevel(*option, equip.item.level);
}

const wz::GrowthAbility* GetLevelAbilityInfo(const ItemSlotEquip& equip) {
  const wz::GrowthLevelInfo* level = GetLevelInfo(equip);
  return level != nullptr ? FindAbility(*level, equip.item.level_up_type)
                          : nullptr;
}

const wz::GrowthAbility* GetFixLevelAbilityInfo(const ItemSlotEquip& equip) {
  const wz::GrowthOption* option = FindGrowthOption(equip);
  if (option == nullptr || !option->fix_level) {
    return nullptr;
  }
  const wz::GrowthLevelInfo* level = FindLevel(*option, equip.item.level);
  return level != nullptr ? FindAbility(*level, equip.item.level_up_type)
                          : nullptr;
}

int64_t GetNextItemLevelExp(const ItemSlotEquip& equip) {
  if (!IsGrowthItem(equip)) {
    return 0;
  }
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(equip.base.item_id);
  if (item == nullptr) {
    return 0;
  }
  return character::GetNextLevelExp(item->req_level());
}

int32_t PickLevelUpType(const wz::GrowthOption& option, util::Rng& rng) {
  const std::span<const int32_t> pool = option.level_up_type_pool;
  if (pool.empty()) {
    return 0;
  }
  return pool[rng.Next() % pool.size()];
}

void InitGrowth(ItemSlotEquip& equip, util::Rng& rng) {
  const wz::GrowthOption* option = FindGrowthOption(equip);
  if (option == nullptr || option->levels.empty()) {
    return;
  }
  equip.item.level = 1;
  equip.item.level_up_type =
      static_cast<uint8_t>(PickLevelUpType(*option, rng));
  equip.item.exp = 0;
}

int64_t GetItemExpGain(const int32_t exp_rate, const int64_t exp,
                       const int32_t growth_items) {
  if (exp_rate <= 0 || exp <= 0 || growth_items <= 0) {
    return 0;
  }
  const int64_t rate =
      int64_t{exp_rate} + int64_t{kExpRatePerGrowthItem} * (growth_items - 1);
  constexpr int64_t kMax = std::numeric_limits<int64_t>::max();
  const int64_t scaled = exp > kMax / rate ? kMax : exp * rate;
  return scaled / kExpRateDivisor / growth_items;
}

ItemGrowthResult AddItemExp(ItemSlotEquip& equip, const int64_t gain,
                            util::Rng& rng) {
  const wz::GrowthOption* option = FindGrowthOption(equip);
  if (gain <= 0 || option == nullptr || option->fix_level) {
    return ItemGrowthResult::kNone;
  }
  const int64_t threshold = GetNextItemLevelExp(equip);
  const wz::GrowthLevelInfo* level = FindLevel(*option, equip.item.level);
  const auto max_level = static_cast<int32_t>(option->levels.size());
  if (threshold <= 0 || level == nullptr ||
      std::cmp_greater_equal(equip.item.level, max_level)) {
    return ItemGrowthResult::kNone;
  }
  constexpr int64_t kMax = std::numeric_limits<int64_t>::max();
  const int64_t total =
      equip.item.exp > kMax - gain ? kMax : equip.item.exp + gain;
  if (total < threshold) {
    equip.item.exp = total;
    return ItemGrowthResult::kExp;
  }
  StepGrowthLevel(equip, *level, rng);
  equip.item.exp = std::cmp_greater_equal(equip.item.level, max_level)
                       ? 0
                       : total % threshold;
  return ItemGrowthResult::kLevelUp;
}

bool LevelUpGrowthItem(ItemSlotEquip& equip, util::Rng& rng) {
  const wz::GrowthOption* option = FindGrowthOption(equip);
  if (option == nullptr || option->fix_level) {
    return false;
  }
  const wz::GrowthLevelInfo* level = FindLevel(*option, equip.item.level);
  if (level == nullptr ||
      std::cmp_greater_equal(equip.item.level, option->levels.size())) {
    return false;
  }
  StepGrowthLevel(equip, *level, rng);
  equip.item.exp = 0;
  return true;
}

}  // namespace lonems::game::item

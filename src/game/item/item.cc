#include "game/item/item.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "game/character/character_data.h"
#include "game/constants/item_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_growth.h"
#include "game/item/item_slot.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/string_info.h"

namespace lonems::game::item {

namespace {

constexpr int32_t kItemIdTabDivisor = 1'000'000;
constexpr int32_t kItemCategoryDivisor = 10'000;
// is_rechargeable_item: id / 10000 of throwing stars and bullets
constexpr int32_t kThrowingStarCategory = 207;
constexpr int32_t kBulletCategory = 233;
// GW_ItemSlotBase::CreateItem 0x6BEB90: id / 10000 == 500 makes a pet
constexpr int32_t kPetCategory = 500;

}  // namespace

std::optional<inventory::InventoryType> GetInventoryType(
    const int32_t item_id) {
  const int32_t tab = item_id / kItemIdTabDivisor;
  if (item_id <= 0 ||
      tab < static_cast<int32_t>(inventory::InventoryType::kEquip) ||
      tab > static_cast<int32_t>(inventory::InventoryType::kCash)) {
    return std::nullopt;
  }
  return static_cast<inventory::InventoryType>(tab);
}

bool IsRechargeableItem(const int32_t item_id) {
  const int32_t category = item_id / kItemCategoryDivisor;
  return category == kThrowingStarCategory || category == kBulletCategory;
}

ItemSlotType GetItemSlotType(const int32_t item_id) {
  if (GetInventoryType(item_id) == inventory::InventoryType::kEquip) {
    return ItemSlotType::kEquip;
  }
  return item_id / kItemCategoryDivisor == kPetCategory ? ItemSlotType::kPet
                                                        : ItemSlotType::kBundle;
}

int32_t GetSlotMax(const wz::ItemTemplate& item) {
  if (GetItemSlotType(item.item_id()) != ItemSlotType::kBundle) {
    return 1;
  }
  const int32_t slot_max = item.info_ints().Has(wz::ItemInfoInt::kSlotMax)
                               ? item.slot_max()
                               : kDefaultBundleSlotMax;
  return std::clamp(slot_max, 1, kMaxBundleNumber);
}

bool IsOnlyItem(const wz::ItemTemplate& item) { return item.only_() != 0; }

void ApplyEquipTemplate(const wz::ItemTemplate& source,
                        ItemSlotEquipBase& equip) {
  equip.ruc = static_cast<uint8_t>(source.tuc());
  equip.str = static_cast<int16_t>(source.inc_str());
  equip.dex = static_cast<int16_t>(source.inc_dex());
  equip.int_ = static_cast<int16_t>(source.inc_int());
  equip.luk = static_cast<int16_t>(source.inc_luk());
  equip.max_hp = static_cast<int16_t>(source.inc_mhp());
  equip.max_mp = static_cast<int16_t>(source.inc_mmp());
  equip.pad = static_cast<int16_t>(source.inc_pad());
  equip.mad = static_cast<int16_t>(source.inc_mad());
  equip.pdd = static_cast<int16_t>(source.inc_pdd());
  equip.mdd = static_cast<int16_t>(source.inc_mdd());
  equip.acc = static_cast<int16_t>(source.inc_acc());
  equip.eva = static_cast<int16_t>(source.inc_eva());
  equip.craft = static_cast<int16_t>(source.inc_craft());
  equip.speed = static_cast<int16_t>(source.inc_speed());
  equip.jump = static_cast<int16_t>(source.inc_jump());
}

ItemSlot MakeItem(const wz::ItemTemplate& source, const int32_t item_id,
                  const int32_t number, const int64_t sn,
                  const int64_t date_expire) {
  const ItemSlotBase base{.cash_item_sn = 0,
                          .date_expire = date_expire,
                          .item_id = item_id,
                          .bag_index = 0};
  if (GetItemSlotType(item_id) != ItemSlotType::kBundle) {
    util::Rng unused_rng(static_cast<uint64_t>(sn));
    auto made = CreateItem(source, {.item_id = item_id, .count = 1},
                           util::NowUnixMillis(), unused_rng);
    if (made) {
      if (auto* equip = GetMutableEquip(*made)) {
        equip->base = base;
        equip->sn = sn;
      } else if (auto* pet = GetMutablePet(*made)) {
        pet->base = base;
      }
      return *std::move(made);
    }
    if (GetItemSlotType(item_id) == ItemSlotType::kEquip) {
      ItemSlotEquip equip;
      equip.base = base;
      equip.sn = sn;
      ApplyEquipTemplate(source, equip.item);
      return equip;
    }
    ItemSlotPet pet;
    pet.base = base;
    return pet;
  }
  ItemSlotBundle bundle;
  bundle.base = base;
  bundle.number =
      static_cast<uint16_t>(std::clamp(number, 1, kMaxBundleNumber));
  bundle.sn = sn;
  return bundle;
}

bool CanMergeBundle(const ItemSlotBundle& bundle, const int32_t item_id,
                    const int64_t date_expire) {
  return bundle.base.item_id == item_id && !bundle.base.IsCashItem() &&
         bundle.base.date_expire == date_expire && bundle.title.empty() &&
         bundle.attribute == 0 && !IsRechargeableItem(item_id);
}

namespace {

// Item.wz limitedLife is in seconds
constexpr int64_t kMillisPerSecond = 1000;

int16_t Vary(const int16_t value, util::Rng& rng) {
  if (value <= 0) {
    return value;
  }
  const int32_t range =
      std::clamp(value / constants::kItemVarianceDivisor,
                 constants::kItemVarianceMin, constants::kItemVarianceMax);
  return static_cast<int16_t>(std::max(0, value + rng.NextInt(-range, range)));
}

ItemSlotEquip CreateEquip(const wz::ItemTemplate& item, const ItemGrant& grant,
                          util::Rng& rng) {
  ItemSlotEquip equip;
  ApplyEquipTemplate(item, equip.item);
  if (item.info_ints().Has(wz::ItemInfoInt::kDurability)) {
    equip.item.durability = item.durability();
    equip.item.durability_max = item.durability();
  }
  if (grant.variance == ItemVariance::kNormal) {
    ApplyItemVariance(equip.item, rng);
  }
  return equip;
}

std::expected<ItemSlotPet, ItemCreateError> CreatePet(
    const wz::ItemTemplate& item, const int64_t now) {
  if (item.life() <= 0 && item.limited_life() <= 0) {
    return std::unexpected(ItemCreateError::kNoPetData);
  }
  ItemSlotPet pet;
  pet.pet_name.assign(wz::StringInfo::Get().GetItemName(item.item_id()));
  pet.level = constants::kNewPetLevel;
  pet.tameness = constants::kNewPetTameness;
  pet.repleteness = constants::kNewPetRepleteness;
  if (item.life() > 0) {
    pet.date_dead = now + item.life() * constants::kPetLifeUnitMillis;
  }
  if (item.limited_life() > 0) {
    pet.remain_life = item.limited_life();
    pet.date_dead = std::max(
        pet.date_dead, now + int64_t{item.limited_life()} * kMillisPerSecond);
  }
  return pet;
}

}  // namespace

std::string_view ItemCreateErrorName(const ItemCreateError error) {
  switch (error) {
    case ItemCreateError::kUnknownItem:
      return "unknown item";
    case ItemCreateError::kInvalidCount:
      return "invalid count";
    case ItemCreateError::kNoPetData:
      return "no pet data";
  }
  return "unknown error";
}

void ApplyItemVariance(ItemSlotEquipBase& equip, util::Rng& rng) {
  for (int16_t* stat :
       {&equip.str, &equip.dex, &equip.int_, &equip.luk, &equip.max_hp,
        &equip.max_mp, &equip.pad, &equip.mad, &equip.pdd, &equip.mdd,
        &equip.acc, &equip.eva, &equip.craft, &equip.speed, &equip.jump}) {
    *stat = Vary(*stat, rng);
  }
}

std::expected<ItemSlot, ItemCreateError> CreateItem(
    const wz::ItemTemplate& item, const ItemGrant& grant, const int64_t now,
    util::Rng& rng) {
  if (grant.item_id != item.item_id() || !GetInventoryType(item.item_id())) {
    return std::unexpected(ItemCreateError::kUnknownItem);
  }
  const ItemSlotType type = GetItemSlotType(item.item_id());
  const int32_t max_count =
      type == ItemSlotType::kBundle ? GetSlotMax(item) : 1;
  if (grant.count <= 0 || grant.count > max_count || grant.period_millis < 0) {
    return std::unexpected(ItemCreateError::kInvalidCount);
  }
  const ItemSlotBase base{
      .cash_item_sn = 0,
      .date_expire = grant.period_millis > 0 ? now + grant.period_millis : 0,
      .item_id = item.item_id(),
      .bag_index = 0};
  switch (type) {
    case ItemSlotType::kEquip: {
      ItemSlotEquip equip = CreateEquip(item, grant, rng);
      equip.base = base;
      InitGrowth(equip, rng);
      return equip;
    }
    case ItemSlotType::kPet: {
      auto pet = CreatePet(item, now);
      if (!pet) {
        return std::unexpected(pet.error());
      }
      pet->base = base;
      return *std::move(pet);
    }
    case ItemSlotType::kBundle:
      break;
  }
  ItemSlotBundle bundle;
  bundle.base = base;
  bundle.number = static_cast<uint16_t>(grant.count);
  return bundle;
}

std::expected<ItemSlot, ItemCreateError> CreateItem(const ItemGrant& grant,
                                                    const int64_t now,
                                                    util::Rng& rng) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(grant.item_id);
  if (item == nullptr) {
    return std::unexpected(ItemCreateError::kUnknownItem);
  }
  return CreateItem(*item, grant, now, rng);
}

PotentialOptionLevels GetItemPotentialOptionLevel(
    const ItemSlotEquip& equip, const wz::ItemTemplate* item) {
  PotentialOptionLevels levels{};
  if (item == nullptr) {
    return levels;
  }
  constexpr int32_t kLevelsPerTier = 10;
  constexpr int32_t kMaxCubeLevel = 19;
  constexpr int32_t kMaxLevel = 20;
  const wz::EquipFixedOptions* fixed =
      wz::ItemOptionInfo::Get().GetEquipFixedOptions(equip.base.item_id);
  const int32_t fixed_option_level =
      fixed != nullptr ? fixed->fixed_option_level : 0;
  if (fixed_option_level != 0) {
    const int32_t fixed_level =
        std::max(0, (fixed_option_level - 1) / kLevelsPerTier);
    levels.fill(fixed_level <= kMaxLevel ? fixed_level : 0);
    return levels;
  }
  const int32_t base_level = std::max(
      0, (item->req_level() + equip.item.inc_req - 1) / kLevelsPerTier);
  const size_t fixed_count = fixed != nullptr ? fixed->fixed_options.size() : 0;
  const int32_t cube_ex_base = item->cube_ex_base_option_level();
  bool cube_ex = false;
  int32_t cube_ex_level = 0;
  if (cube_ex_base != 0) {
    const int32_t cube_ex_opt_lv = equip.GetCubeExOptLv();
    cube_ex = (Is9thEventItemLv79(equip.base.item_id) &&
               equip.base.item_id != k9thEventRingLv79) ||
              cube_ex_opt_lv != 0;
    if (cube_ex) {
      cube_ex_level = std::clamp(
          (cube_ex_base - 1) / kLevelsPerTier + cube_ex_opt_lv, 0,
          kMaxCubeLevel);
    }
  }
  levels.fill(base_level <= kMaxLevel ? base_level : 0);
  if (!cube_ex && fixed_count == 0) {
    return levels;
  }
  for (size_t line = 0; line < levels.size(); ++line) {
    if (line < kMainPotentialOptionCount && cube_ex) {
      levels[line] = cube_ex_level;
    } else if (line < fixed_count && fixed->fixed_options[line].level > 0) {
      const int32_t level = fixed->fixed_options[line].level - 1;
      levels[line] = level <= kMaxLevel ? level : 0;
    }
  }
  return levels;
}

bool IsNickItem(const int32_t item_id) {
  return item_id / kItemCategoryDivisor == kNickItemCategory;
}

int32_t GetActiveNickItem(const character::CharacterData& character) {
  const std::string_view value = character.GetQuest(kActiveNickItemQuestId);
  int32_t parsed = 0;
  std::from_chars(value.data(), value.data() + value.size(), parsed);
  return parsed;
}

int32_t GetSoulOptionLevel(const wz::ItemTemplate& weapon) {
  constexpr int32_t kLevelsPerTier = 10;
  return (weapon.req_level() - 1) / kLevelsPerTier;
}

}  // namespace lonems::game::item

#include "game/item/item.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "game/android/android.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/item/item_constants.h"
#include "game/donor/clone_item.h"
#include "game/inventory/inventory.h"
#include "game/item/item_growth.h"
#include "game/item/item_slot.h"
#include "game/item/potential.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/android_info.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/pet_info.h"
#include "wz/string_info.h"

namespace lonems::game::item {

namespace {

constexpr int32_t kItemIdTabDivisor = 1'000'000;
constexpr int32_t kItemCategoryDivisor = 10'000;
// is_rechargeable_item: id / 10000 of throwing stars and bullets
constexpr int32_t kThrowingStarCategory = 207;
constexpr int32_t kBulletCategory = 233;
// is_masterybook_item 0x5B1760: Item.wz/Consume/0229 and Cash/0562
constexpr int32_t kMasteryBookCategory = 229;
constexpr int32_t kCashMasteryBookCategory = 562;
// is_prohibit_skill_learn_item 0x165BE10, the client's refusal list
constexpr auto kProhibitSkillLearnItems = std::to_array<int32_t>(
    {2290010, 2290011, 2290035, 2290129, 2290130, 2290131, 2290135,
     2290154, 2290158, 2290226, 2290227, 2290228, 2290229, 2290244,
     2290246, 2290247, 2290295, 2290359, 2290360, 2290375, 2290376,
     2290383, 2290398, 2290492, 2290530, 2290674, 2290675});
// GW_ItemSlotBase::CreateItem 0x6BEB90: id / 10000 == 500 makes a pet
constexpr int32_t kPetCategory = 500;
// ItemInfo keeps the Item.wz folder a template came from
constexpr std::string_view kPetFolder = "Pet";

// GetCubeBonusItemID 0x140DE30: a cube and the fragment it gives
struct CubeBonusItem {
  int32_t cube_id = 0;
  int32_t fragment_id = 0;
};
constexpr std::array<CubeBonusItem, 5> kCubeBonusItems = {{
    {.cube_id = 5062090, .fragment_id = 2431445},
    {.cube_id = 5062006, .fragment_id = 2431427},
    {.cube_id = 5062009, .fragment_id = 2431893},
    {.cube_id = 5062010, .fragment_id = 2431894},
    {.cube_id = 5062005, .fragment_id = 2430759},
}};
// The same function: any other legendary-available cube
constexpr int32_t kSuperMiracleCubeFragment = 2430481;
// The same function: 5062500 and 5062501
constexpr std::array<int32_t, 2> kAdditionalCubes = {5062500, 5062501};
constexpr int32_t kAdditionalCubeFragment = 2430915;
// The same function: every other cube
constexpr int32_t kMiracleCubeFragment = 2430112;

}  // namespace

int32_t GetCubeBonusItemId(const int32_t cube_id) {
  for (const CubeBonusItem& bonus : kCubeBonusItems) {
    if (bonus.cube_id == cube_id) {
      return bonus.fragment_id;
    }
  }
  if (IsLegendaryGradeAvailableCube(cube_id)) {
    return kSuperMiracleCubeFragment;
  }
  return std::ranges::contains(kAdditionalCubes, cube_id)
             ? kAdditionalCubeFragment
             : kMiracleCubeFragment;
}

std::optional<inventory::InventoryType> GetInventoryType(
    const int32_t item_id) {
  const int32_t tab = item_id / kItemIdTabDivisor;
  if (item_id <= 0 ||
      std::cmp_less(tab,
                    std::to_underlying(inventory::InventoryType::kEquip)) ||
      std::cmp_greater(tab,
                       std::to_underlying(inventory::InventoryType::kCash))) {
    return std::nullopt;
  }
  return static_cast<inventory::InventoryType>(tab);
}

bool IsRechargeableItem(const int32_t item_id) {
  const int32_t category = item_id / kItemCategoryDivisor;
  return category == kThrowingStarCategory || category == kBulletCategory;
}

bool IsMasteryBookItem(const int32_t item_id) {
  const int32_t category = item_id / kItemCategoryDivisor;
  return category == kMasteryBookCategory ||
         category == kCashMasteryBookCategory;
}

bool IsProhibitSkillLearnItem(const int32_t item_id) {
  return std::ranges::binary_search(kProhibitSkillLearnItems, item_id);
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

namespace {

// IsBindedItem vtable +20, equip 0x6BCAF0 reads nAttribute bit 3
constexpr int16_t kBindedEquipAttribute = 0x8;
// IsBindedItem vtable +20, bundle 0x6C0ED0 reads nAttribute bit 2
constexpr int16_t kBindedBundleAttribute = 0x4;
// 0x6C0ED0 checks the bit only on these id / 10000 families
constexpr int32_t kBindableBundleSubType = 223;
// vtable +24 equip 0x6C0DC0, what lets a trade blocked item be stored
constexpr int16_t kStorableEquipAttribute = 0x10;
// vtable +24 bundle 0x6C0F30, what lets a trade blocked item be stored
constexpr int16_t kStorableBundleAttribute = 0x2;
// vtable +288 equip 0x6BCA70 reads bit 11 of the RawDecode socket state
constexpr int16_t kTradeBlockSocketState = 0x800;
// IsAppliedAccountShareTag on a bundle reads nAttribute bit 5
constexpr int16_t kAccountShareTagBundleAttribute = 0x20;
// GW_ItemSlotEquip::IsCuttableItem 0x6BCF90: nCuttable up to 20 counts uses
constexpr uint8_t kMaxCuttableCount = 20;
// Above the same limit: the scissors may cut the equip any number of times
constexpr uint8_t kUnlimitedCuttable = 0xFF;
constexpr size_t kCharmExpIndex =
    character::NonCombatStatIndex(character::cs::kCharmExp);

// GW_ItemSlotEquip::IsCuttableItem 0x6BCF90
bool IsCuttableItem(const ItemSlotEquip& equip) {
  return equip.item.cuttable <= kMaxCuttableCount && !equip.base.IsCashItem();
}

// GW_ItemSlotEquip::IsCuttableRemained 0x6BCFE0
bool IsCuttableRemained(const ItemSlotEquip& equip) {
  return equip.item.cuttable != 0 && equip.item.cuttable <= kMaxCuttableCount;
}

}  // namespace

bool IsProtected(const ItemSlot& item) {
  if (const auto* equip = std::get_if<ItemSlotEquip>(&item)) {
    return equip->IsProtectedItem();
  }
  if (const auto* bundle = std::get_if<ItemSlotBundle>(&item)) {
    return (bundle->attribute & kProtectedAttribute) != 0 ||
           donor::IsCloneSoda(*bundle);
  }
  return false;
}

bool IsBinded(const ItemSlot& item) {
  if (const auto* equip = std::get_if<ItemSlotEquip>(&item)) {
    return (equip->item.attribute & kBindedEquipAttribute) != 0 ||
           (equip->option.socket_state & kTradeBlockSocketState) != 0;
  }
  if (const auto* bundle = std::get_if<ItemSlotBundle>(&item)) {
    const int32_t item_id = bundle->base.item_id;
    return (IsBagItem(item_id) ||
            ItemSubType(item_id) == kBindableBundleSubType) &&
           (bundle->attribute & kBindedBundleAttribute) != 0;
  }
  return false;
}

bool IsStorable(const ItemSlot& item) {
  if (const auto* equip = std::get_if<ItemSlotEquip>(&item)) {
    return (equip->item.attribute & kStorableEquipAttribute) != 0;
  }
  if (const auto* bundle = std::get_if<ItemSlotBundle>(&item)) {
    return (bundle->attribute & kStorableBundleAttribute) != 0 &&
           !bundle->base.IsCashItem();
  }
  return false;
}

void SetStorable(ItemSlot& item, const bool storable) {
  if (auto* equip = std::get_if<ItemSlotEquip>(&item)) {
    equip->item.attribute = static_cast<int16_t>(
        storable ? equip->item.attribute | kStorableEquipAttribute
                 : equip->item.attribute & ~kStorableEquipAttribute);
  } else if (auto* bundle = std::get_if<ItemSlotBundle>(&item)) {
    bundle->attribute = static_cast<int16_t>(
        storable ? bundle->attribute | kStorableBundleAttribute
                 : bundle->attribute & ~kStorableBundleAttribute);
  }
}

bool IsOpenBagWithItems(const ItemSlot& item,
                        const character::CharacterData& character) {
  const ItemSlotBase& base = Base(item);
  if (!IsBagItem(base.item_id) || base.bag_index < 0) {
    return false;
  }
  const std::optional<inventory::InventoryType> tab =
      GetInventoryType(base.item_id);
  if (!tab) {
    return false;
  }
  const bool opened = std::ranges::any_of(
      character.records().item_bags, [&](const character::ItemBag& bag) {
        return bag.inventory_type == std::to_underlying(*tab) &&
               std::cmp_equal(bag.bag_index, base.bag_index) &&
               bag.bag_item_id == base.item_id;
      });
  if (!opened) {
    return false;
  }
  const inventory::Inventory& inventory = character.inventory(*tab);
  for (int16_t slot = 0; slot < inventory::kBagSlotCount; ++slot) {
    if (inventory.Find(inventory::BagItemPosition(
            static_cast<uint8_t>(base.bag_index), slot)) != nullptr) {
      return true;
    }
  }
  return false;
}

bool CanTrade(const ItemSlot& item, const character::CharacterData& character) {
  const ItemSlotBase& base = Base(item);
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(base.item_id);
  if (source == nullptr || source->cash() != 0 || base.IsCashItem()) {
    return false;
  }
  if (IsProtected(item)) {
    return false;
  }
  if (const auto* bundle = std::get_if<ItemSlotBundle>(&item);
      bundle != nullptr &&
      (bundle->attribute & kAccountShareTagBundleAttribute) != 0) {
    return false;
  }
  const bool karma = IsStorable(item);
  if ((source->quest() != 0 || IsBinded(item) || source->trade_block() != 0) &&
      !karma) {
    return false;
  }
  return source->account_sharable() == 0 &&
         !IsOpenBagWithItems(item, character);
}

void ClearStorableAfterTrade(ItemSlot& item) {
  if (IsStorable(item)) {
    SetStorable(item, false);
  }
}

bool IsErasedWhenDropped(const ItemSlot& item, const wz::ItemTemplate& source) {
  const auto* equip = std::get_if<ItemSlotEquip>(&item);
  const auto* bundle = std::get_if<ItemSlotBundle>(&item);
  const bool share_tag =
      equip != nullptr
          ? equip->HasAttribute(kAccountShareTagAttribute)
          : bundle != nullptr &&
                (bundle->attribute & kAccountShareTagBundleAttribute) != 0;
  if (source.account_sharable() != 0 || share_tag) {
    return true;
  }
  return (source.quest() != 0 || IsBinded(item) || source.trade_block() != 0) &&
         !IsStorable(item);
}

bool IsBindedWhenEquipped(const wz::ItemTemplate& item) {
  return item.equip_trade_block() != 0;
}

bool BindWhenEquipped(ItemSlotEquip& equip, const wz::ItemTemplate& item) {
  if (!IsBindedWhenEquipped(item) ||
      (equip.item.attribute & kBindedEquipAttribute) != 0) {
    return false;
  }
  equip.item.attribute =
      static_cast<int16_t>(equip.item.attribute | kBindedEquipAttribute);
  return true;
}

bool IsBindedWhenUse(const wz::ItemTemplate& item) {
  return ItemSubType(item.item_id()) == kBindableBundleSubType ||
         item.use_trade_block() != 0;
}

bool BindWhenUsed(ItemSlotBundle& bundle, const wz::ItemTemplate& item) {
  if (!IsBindedWhenUse(item) ||
      (bundle.attribute & kBindedBundleAttribute) != 0) {
    return false;
  }
  bundle.attribute =
      static_cast<int16_t>(bundle.attribute | kBindedBundleAttribute);
  return true;
}

character::NonCombatStatExp GetNonCombatStatExpUpWhenEquipped(
    const wz::ItemTemplate& item) {
  return {item.charisma_exp(), item.insight_exp(), item.will_exp(),
          item.craft_exp(),    item.sense_exp(),   item.charm_exp()};
}

character::NonCombatStatExp TakeNonCombatStatExpUp(
    ItemSlotEquip& equip, const wz::ItemTemplate& item) {
  if (!equip.IsNonCombatStatExpUpItem()) {
    return {};
  }
  character::NonCombatStatExp exp = GetNonCombatStatExpUpWhenEquipped(item);
  // Item.wz cashForceCharmExp has no client reader, the server gives it
  exp[kCharmExpIndex] += item.cash_force_charm_exp();
  if (std::ranges::all_of(exp,
                          [](const int32_t value) { return value <= 0; })) {
    return {};
  }
  equip.ResetNonCombatStatExpUpItem();
  return exp;
}

std::optional<std::string_view> CheckKarmaScissors(
    const ItemSlot& item, const wz::ItemTemplate& source,
    const int32_t karma_type, const bool via_vega) {
  const auto* equip = std::get_if<ItemSlotEquip>(&item);
  const auto* bundle = std::get_if<ItemSlotBundle>(&item);
  if (equip == nullptr && bundle == nullptr) {
    return "not an equip or a bundle";
  }
  if (equip != nullptr ? equip->IsProtectedItem()
                       : (bundle->attribute & kProtectedAttribute) != 0) {
    return "sealed";
  }
  if (equip != nullptr && equip->IsVestige()) {
    return "equipment trace";
  }
  if (equip != nullptr && IsCuttableItem(*equip) &&
      !IsCuttableRemained(*equip)) {
    return "no scissors uses left";
  }
  const bool greed = via_vega && source.item_id() == kGreedPendant;
  bool eligible = source.trade_available() == karma_type;
  if (via_vega && !eligible) {
    const auto name = wz::StringInfo::Get().GetItemName(source.item_id());
    eligible = greed || name.starts_with("Inverse ") ||
               name.starts_with("Pearl Maple ") ||
               name.starts_with("Onyx Maple ");
  }
  if (karma_type <= 0 || !eligible) {
    return "tradeAvailable does not match the scissors";
  }
  const bool share_tag =
      equip != nullptr
          ? equip->HasAttribute(kAccountShareTagAttribute)
          : (bundle->attribute & kAccountShareTagBundleAttribute) != 0;
  if ((!greed && IsStorable(item)) || share_tag) {
    return "already unlocked";
  }
  if (IsBindedWhenEquipped(source) && !IsBinded(item)) {
    return "not bound yet";
  }
  return std::nullopt;
}

void ApplyKarmaScissors(ItemSlot& item) {
  SetStorable(item, true);
  if (auto* equip = std::get_if<ItemSlotEquip>(&item);
      equip != nullptr && IsCuttableRemained(*equip)) {
    --equip->item.cuttable;
  }
}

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
  const int32_t cuttable_count = source.cuttable_count();
  equip.cuttable = cuttable_count > 0 && std::cmp_less_equal(cuttable_count,
                                                             kMaxCuttableCount)
                       ? static_cast<uint8_t>(cuttable_count)
                       : kUnlimitedCuttable;
}

ItemSlot MakeItem(const wz::ItemTemplate& source, const int32_t item_id,
                  const int32_t number, const int64_t sn,
                  const int64_t date_expire) {
  const ItemSlotBase base{.item_id = item_id,
                          .cash_item_sn = 0,
                          .date_expire = date_expire,
                          .bag_index = kNoBagIndex};
  if (GetItemSlotType(item_id) != ItemSlotType::kBundle) {
    util::Rng unused_rng(static_cast<uint64_t>(sn));
    auto made = CreateItem(source, {.item_id = item_id, .count = 1},
                           util::NowUnixMillis(), unused_rng);
    if (made) {
      if (auto* equip = std::get_if<ItemSlotEquip>(&*made)) {
        equip->base = base;
        equip->sn = sn;
      } else if (auto* pet = std::get_if<ItemSlotPet>(&*made)) {
        pet->base = base;
        pet->base.cash_item_sn = sn;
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
    pet.base.cash_item_sn = sn;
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
         bundle.attribute == 0 && !IsRechargeableItem(item_id) &&
         !IsBagItem(item_id);
}

bool IsExpiredGeneralItem(const ItemSlot& item, const int64_t now_unix_millis) {
  const ItemSlotBase& base = Base(item);
  if (!base.IsExpired(now_unix_millis) || base.IsCashItem() ||
      std::holds_alternative<ItemSlotPet>(item)) {
    return false;
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(base.item_id);
  return source != nullptr && source->cash() == 0;
}

namespace {

constexpr std::array<int16_t ItemSlotEquipBase::*, 15> kVariedEquipStats = {
    &ItemSlotEquipBase::str,    &ItemSlotEquipBase::dex,
    &ItemSlotEquipBase::int_,   &ItemSlotEquipBase::luk,
    &ItemSlotEquipBase::max_hp, &ItemSlotEquipBase::max_mp,
    &ItemSlotEquipBase::pad,    &ItemSlotEquipBase::mad,
    &ItemSlotEquipBase::pdd,    &ItemSlotEquipBase::mdd,
    &ItemSlotEquipBase::acc,    &ItemSlotEquipBase::eva,
    &ItemSlotEquipBase::craft,  &ItemSlotEquipBase::speed,
    &ItemSlotEquipBase::jump};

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
  } else if (grant.variance == ItemVariance::kBetter) {
    ApplyBetterItemVariance(equip.item, rng);
  }
  return equip;
}

std::expected<ItemSlotPet, ItemCreateError> CreatePet(
    const wz::ItemTemplate& item, const int64_t now) {
  if (item.category() != kPetFolder) {
    return std::unexpected(ItemCreateError::kNoPetData);
  }
  ItemSlotPet pet;
  pet.pet_name = std::string(wz::StringInfo::Get().GetItemName(item.item_id()));
  pet.level = constants::kNewPetLevel;
  pet.tameness = constants::kNewPetTameness;
  pet.repleteness = constants::kNewPetRepleteness;
  pet.pet_skill = wz::GetPetSkillBits(item);
  if (item.life() > 0) {
    pet.date_dead = now + item.life() * constants::kPetLifeUnitMillis;
  }
  if (item.limited_life() > 0) {
    pet.remain_life = item.limited_life();
    pet.date_dead = std::max(pet.date_dead, now + int64_t{item.limited_life()} *
                                                      util::kMillisPerSecond);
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
  for (const auto stat : kVariedEquipStats) {
    equip.*stat = Vary(equip.*stat, rng);
  }
}

void ApplyBetterItemVariance(ItemSlotEquipBase& equip, util::Rng& rng) {
  for (const auto stat : kVariedEquipStats) {
    const int16_t first = Vary(equip.*stat, rng);
    equip.*stat = std::max(first, Vary(equip.*stat, rng));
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
      .item_id = item.item_id(),
      .cash_item_sn = 0,
      .date_expire = grant.period_millis > 0 ? now + grant.period_millis : 0,
      .bag_index = kNoBagIndex};
  switch (type) {
    case ItemSlotType::kEquip: {
      ItemSlotEquip equip = CreateEquip(item, grant, rng);
      equip.base = base;
      if (const wz::AndroidTemplate* android_template =
              IsAndroidItem(item.item_id()) &&
                      std::in_range<uint8_t>(item.android())
                  ? wz::AndroidInfo::Get().Find(
                        static_cast<uint8_t>(item.android()))
                  : nullptr) {
        equip.android = android::RollAndroidInfo(*android_template, rng);
      }
      InitGrowth(equip, rng);
      if (grant.potential != ItemPotential::kNone) {
        RollDropPotential(
            equip, item, rng,
            grant.potential == ItemPotential::kGuaranteedDropRoll);
      }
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
  const int32_t base_level = std::max(
      0, (item->req_level() + equip.item.inc_req - 1) / kLevelsPerTier);
  const wz::EquipFixedOptions* fixed =
      wz::ItemOptionInfo::Get().GetEquipFixedOptions(equip.base.item_id);
  const int32_t fixed_option_level =
      fixed != nullptr ? fixed->fixed_option_level : 0;
  const size_t fixed_count = fixed != nullptr ? fixed->fixed_options.size() : 0;
  const int32_t cube_ex_base = item->cube_ex_base_option_level();
  const bool cube_ex =
      cube_ex_base != 0 && ((Is9thEventItemLv79(equip.base.item_id) &&
                             equip.base.item_id != k9thEventRingLv79) ||
                            equip.GetCubeExOptLv() != 0);
  for (size_t line = 0; line < levels.size(); ++line) {
    int32_t level = base_level;
    if (fixed_option_level != 0) {
      level = std::max(0, (fixed_option_level - 1) / kLevelsPerTier);
    } else if (line < kMainPotentialOptionCount && cube_ex) {
      level = std::clamp(
          (cube_ex_base - 1) / kLevelsPerTier + equip.GetCubeExOptLv(), 0,
          kMaxCubeLevel);
    } else if (line < fixed_count && fixed->fixed_options[line].level > 0) {
      level = fixed->fixed_options[line].level - 1;
    }
    levels[line] = level >= 0 && level <= kMaxLevel ? level : 0;
  }
  return levels;
}

bool IsNickItem(const int32_t item_id) {
  return item_id / kItemCategoryDivisor == kNickItemCategory;
}

int32_t GetActiveNickItem(const character::CharacterData& character) {
  return util::ParseInt32Prefix(character.GetQuest(kActiveNickItemQuestId));
}

int32_t GetSoulOptionLevel(const wz::ItemTemplate& weapon) {
  constexpr int32_t kLevelsPerTier = 10;
  return (weapon.req_level() - 1) / kLevelsPerTier;
}

}  // namespace lonems::game::item

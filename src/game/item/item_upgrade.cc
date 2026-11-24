#include "game/item/item_upgrade.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/constants/item/enchant_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/equipment_enchant.h"
#include "game/item/ex_grade_option.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "util/rng.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::game::item {

namespace {

using constants::HammerRefusal;
using constants::ItemUpgradeResult;

constexpr int32_t kEquipTab = 1;
constexpr int16_t kMaxEquipStat = std::numeric_limits<int16_t>::max();

[[nodiscard]] int16_t AddEquipStat(const int16_t value, const int32_t amount) {
  return static_cast<int16_t>(
      std::clamp<int32_t>(value + amount, 0, kMaxEquipStat));
}

[[nodiscard]] int32_t GetIucMax(const wz::ItemTemplate& equip_item) {
  return equip_item.info_ints().Has(wz::ItemInfoInt::kIucMax)
             ? equip_item.iuc_max()
             : constants::kDefaultIucMax;
}

// is_white_upgrade_item 0x709CD0
[[nodiscard]] constexpr bool IsWhiteUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20490;
}

// is_acc_upgrade_item 0x709CA0
[[nodiscard]] constexpr bool IsAccUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20492;
}

// is_new_upgrade_item 0x709E20
[[nodiscard]] constexpr bool IsNewUpgradeItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 2046 || item_id / 100 == 20478 ||
         item_id / 100 == 20479 || item_id == 2044000;
}

// is_durability_upgrade_item 0x709EA0
[[nodiscard]] constexpr bool IsDurabilityUpgradeItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 2047 && item_id / 100 != 20478 &&
         item_id / 100 != 20479 && item_id != 2044000;
}

// is_new_pet_equip_upgrade_item 0x709EF0
[[nodiscard]] constexpr bool IsNewPetEquipUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20488;
}

[[nodiscard]] bool IsOneHandWeapon(const int32_t equip_id) {
  const auto type = std::to_underlying(character::GetWeaponType(equip_id));
  return type >= 21 && type <= 39;
}

// is_correct_upgrade_equip LABEL_72: the armour part classes
[[nodiscard]] constexpr bool IsArmorPartClass(const int32_t part_class) {
  return part_class == 0 || (part_class > 3 && part_class <= 10);
}

// The same function's set of accessory and armour classes
[[nodiscard]] constexpr bool IsAccessoryPartClass(const int32_t part_class) {
  return (part_class >= 1 && part_class <= 3) ||
         (part_class >= 11 && part_class <= 14);
}

// The same function's machine heart scroll ranges
[[nodiscard]] constexpr bool IsMachineHeartScroll(const int32_t item_id) {
  return (item_id >= 2040000 && item_id <= 2041399) ||
         (item_id >= 2042100 && item_id <= 2042499) ||
         (item_id >= 2043000 && item_id <= 2045999) ||
         (item_id >= 2046000 && item_id <= 2046999) ||
         (item_id >= 2048000 && item_id <= 2048199) ||
         (item_id >= 2048400 && item_id <= 2048999) ||
         (item_id >= 2049200 && item_id <= 2049299) ||
         (item_id >= 2047800 && item_id <= 2047999) ||
         (item_id >= 2640000 && item_id <= 2643999);
}

[[nodiscard]] bool IsInRange(const int32_t value, const int32_t first,
                             const int32_t count) {
  return static_cast<uint32_t>(value - first) <= static_cast<uint32_t>(count);
}

// The CP 201 families that go to another sender in TryUseConsumeItemOnEquip
[[nodiscard]] bool IsOtherUpgradeFamily(const int32_t item_id) {
  return IsHyperUpgradeItem(item_id) || IsExItemUpgradeItem(item_id) ||
         IsItemOptionUpgradeItem(item_id) || IsEpicUpgradeItem(item_id) ||
         IsUniqueUpgradeItem(item_id) || IsEventUpgradeItem(item_id) ||
         IsAdditionalOptionUpgradeItem(item_id) ||
         IsItemSkillSocketUpgradeItem(item_id) ||
         IsItemSkillOptionUpgradeItem(item_id) ||
         IsHammerUpgradeItem(item_id) || ItemSubType(item_id) == 249;
}

// CheckEQPLevelForUpgrade 0x986670
[[nodiscard]] bool CheckEqpLevelForUpgrade(const wz::ItemTemplate& scroll,
                                           const int32_t req_level) {
  if (scroll.limited_lv() != 0) {
    return true;
  }
  const int32_t max = scroll.info_ints().Has(wz::ItemInfoInt::kReqEquipLevelMax)
                          ? scroll.req_equip_level_max()
                          : constants::kDefaultReqEquipLevelMax;
  return scroll.req_equip_level_min() <= req_level && req_level <= max;
}

// _CorrectUpgradeItem 0x710630
[[nodiscard]] UpgradeRefusal CorrectUpgradeItem(const wz::ItemTemplate& scroll,
                                                const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  const int32_t scroll_id = scroll.item_id();
  const int32_t req_level = GetUpgradeReqLevel(equip, target.equip_item);
  if (equip.IsProtectedItem()) {
    return "equip sealed";
  }
  if (scroll.special_item() != 0 &&
      scroll.special_item() != equip.base.item_id) {
    return "scroll is for another item";
  }
  if (!CheckEqpLevelForUpgrade(scroll, req_level)) {
    return "equip level outside the scroll's range";
  }
  if (IsGrowthOptionEnchantItem(scroll_id) ||
      IsPassiveSkillOptionEnchantItem(scroll_id)) {
    return "growth and passive enchant scrolls are not supported";
  }
  if (equip.base.IsCashItem() || target.equip_item.cash() != 0) {
    return "cash item";
  }
  if (IsInnocentUpgradeItem(scroll_id)) {
    if (scroll.reset_ruc() != 0) {
      if ((equip.item.item_state & kRucInnocentUsedItemState) != 0) {
        return "upgrade reset already used";
      }
      if (equip.item.ruc > 0) {
        return "upgrades still left";
      }
    }
    if (scroll.limited_lv() != 0 && scroll.limited_lv() < req_level) {
      return "equip level above the scroll's limit";
    }
    return CheckAvailableInnocentItem(target);
  }
  if (target.equip_item.tuc() == 0) {
    return "equip takes no scrolls";
  }
  if (scroll.recover() != 0) {
    return FailedUpgradeSlots(equip, target.equip_item) > 0
               ? UpgradeRefusal{}
               : UpgradeRefusal{"no failed slot to recover"};
  }
  if (equip.item.ruc == 0) {
    return "no upgrades left";
  }
  return std::nullopt;
}

// EquipHelper::_CheckModifyEquipItem_UpgradeAssist_Barrier 0x7108C0
[[nodiscard]] UpgradeRefusal CheckBarrier(const wz::ItemTemplate& assist,
                                          const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  if (equip.HasAttribute(kBarrierAttribute)) {
    return "barrier already active";
  }
  if (equip.option.chuc >= constants::kBarrierMaxChuc) {
    return "too many stars for a barrier";
  }
  if (target.equip_item.tuc() == 0 ||
      equip.option.chuc == GetHyperUpgradeCapacity(equip, target.equip_item)) {
    return "barrier refused for this item";
  }
  if (IsPetEquipItem(equip.base.item_id)) {
    return "barrier on pet equipment";
  }
  const int32_t max_superior = assist.max_superior_eqp();
  if (target.equip_item.superior_eqp() != 0) {
    if (max_superior == 0) {
      return "barrier refused for superior items";
    }
    if (std::cmp_greater_equal(equip.option.chuc, max_superior)) {
      return "too many stars for this barrier";
    }
  } else if (max_superior > 0) {
    return "barrier only for superior items";
  }
  return std::nullopt;
}

// _UpgradeAssist LuckyDay 0x70C330
[[nodiscard]] UpgradeRefusal CheckLuckyDay(const ItemSlotEquip& equip) {
  if (equip.HasAttribute(kLuckyDayAttribute)) {
    return "lucky day already active";
  }
  return equip.item.ruc == 0 ? UpgradeRefusal{"no upgrades left"}
                             : UpgradeRefusal{};
}

void ApplyChaos(const wz::ItemTemplate& scroll, ItemSlotEquipBase& equip,
                util::Rng& rng) {
  const int32_t range = scroll.inc_rand_vol() != 0
                            ? constants::kChaosIncRandVolStatRange
                            : constants::kChaosStatRange;
  const int32_t low = scroll.no_negative() != 0 ? 0 : -range;
  for (int16_t* stat : {&equip.str, &equip.dex, &equip.int_, &equip.luk,
                        &equip.pad, &equip.mad, &equip.pdd, &equip.mdd,
                        &equip.acc, &equip.eva, &equip.speed, &equip.jump}) {
    if (*stat > 0) {
      *stat = AddEquipStat(*stat, rng.NextInt(low, range));
    }
  }
  for (int16_t* stat : {&equip.max_hp, &equip.max_mp}) {
    if (*stat > 0) {
      *stat = AddEquipStat(
          *stat, rng.NextInt(low, range) * constants::kChaosHpMpMultiplier);
    }
  }
}

// is_extendable_bodypart 0x709B90
[[nodiscard]] constexpr bool IsExtendableBodypart(const BodyPart part) {
  switch (part) {
    case BodyPart::kCap:
    case BodyPart::kFaceAcc:
    case BodyPart::kEyeAcc:
    case BodyPart::kEarAcc:
    case BodyPart::kClothes:
    case BodyPart::kPants:
    case BodyPart::kShoes:
    case BodyPart::kGloves:
    case BodyPart::kCape:
    case BodyPart::kWeapon:
    case BodyPart::kPendant:
    case BodyPart::kBelt:
    case BodyPart::kPocket:
      return true;
    default:
      return false;
  }
}

// The flame's own node beside info, the equips a flame like 2048726 is for
constexpr std::string_view kExItemReqKey = "req";

constexpr std::string_view kOnlyUpgradeKey = "onlyUpgrade";
constexpr std::string_view kAbilityTimeLimitedKey = "abilityTimeLimited";

[[nodiscard]] bool IsListedExItemEquip(const wz::ItemTemplate& flame,
                                       const int32_t equip_id) {
  return flame.property()[kExItemReqKey].ListsIntOrEmpty(equip_id);
}

void UseUpgradeSlot(ItemSlotEquipBase& equip) {
  equip.ruc = static_cast<uint8_t>(std::max(0, equip.ruc - 1));
  equip.cuc = static_cast<uint8_t>(
      std::min<int32_t>(equip.cuc + 1, std::numeric_limits<uint8_t>::max()));
}

}  // namespace

UpgradeCashSlotItemType GetUpgradeCashSlotItemType(const int32_t item_id) {
  const int32_t hundreds = item_id % kItemGroupDivisor / 100;
  switch (item_id / kItemGroupDivisor) {
    case 5063:
      return hundreds == 1 ? UpgradeCashSlotItemType::kLuckyBarrier
                           : UpgradeCashSlotItemType::kLuckyDay;
    case 5064:
      switch (hundreds) {
        case 1:
          return UpgradeCashSlotItemType::kRucBarrier;
        case 2:
          return UpgradeCashSlotItemType::kInnocent;
        case 3:
          return UpgradeCashSlotItemType::kScrollBarrier;
        case 4:
          return UpgradeCashSlotItemType::kReturnEffect;
        default:
          return UpgradeCashSlotItemType::kBarrier;
      }
    case 5068:
      if (hundreds == 1) {
        return UpgradeCashSlotItemType::kPetRucBarrier;
      }
      return hundreds == 2 ? UpgradeCashSlotItemType::kPetScrollBarrier
                           : UpgradeCashSlotItemType::kPetLuckyDay;
    default:
      return IsViciousHammerItem(item_id)
                 ? UpgradeCashSlotItemType::kViciousHammer
                 : UpgradeCashSlotItemType::kNone;
  }
}

bool IsLuckyDayItem(const int32_t item_id) {
  const UpgradeCashSlotItemType type = GetUpgradeCashSlotItemType(item_id);
  return type == UpgradeCashSlotItemType::kLuckyDay ||
         type == UpgradeCashSlotItemType::kPetLuckyDay ||
         item_id / kItemGroupDivisor == 2530;
}

bool IsRucBarrierItem(const int32_t item_id) {
  const UpgradeCashSlotItemType type = GetUpgradeCashSlotItemType(item_id);
  return type == UpgradeCashSlotItemType::kRucBarrier ||
         type == UpgradeCashSlotItemType::kPetRucBarrier ||
         item_id / kItemGroupDivisor == 2532;
}

bool IsScrollBarrierItem(const int32_t item_id) {
  const UpgradeCashSlotItemType type = GetUpgradeCashSlotItemType(item_id);
  return type == UpgradeCashSlotItemType::kScrollBarrier ||
         type == UpgradeCashSlotItemType::kPetScrollBarrier ||
         item_id == 2533001 || item_id == 2533000;
}

bool IsUpgradeAssistItem(const int32_t item_id) {
  const UpgradeCashSlotItemType type = GetUpgradeCashSlotItemType(item_id);
  return IsLuckyDayItem(item_id) || type == UpgradeCashSlotItemType::kBarrier ||
         item_id / kItemGroupDivisor == 2531 || IsRucBarrierItem(item_id) ||
         IsScrollBarrierItem(item_id) ||
         type == UpgradeCashSlotItemType::kLuckyBarrier ||
         type == UpgradeCashSlotItemType::kReturnEffect;
}

bool IsInnocentUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20496 || GetUpgradeCashSlotItemType(item_id) ==
                                       UpgradeCashSlotItemType::kInnocent;
}

bool IsNewSubWeapon(const int32_t item_id) {
  const int32_t group = item_id / 10;
  return (group >= 135220 && group <= 135229) ||
         (group >= 135290 && group <= 135297) || item_id / 100 == 13531;
}

bool IsSubWeapon(const int32_t item_id) {
  const int32_t sub_type = ItemSubType(item_id);
  const int32_t offset = item_id - 1'350'000;
  const int32_t group = item_id / kItemGroupDivisor;
  return sub_type == 134 ||
         (sub_type == 135 &&
          (offset < 2200 || (offset >= 2300 && offset < 2830))) ||
         group == 1098 || group == 1099 || IsNewSubWeapon(item_id) ||
         sub_type == 109 || item_id / 100 == 13530;
}

bool IsTucIgnoreItem(const int32_t item_id) {
  static constexpr std::array<int32_t, 20> kTucIgnoreItems = {
      1099004, 1098003, 1352703, 1352707, 1352503, 1352604, 1353004,
      1099009, 1353005, 1352705, 1352605, 1352505, 1098005, 1099010,
      1352303, 1099011, 1099012, 1352506, 1352606, 1098006};
  const int32_t offset = item_id - 1'350'000;
  const bool secondary = ItemSubType(item_id) == 135;
  return (secondary && offset < 2200) ||
         (secondary && offset >= 2400 && offset < 2500) ||
         ItemSubType(item_id) == 119 || IsNewSubWeapon(item_id) ||
         std::ranges::contains(kTucIgnoreItems, item_id) ||
         (secondary && offset >= 2800 && offset < 2830);
}

bool IsCorrectUpgradeEquip(const int32_t scroll_id, const int32_t equip_id) {
  if (IsInRange(equip_id, 1113045, 2) || IsInRange(equip_id, 1113049, 2) ||
      IsInRange(equip_id, 1113136, 2) || IsInRange(equip_id, 1113139, 2)) {
    return false;
  }
  if (ItemSubType(scroll_id) == 249 || IsHammerUpgradeItem(scroll_id)) {
    return true;
  }
  if ((!IsUpgradeItem(scroll_id) && GetUpgradeCashSlotItemType(scroll_id) !=
                                        UpgradeCashSlotItemType::kInnocent) ||
      equip_id / kItemTypeDivisor != kEquipTab) {
    return false;
  }
  if (((IsWhiteUpgradeItem(scroll_id) || scroll_id / 100 == 20491 ||
        IsInRange(scroll_id, 2049105, 5)) &&
       !IsPetEquipItem(equip_id)) ||
      IsHyperUpgradeItem(scroll_id) || IsItemOptionUpgradeItem(scroll_id) ||
      IsEventUpgradeItem(scroll_id) || IsInnocentUpgradeItem(scroll_id) ||
      IsEpicUpgradeItem(scroll_id) ||
      (((scroll_id >= 2046581 && scroll_id <= 2046620) ||
        IsInRange(scroll_id, 2046633, 15)) &&
       equip_id >= 1152094 && equip_id <= 1152098) ||
      IsUniqueUpgradeItem(scroll_id) || IsAllEquipUpgradeItem(scroll_id) ||
      IsGrowthOptionEnchantItem(scroll_id)) {
    return true;
  }
  if (IsPassiveSkillOptionEnchantItem(scroll_id)) {
    return character::GetWeaponType(equip_id) != WeaponType::kNone;
  }
  if (IsExItemUpgradeItem(scroll_id)) {
    return true;
  }
  const int32_t scroll_class = scroll_id % kItemSubTypeDivisor / 100;
  const int32_t part_class = equip_id / kItemSubTypeDivisor % 100;
  const bool heart = IsMachineHeart(equip_id);
  if (heart && !IsUpgradeItem261(scroll_id)) {
    return IsMachineHeartScroll(scroll_id);
  }
  if (IsAccUpgradeItem(scroll_id)) {
    return (part_class >= 11 && part_class <= 13) || part_class == 15;
  }
  if (scroll_id / kItemGroupDivisor == 2615) {
    return scroll_id % kItemSubTypeDivisor / kItemGroupDivisor == 5 &&
           IsAccessoryPartClass(part_class);
  }
  if (IsUpgradeItem261(scroll_id)) {
    if (heart) {
      const int32_t tens = scroll_class / 10;
      return tens > 0 && (tens <= 3 || tens == 6);
    }
    if (scroll_id >= 2616100 && scroll_id <= 2616103) {
      return inventory::IsTwoHandWeapon(equip_id);
    }
    switch (scroll_class / 10) {
      case 2:
        return inventory::IsTwoHandWeapon(equip_id);
      case 3:
        return IsOneHandWeapon(equip_id);
      case 6:
        return IsArmorPartClass(part_class);
      default:
        return false;
    }
  }
  if (IsNewUpgradeItem(scroll_id) || IsDurabilityUpgradeItem(scroll_id) ||
      IsNewPetEquipUpgradeItem(scroll_id)) {
    switch (scroll_class % 10) {
      case 0:
        if (scroll_id == 2044000) {
          return inventory::IsTwoHandWeapon(equip_id);
        }
        return scroll_id / 100 == 20479 ? IsArmorPartClass(part_class)
                                        : IsInRange(part_class, 21, 18);
      case 1:
        return inventory::IsTwoHandWeapon(equip_id);
      case 2:
      case 5:
      case 6:
        return IsArmorPartClass(part_class);
      case 3:
      case 7:
      case 8:
        if (scroll_id / 100 == 20478) {
          return inventory::IsTwoHandWeapon(equip_id);
        }
        return scroll_id / 100 != 20488 ? IsAccessoryPartClass(part_class)
                                        : IsPetEquipItem(equip_id);
      case 9:
        return scroll_id / 100 == 20479 ? IsArmorPartClass(part_class)
                                        : IsInRange(part_class, 21, 18);
      default:
        return true;
    }
  }
  if (IsExtendUpgradeItem(scroll_id)) {
    switch (scroll_class / 10) {
      case 0:
        return IsInRange(part_class, 21, 18);
      case 1:
        return inventory::IsTwoHandWeapon(equip_id);
      case 2:
        return IsArmorPartClass(part_class);
      case 3:
        return IsAccessoryPartClass(part_class);
      default:
        return false;
    }
  }
  return scroll_class == part_class;
}

int32_t FailedUpgradeSlots(const ItemSlotEquip& equip,
                           const wz::ItemTemplate& equip_item) {
  return equip_item.tuc() + equip.donor_slots + equip.GetIucUsed() -
         equip.item.ruc - equip.item.cuc;
}

UpgradeRefusal CheckAvailableInnocentItem(const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  const int32_t id = equip.base.item_id;
  if (equip.base.date_expire != 0) {
    return "temporary item";
  }
  if (target.equip_item.quest() != 0) {
    return "quest item";
  }
  if (equip.HasAttribute(kAccountShareTagAttribute)) {
    return "sharing tag applied";
  }
  if (equip.HasAttribute(kReturnEffectAttribute)) {
    return "return scroll applied";
  }
  if (equip.IsProtectedItem()) {
    return "sealed item";
  }
  if (target.equip_item.expire_on_logout() != 0 ||
      (target.equip_item.unchangeable() != 0 && !IsZeroWeaponItem(id)) ||
      (id >= 1182000 && id <= 1182005) || target.equip_item.tuc() == 0) {
    return "innocence refused for this item";
  }
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  return std::nullopt;
}

bool IsHubsvrCoreField(const uint32_t field_id) {
  const bool hub =
      field_id - 340'000'000U > 8 && field_id != 340'000'009 &&
      (field_id - 814'040'000U <= 20 || field_id - 814'041'000U <= 999 ||
       field_id / 10'000'000 == 34);
  return hub || field_id / 1'000'000 == 933 || field_id / 10'000 == 93210 ||
         field_id / 1'000 == 924041 || field_id / 1'000 == 924044 ||
         field_id / 1'000 == 924040 || field_id / 1'000 == 924042;
}

UpgradeRefusal CheckModifyEquipItem(const wz::ItemTemplate& scroll,
                                    const bool scroll_protected,
                                    const UpgradeTarget& target) {
  const int32_t scroll_id = scroll.item_id();
  if (scroll_protected) {
    return "scroll sealed";
  }
  if (target.equip.IsVestige()) {
    return "equipment trace";
  }
  if (IsOtherUpgradeFamily(scroll_id)) {
    return "not a CP 201 scroll";
  }
  if (!IsCorrectUpgradeEquip(scroll_id, target.equip.base.item_id)) {
    return "scroll is not for this equip";
  }
  return CorrectUpgradeItem(scroll, target);
}

std::optional<int32_t> GetVegaScrollSuccess(const wz::ItemTemplate& scroll,
                                            const int32_t spell_id) {
  if (scroll.cash() != 0 || !IsUpgradeItem(scroll.item_id()) ||
      IsOtherUpgradeFamily(scroll.item_id())) {
    return std::nullopt;
  }
  if (spell_id == 0 && scroll.recover() != 0) {
    return scroll.info_ints().Has(wz::ItemInfoInt::kSuccess)
               ? scroll.success()
               : constants::kMaxSuccessPercent;
  }
  if (spell_id == kVegaSpell10 &&
      (scroll.success() == 10 || scroll.success() == 15)) {
    return 30;
  }
  if (spell_id == kVegaSpell60 &&
      (scroll.success() == 60 || scroll.success() == 65)) {
    return 90;
  }
  return std::nullopt;
}

UpgradeRefusal CheckUpgradeAssist(const int32_t assist_id,
                                  const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  const wz::ItemTemplate* assist = wz::ItemInfo::Get().GetItem(assist_id);
  if (assist == nullptr || !IsUpgradeAssistItem(assist_id)) {
    return "not an assist item";
  }
  if (equip.IsProtectedItem()) {
    return "equip sealed";
  }
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  const bool pet = IsPetEquipItem(equip.base.item_id);
  if (IsPetEquipBarrierItem(assist_id) && !pet) {
    return "pet equipment only";
  }
  if (assist->limited_lv() != 0 &&
      assist->limited_lv() < GetUpgradeReqLevel(equip, target.equip_item)) {
    return "equip level above the item's limit";
  }
  const UpgradeCashSlotItemType type = GetUpgradeCashSlotItemType(assist_id);
  if (type == UpgradeCashSlotItemType::kReturnEffect) {
    if (equip.HasAttribute(kRucBarrierAttribute | kReturnEffectAttribute)) {
      return "safety or return scroll already active";
    }
    if (equip.item.ruc == 0 || target.equip_item.tuc() == 0 ||
        target.equip_item.cash() != 0 || equip.base.IsCashItem() ||
        IsZeroWeaponItem(equip.base.item_id) || equip.sn <= 0) {
      return "equipment cannot use a return scroll";
    }
    return std::nullopt;
  }
  if (type == UpgradeCashSlotItemType::kLuckyBarrier) {
    if (equip.HasAttribute(kBarrierAttribute) ||
        equip.HasAttribute(kLuckyDayAttribute)) {
      return "lucky barrier already active";
    }
    if (UpgradeRefusal refused = CheckBarrier(*assist, target)) {
      return refused;
    }
    return CheckLuckyDay(equip);
  }
  if (IsLuckyDayItem(assist_id)) {
    return CheckLuckyDay(equip);
  }
  if (IsRucBarrierItem(assist_id)) {
    if (equip.HasAttribute(kReturnEffectAttribute)) {
      return "return scroll active";
    }
    if (equip.HasAttribute(kRucBarrierAttribute)) {
      return "safety already active";
    }
    if (equip.item.ruc == 0) {
      return "no upgrades left";
    }
    return target.equip_item.tuc() == 0 ? UpgradeRefusal{"no upgrade slots"}
                                        : UpgradeRefusal{};
  }
  if (IsScrollBarrierItem(assist_id)) {
    if (equip.HasAttribute(kScrollBarrierAttribute)) {
      return "recovery already active";
    }
    if ((pet && equip.item.ruc == 0) || target.equip_item.tuc() == 0) {
      return "recovery refused for this item";
    }
    return std::nullopt;
  }
  return CheckBarrier(*assist, target);
}

int16_t GetUpgradeAssistAttribute(const int32_t assist_id) {
  const UpgradeCashSlotItemType type = GetUpgradeCashSlotItemType(assist_id);
  if (type == UpgradeCashSlotItemType::kReturnEffect) {
    return kReturnEffectAttribute;
  }
  if (type == UpgradeCashSlotItemType::kLuckyBarrier) {
    return kBarrierAttribute | kLuckyDayAttribute;
  }
  if (IsLuckyDayItem(assist_id)) {
    return kLuckyDayAttribute;
  }
  if (IsRucBarrierItem(assist_id)) {
    return kRucBarrierAttribute;
  }
  if (IsScrollBarrierItem(assist_id)) {
    return kScrollBarrierAttribute;
  }
  return kBarrierAttribute;
}

UpgradeRefusal CheckHyperModifyEquipItem(const wz::ItemTemplate& scroll,
                                         const bool scroll_protected,
                                         const UpgradeTarget& target) {
  if (scroll_protected) {
    return "scroll sealed";
  }
  if (!IsHyperUpgradeItem(scroll.item_id())) {
    return "not a star scroll";
  }
  const int32_t force = scroll.force_upgrade();
  if (force != 0 && std::cmp_less_equal(force, target.equip.option.chuc)) {
    return "the item already has that many stars";
  }
  return CheckHyperUpgrade(
      GetHyperUpgradeType(scroll.item_id(), target.equip_item), target);
}

bool IsOnlyUpgradeItem(const int32_t scroll_id,
                       const wz::ItemTemplate& equip_item) {
  return equip_item.info()[kOnlyUpgradeKey].ListsIntOrEmpty(scroll_id);
}

bool IsAbilityTimeLimitedItem(const UpgradeTarget& target) {
  return target.equip.base.date_expire != 0 &&
         static_cast<bool>(target.equip_item.info()[kAbilityTimeLimitedKey]);
}

UpgradeRefusal CheckUpgradeToExItemEquipItem(const wz::ItemTemplate& flame,
                                             const bool flame_protected,
                                             const UpgradeTarget& target,
                                             const int32_t job_id) {
  const ItemSlotEquip& equip = target.equip;
  const int32_t flame_id = flame.item_id();
  const int32_t equip_id = equip.base.item_id;
  if (!IsExItemUpgradeItem(flame_id)) {
    return "not a flame";
  }
  if (flame_protected) {
    return "flame sealed";
  }
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  if (equip.IsProtectedItem()) {
    return "equip sealed";
  }
  if (flame.special_item() != 0 && flame.special_item() != equip_id) {
    return "flame is for another item";
  }
  if (!IsOnlyUpgradeItem(flame_id, target.equip_item)) {
    return "equip refuses this flame";
  }
  if (IsCorrectUpgradeEquip(flame_id, equip_id)) {
    if (!CheckEqpLevelForUpgrade(
            flame, GetUpgradeReqLevel(equip, target.equip_item))) {
      return "equip level outside the flame's range";
    }
    if (IsAbilityTimeLimitedItem(target)) {
      return "limited time stats active";
    }
  }
  const bool extended =
      (equip.item.special_attribute & kItemExtendedSpecialAttribute) != 0;
  if (extended && flame.ex_new() == 0) {
    return "extended equip needs a new flame";
  }
  const character::Gender gender = job::IsZeroJob(job_id)
                                       ? character::Gender::kNone
                                       : character::GetGenderFromId(equip_id);
  if (!IsExtendableBodypart(character::GetBodyPartFromItem(equip_id, gender)) &&
      flame.special_item() == 0 && !extended) {
    return "flames do not fit this body part";
  }
  if (equip.base.IsCashItem() || target.equip_item.cash() != 0) {
    return "cash item";
  }
  if (!IsListedExItemEquip(flame, equip_id)) {
    return "flame is for other equips";
  }
  return std::nullopt;
}

std::optional<HammerRefusal> CheckHammerUpgrade(const UpgradeTarget& target,
                                                const bool zero_window) {
  const ItemSlotEquip& equip = target.equip;
  const int32_t id = equip.base.item_id;
  if (std::ranges::contains(constants::kHammerBlockedItems, id)) {
    return HammerRefusal::kViciousBlocked;
  }
  if (id / kItemTypeDivisor != kEquipTab || IsInRange(id, 1113045, 2) ||
      IsInRange(id, 1113049, 2) || IsInRange(id, 1113136, 2) ||
      IsInRange(id, 1113139, 2) || target.equip_item.tuc() <= 0 ||
      IsPetEquipItem(id) || equip.base.IsCashItem() ||
      target.equip_item.cash() != 0 || equip.IsVestige() ||
      IsZeroWeaponItem(id) != zero_window) {
    return HammerRefusal::kNotUpgradable;
  }
  if (equip.GetIucUsed() >= GetIucMax(target.equip_item)) {
    return HammerRefusal::kAlreadyMax;
  }
  return std::nullopt;
}

UpgradeStats GetUpgradeStats(const wz::ItemTemplate& scroll) {
  return {.str = scroll.inc_str(),
          .dex = scroll.inc_dex(),
          .int_ = scroll.inc_int(),
          .luk = scroll.inc_luk(),
          .max_hp = scroll.inc_mhp(),
          .max_mp = scroll.inc_mmp(),
          .pad = scroll.inc_pad(),
          .mad = scroll.inc_mad(),
          .pdd = scroll.inc_pdd(),
          .mdd = scroll.inc_mdd(),
          .acc = scroll.inc_acc(),
          .eva = scroll.inc_eva(),
          .speed = scroll.inc_speed(),
          .jump = scroll.inc_jump()};
}

void ApplyUpgradeStats(const UpgradeStats& stats, ItemSlotEquipBase& equip) {
  equip.str = AddEquipStat(equip.str, stats.str);
  equip.dex = AddEquipStat(equip.dex, stats.dex);
  equip.int_ = AddEquipStat(equip.int_, stats.int_);
  equip.luk = AddEquipStat(equip.luk, stats.luk);
  equip.max_hp = AddEquipStat(equip.max_hp, stats.max_hp);
  equip.max_mp = AddEquipStat(equip.max_mp, stats.max_mp);
  equip.pad = AddEquipStat(equip.pad, stats.pad);
  equip.mad = AddEquipStat(equip.mad, stats.mad);
  equip.pdd = AddEquipStat(equip.pdd, stats.pdd);
  equip.mdd = AddEquipStat(equip.mdd, stats.mdd);
  equip.acc = AddEquipStat(equip.acc, stats.acc);
  equip.eva = AddEquipStat(equip.eva, stats.eva);
  equip.speed = AddEquipStat(equip.speed, stats.speed);
  equip.jump = AddEquipStat(equip.jump, stats.jump);
  UseUpgradeSlot(equip);
}

bool HasUsedUpgradeSlots(const ItemSlotEquip& equip,
                         const wz::ItemTemplate& equip_item) {
  return equip.item.cuc > 0 || equip.item.ruc < equip_item.tuc() +
                                                    equip.donor_slots +
                                                    equip.GetIucUsed();
}

bool RecoverUpgradeSlot(ItemSlotEquip& equip,
                        const wz::ItemTemplate& equip_item) {
  if (FailedUpgradeSlots(equip, equip_item) <= 0) {
    return false;
  }
  ++equip.item.ruc;
  return true;
}

void ResetUpgrade(ItemSlotEquip& equip, const wz::ItemTemplate& equip_item) {
  const ExGradeLines flame =
      DecodeExGradeOption(equip.item.ex_grade_option).value_or(ExGradeLines{});
  static_cast<void>(ReplaceExGradeLines(flame, {}, equip_item, equip.item));
  ApplyEquipTemplate(equip_item, equip.item);
  equip.item.ruc =
      static_cast<uint8_t>(std::min(255, equip.item.ruc + equip.donor_slots));
  if (!ReplaceExGradeLines({}, flame, equip_item, equip.item)) {
    equip.item.ex_grade_option = 0;
  }
  equip.item.cuc = 0;
  equip.item.iuc &= ~kIucUsedMask;
  equip.item.item_state &=
      ~(kHyperUpgradeItemState | kAmazingHyperUpgradeItemStates);
  equip.option.chuc = 0;
}

UpgradeOutcome UseUpgradeItem(const wz::ItemTemplate& scroll,
                              const UpgradeTarget& target,
                              const UpgradeRates& rates, util::Rng& rng) {
  const ItemSlotEquip& equip = target.equip;
  const bool innocence = IsInnocentUpgradeItem(scroll.item_id());
  const bool clean_slate = !innocence && scroll.recover() != 0;
  const bool chaos = !innocence && !clean_slate && scroll.randstat() != 0;
  const bool slot_using = !innocence && !clean_slate;
  int32_t rate = scroll.info_ints().Has(wz::ItemInfoInt::kSuccess)
                     ? scroll.success()
                     : constants::kMaxSuccessPercent;
  rate = rates.vega_success.value_or(rate);
  if (scroll.perfect_reset() != 0) {
    rate = constants::kMaxSuccessPercent;
  }
  if (equip.HasAttribute(kLuckyDayAttribute)) {
    rate += constants::kLuckyDayBonusPercent;
  }
  if (slot_using && !chaos) {
    rate += rates.item_upgrade_bonus_r;
  }
  UpgradeOutcome out{.result = ItemUpgradeResult::kSuccess,
                     .consume_scroll = true,
                     .equip = equip};
  ItemSlotEquipBase& item = out.equip.item;
  if (rng.RollIfUncertain(std::min(rate, constants::kMaxSuccessPercent),
                          constants::kMaxSuccessPercent)) {
    if (innocence && scroll.reset_ruc() != 0) {
      item.ruc = static_cast<uint8_t>(
          std::max(0, FailedUpgradeSlots(equip, target.equip_item)));
      item.item_state |= kRucInnocentUsedItemState;
    } else if (innocence) {
      ResetUpgrade(out.equip, target.equip_item);
    } else if (clean_slate) {
      static_cast<void>(RecoverUpgradeSlot(out.equip, target.equip_item));
    } else if (chaos) {
      ApplyChaos(scroll, item, rng);
      UseUpgradeSlot(item);
    } else {
      ApplyUpgradeStats(GetUpgradeStats(scroll), item);
    }
  } else {
    out.result = ItemUpgradeResult::kFail;
    out.consume_scroll = !equip.HasAttribute(kScrollBarrierAttribute);
    if (!target.indestructible && scroll.cursed() > 0 &&
        rng.RollIfUncertain(scroll.cursed(), constants::kMaxSuccessPercent) &&
        !equip.HasAttribute(kBarrierAttribute) &&
        !rng.RollIfUncertain(rates.item_cursed_protect_r,
                             constants::kMaxSuccessPercent)) {
      out.result = ItemUpgradeResult::kDestroyed;
    } else if (slot_using && !equip.HasAttribute(kRucBarrierAttribute) &&
               !rng.RollIfUncertain(rates.item_tuc_protect_r,
                                    constants::kMaxSuccessPercent)) {
      item.ruc = static_cast<uint8_t>(std::max(0, item.ruc - 1));
    }
  }
  item.attribute =
      static_cast<int16_t>(item.attribute & ~kUpgradeAssistAttributes);
  if (slot_using) {
    item.attribute =
        static_cast<int16_t>(item.attribute & ~kReturnEffectAttribute);
  }
  return out;
}

UpgradeOutcome UseHyperUpgradeItem(const wz::ItemTemplate& scroll,
                                   const UpgradeTarget& target,
                                   util::Rng& rng) {
  const ItemSlotEquip& equip = target.equip;
  const HyperUpgradeRates odds =
      GetHyperUpgradeRates(equip, target.equip_item, 0);
  const int32_t rate =
      scroll.info_ints().Has(wz::ItemInfoInt::kSuccess)
          ? scroll.success()
          : odds.success * constants::kMaxSuccessPercent / constants::kPermille;
  UpgradeOutcome out{.result = ItemUpgradeResult::kSuccess,
                     .consume_scroll = true,
                     .equip = equip};
  if (rng.RollIfUncertain(rate, constants::kMaxSuccessPercent)) {
    const int32_t force = scroll.force_upgrade();
    out.equip.option.chuc =
        static_cast<uint8_t>(force != 0 ? force : out.equip.option.chuc + 1);
    return out;
  }
  out.result = !target.indestructible && scroll.cursed() > 0 &&
                       rng.RollIfUncertain(scroll.cursed(),
                                           constants::kMaxSuccessPercent)
                   ? ItemUpgradeResult::kDestroyed
                   : ItemUpgradeResult::kFail;
  return out;
}

bool UseHammer(const wz::ItemTemplate* hammer, ItemSlotEquip& equip,
               util::Rng& rng) {
  const int32_t rate =
      hammer != nullptr && hammer->info_ints().Has(wz::ItemInfoInt::kSuccess)
          ? hammer->success()
          : constants::kMaxSuccessPercent;
  if (!rng.RollIfUncertain(rate, constants::kMaxSuccessPercent)) {
    return false;
  }
  equip.item.ruc = static_cast<uint8_t>(std::min<int32_t>(
      equip.item.ruc + 1, std::numeric_limits<uint8_t>::max()));
  equip.item.iuc = (equip.item.iuc & ~kIucUsedMask) |
                   std::min(equip.GetIucUsed() + 1, kIucUsedMask);
  return true;
}

}  // namespace lonems::game::item

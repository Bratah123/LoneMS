#include "game/item/equipment_enchant.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/new_character.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/constants/item/enchant_constants.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "net/packet.h"
#include "util/numeric.h"
#include "wz/item_info.h"

namespace lonems::game::item {

namespace {

namespace ec = constants;

// CItemInfo::GetHyperUpgradeCapacity 0x98D0B0 level steps and capacities
constexpr std::array<int32_t, 5> kCapacityLevels = {95, 108, 118, 128, 138};
constexpr std::array<uint8_t, 6> kSuperiorArmorCapacity = {3, 5, 8, 10, 12, 15};
constexpr std::array<uint8_t, 6> kCapacity = {5, 8, 10, 12, 13, 15};
// CheckHyperUpgradeByID 0x98A0E0 refuses these rings
constexpr int32_t kHyperBlockedRingFirst = 1114200;
constexpr int32_t kHyperBlockedRingLast = 1114212;
// GetHyperUpgradeType 0x95C860 results
constexpr int32_t kHyperTypeAmazing = 2;
constexpr int32_t kHyperTypeWindow = 3;
constexpr int32_t kHyperTypeMax = 4;

// Weapon ids that take the weapon's 2% Star Force attack
constexpr int32_t kWeaponIdFirst = 1'210'000;
constexpr int32_t kWeaponIdEnd = 1'600'000;
constexpr int32_t kCashWeaponCategory = 170;
constexpr int32_t kWeaponStarPercent = 2;
constexpr int32_t kDefenseStarPercent = 5;
constexpr int32_t kOverallDefenseStarPercent = 10;

// Star Force flat gains per step on a normal item
constexpr std::array<int32_t, 15> kStarHpMp = {5,  5,  5,  10, 10, 15, 15, 20,
                                               20, 25, 25, 25, 25, 25, 25};
constexpr int32_t kStarMainStatLow = 2;
constexpr int32_t kStarMainStatHigh = 3;
constexpr int32_t kStarMainStatLowLastStep = 4;
constexpr int32_t kStarGloveLastEvenStep = 10;
constexpr int32_t kStarGloveHighFirstStep = 12;
constexpr int32_t kStarShoeLastStep = 4;
// Superior items: main stat by step 0 to 4, attack from step 5
constexpr std::array<int32_t, 5> kSuperiorStatLow = {2, 3, 5, 15, 19};
constexpr std::array<int32_t, 5> kSuperiorStatMid = {9, 10, 12, 15, 19};
constexpr std::array<int32_t, 5> kSuperiorStatHigh = {19, 20, 22, 25, 29};
constexpr int32_t kSuperiorStatLowLevel = 110;
constexpr int32_t kSuperiorStatMidLevel = 149;
constexpr std::array<int32_t, 3> kSuperiorAttackLow = {5, 6, 7};
constexpr std::array<int32_t, 3> kSuperiorAttackHigh = {9, 10, 11};
constexpr std::array<int32_t, 7> kSuperiorAttackLate = {12, 13, 15, 17,
                                                        19, 21, 23};
constexpr int32_t kSuperiorAttackFirstStep = 5;
constexpr int32_t kSuperiorAttackLateStep = 8;
constexpr int32_t kSuperiorAttackHighLevel = 150;

template <size_t N>
consteval std::array<int32_t, N + 1> MakeStarPrefixSums(
    const std::array<int32_t, N>& values) {
  std::array<int32_t, N + 1> sums{};
  for (size_t i = 0; i < N; ++i) {
    sums[i + 1] = sums[i] + values[i];
  }
  return sums;
}

constexpr auto kStarHpMpPrefix = MakeStarPrefixSums(kStarHpMp);
constexpr auto kSuperiorStatLowPrefix = MakeStarPrefixSums(kSuperiorStatLow);
constexpr auto kSuperiorStatMidPrefix = MakeStarPrefixSums(kSuperiorStatMid);
constexpr auto kSuperiorStatHighPrefix = MakeStarPrefixSums(kSuperiorStatHigh);
constexpr auto kSuperiorAttackLowPrefix =
    MakeStarPrefixSums(kSuperiorAttackLow);
constexpr auto kSuperiorAttackHighPrefix =
    MakeStarPrefixSums(kSuperiorAttackHigh);
constexpr auto kSuperiorAttackLatePrefix =
    MakeStarPrefixSums(kSuperiorAttackLate);

// GW_ItemSlotBase::GetRequiredJob bits of EQUIPITEM reqJob
constexpr int32_t kReqJobWarrior = 1;
constexpr int32_t kReqJobMagician = 2;
constexpr int32_t kReqJobBowman = 4;
constexpr int32_t kReqJobThief = 8;
constexpr int32_t kReqJobPirate = 16;

// _GenSecretCode 0x71A240 LCG and the CRand32 seed bits
constexpr uint32_t kProofMultiplier = 214013;
constexpr uint32_t kProofIncrement = 2531011;
constexpr uint32_t kProofSeed1Bits = 0x100000;
constexpr uint32_t kProofSeed2Bits = 0x1000;
constexpr uint32_t kProofSeed3Bits = 0x10;

constexpr std::array<std::string_view, 4> kWeaponTierNames = {
    "100% Attack", "70% Attack", "30% Attack", "15% Attack"};
constexpr std::array<std::string_view, 3> kArmorTierNames = {
    "100% Stat", "70% Stat", "30% Stat"};
constexpr std::string_view kInnocenceTierName = "Innocence Scroll 30%";
constexpr std::string_view kCleanSlateTierName = "Clean Slate Scroll 5%";

enum class EnchantPart : uint8_t { kWeapon, kGlove, kAccessory, kArmor };

[[nodiscard]] EquipCategory Category(const int32_t item_id) {
  return static_cast<EquipCategory>(ItemSubType(item_id));
}

[[nodiscard]] bool IsStarWeapon(const int32_t item_id) {
  return ((item_id >= kWeaponIdFirst && item_id < kWeaponIdEnd) ||
          ItemSubType(item_id) == kCashWeaponCategory) &&
         Category(item_id) != EquipCategory::kSecondary;
}

[[nodiscard]] bool IsAccessory(const EquipCategory category) {
  switch (category) {
    case EquipCategory::kFaceAccessory:
    case EquipCategory::kEyeAccessory:
    case EquipCategory::kEarrings:
    case EquipCategory::kRing:
    case EquipCategory::kPendant:
    case EquipCategory::kBelt:
    case EquipCategory::kMedal:
    case EquipCategory::kShoulder:
    case EquipCategory::kPocket:
    case EquipCategory::kBadge:
    case EquipCategory::kEmblem:
      return true;
    default:
      return false;
  }
}

[[nodiscard]] EnchantPart GetEnchantPart(const int32_t item_id) {
  if (IsStarWeapon(item_id)) {
    return EnchantPart::kWeapon;
  }
  const EquipCategory category = Category(item_id);
  if (category == EquipCategory::kGlove) {
    return EnchantPart::kGlove;
  }
  return IsAccessory(category) ? EnchantPart::kAccessory : EnchantPart::kArmor;
}

[[nodiscard]] size_t LevelIndex(const int32_t req_level) {
  return static_cast<size_t>(std::ranges::count_if(
      kCapacityLevels,
      [&](const int32_t level) { return req_level >= level; }));
}

[[nodiscard]] bool IsHyperUpgradeById(const ItemSlotEquip& equip,
                                      const wz::ItemTemplate& equip_item) {
  const int32_t id = equip.base.item_id;
  return (id < kHyperBlockedRingFirst || id > kHyperBlockedRingLast) &&
         !equip.base.IsCashItem() && equip_item.cash() == 0 &&
         equip_item.tuc() > 0;
}

[[nodiscard]] int32_t GetSuperiorStepStat(const int32_t req_level,
                                          const int32_t step) {
  if (step < 0 || std::cmp_greater_equal(step, kSuperiorStatLow.size())) {
    return 0;
  }
  const auto index = static_cast<size_t>(step);
  if (req_level < kSuperiorStatLowLevel) {
    return kSuperiorStatLow.at(index);
  }
  return req_level < kSuperiorStatMidLevel ? kSuperiorStatMid.at(index)
                                           : kSuperiorStatHigh.at(index);
}

[[nodiscard]] int32_t GetSuperiorStepAttack(const int32_t req_level,
                                            const int32_t step) {
  if (step >= kSuperiorAttackFirstStep && step < kSuperiorAttackLateStep) {
    const auto index = static_cast<size_t>(step - kSuperiorAttackFirstStep);
    return req_level < kSuperiorAttackHighLevel ? kSuperiorAttackLow.at(index)
                                                : kSuperiorAttackHigh.at(index);
  }
  const int32_t late = step - kSuperiorAttackLateStep;
  return late >= 0 && std::cmp_less(late, kSuperiorAttackLate.size())
             ? kSuperiorAttackLate.at(static_cast<size_t>(late))
             : 0;
}

void AddStatInPlace(int16_t& stat, const int32_t amount) {
  stat = static_cast<int16_t>(
      std::clamp<int32_t>(stat + amount, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
}

// The stats a job's Spell Trace tiers raise, by reqJob
struct TierStats {
  bool pad = false;
  bool mad = false;
  bool str = false;
  bool dex = false;
  bool int_ = false;
  bool luk = false;
  bool mhp = false;
};

[[nodiscard]] TierStats GetTierStats(const int32_t req_job, const bool weapon) {
  if ((req_job & kReqJobWarrior) != 0) {
    return {.pad = weapon, .str = true, .mhp = true};
  }
  if ((req_job & kReqJobMagician) != 0) {
    return {.mad = weapon, .int_ = true};
  }
  if ((req_job & kReqJobBowman) != 0) {
    return {.pad = weapon, .dex = true};
  }
  if ((req_job & (kReqJobThief | kReqJobPirate)) != 0) {
    return {.pad = weapon, .str = true, .dex = true, .luk = true};
  }
  return {.pad = weapon,
          .mad = weapon,
          .str = true,
          .dex = true,
          .int_ = true,
          .luk = true,
          .mhp = true};
}

[[nodiscard]] UpgradeOption MakeTierOption(const EnchantPart part,
                                           const TierStats& stats,
                                           const size_t tier) {
  UpgradeOption option;
  const auto add_stats = [&](const int32_t value) {
    if (stats.str) {
      option.Add(EnchantStat::kStr, value);
    }
    if (stats.dex) {
      option.Add(EnchantStat::kDex, value);
    }
    if (stats.int_) {
      option.Add(EnchantStat::kInt, value);
    }
    if (stats.luk) {
      option.Add(EnchantStat::kLuk, value);
    }
    if (stats.mhp) {
      option.Add(EnchantStat::kMhp, value * ec::kSpellTraceHpPerStat);
    }
  };
  switch (part) {
    case EnchantPart::kWeapon: {
      const int32_t attack = ec::kSpellTraceWeaponAttack.at(tier);
      if (stats.pad) {
        option.Add(EnchantStat::kPad, attack);
      }
      if (stats.mad) {
        option.Add(EnchantStat::kMad, attack);
      }
      add_stats(ec::kSpellTraceWeaponStat.at(tier));
      break;
    }
    case EnchantPart::kGlove: {
      const int32_t attack = ec::kSpellTraceGloveAttack.at(tier);
      option.Add(stats.mad ? EnchantStat::kMad : EnchantStat::kPad, attack);
      option.Add(EnchantStat::kPdd, ec::kSpellTraceGloveDefense.at(tier));
      option.Add(EnchantStat::kMdd, ec::kSpellTraceGloveDefense.at(tier));
      break;
    }
    case EnchantPart::kAccessory:
      add_stats(ec::kSpellTraceAccessoryStat.at(tier));
      break;
    case EnchantPart::kArmor:
      add_stats(ec::kSpellTraceArmorStat.at(tier));
      option.Add(EnchantStat::kPdd, ec::kSpellTraceArmorDefense.at(tier));
      option.Add(EnchantStat::kMdd, ec::kSpellTraceArmorDefense.at(tier));
      option.Add(EnchantStat::kMhp, ec::kSpellTraceArmorHp.at(tier));
      break;
  }
  return option;
}

}  // namespace

int32_t GetUpgradeReqLevel(const ItemSlotEquip& equip,
                           const wz::ItemTemplate& equip_item) {
  return equip_item.req_level() + equip.item.inc_req;
}

bool IsSuperiorArmor(const wz::ItemTemplate& equip_item) {
  return equip_item.superior_eqp() != 0 &&
         character::GetWeaponType(equip_item.item_id()) == WeaponType::kNone;
}

uint8_t GetHyperUpgradeCapacity(const ItemSlotEquip& equip,
                                const wz::ItemTemplate& equip_item) {
  if (equip.IsVestige()) {
    return 0;
  }
  const size_t index = LevelIndex(GetUpgradeReqLevel(equip, equip_item));
  return IsSuperiorArmor(equip_item) ? kSuperiorArmorCapacity.at(index)
                                     : kCapacity.at(index);
}

int32_t GetHyperUpgradeType(const int32_t scroll_id,
                            const wz::ItemTemplate& equip_item) {
  const bool superior = IsSuperiorArmor(equip_item);
  if (scroll_id == 0) {
    return kHyperTypeWindow + (superior ? 1 : 0);
  }
  const bool amazing = IsAmazingHyperUpgradeItem(scroll_id);
  if (superior) {
    return amazing ? -1 : 1;
  }
  return amazing ? kHyperTypeAmazing : 0;
}

bool IsAmazingHyperUpgradeUsed(const ItemSlotEquip& equip,
                               const wz::ItemTemplate& equip_item) {
  const bool possible = equip.option.chuc > 0 &&
                        !IsZeroWeaponItem(equip.base.item_id) &&
                        IsHyperUpgradeById(equip, equip_item) &&
                        equip_item.superior_eqp() == 0 && !equip.IsVestige();
  const int32_t state = equip.item.item_state;
  return possible && ((state & kHyperUpgradeItemState) == 0 ||
                      (state & kAmazingHyperUpgradeItemStates) != 0);
}

UpgradeRefusal CheckHyperUpgrade(const int32_t type,
                                 const UpgradeTarget& target,
                                 const std::optional<uint8_t> capacity) {
  const ItemSlotEquip& equip = target.equip;
  if (type < 0 || type > kHyperTypeMax) {
    return "no star force for this item";
  }
  if (equip.IsProtectedItem()) {
    return "equip sealed";
  }
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  if (!IsHyperUpgradeById(equip, target.equip_item)) {
    return "no star force for this item";
  }
  if (type == kHyperTypeAmazing) {
    if (target.equip_item.superior_eqp() != 0) {
      return "superior item";
    }
  } else if (equip.item.ruc > 0) {
    return "upgrades still left";
  }
  if (type >= kHyperTypeWindow &&
      IsAmazingHyperUpgradeUsed(equip, target.equip_item)) {
    return "amazing stars used";
  }
  const uint8_t limit =
      capacity.value_or(GetHyperUpgradeCapacity(equip, target.equip_item));
  return equip.option.chuc >= limit ? UpgradeRefusal{"star cap reached"}
                                    : UpgradeRefusal{};
}

void UpgradeOption::Add(const EnchantStat stat, const int32_t value) {
  values.at(std::to_underlying(stat)) += value;
}

void UpgradeOption::Encode(net::OutPacket& packet) const {
  uint32_t mask = 0;
  for (size_t bit = 0; bit < values.size(); ++bit) {
    if (values.at(bit) != 0) {
      mask |= 1U << bit;
    }
  }
  packet.Encode4(mask);
  for (const int32_t value : values) {
    if (value != 0) {
      packet.Encode4(static_cast<uint32_t>(value));
    }
  }
}

UpgradeOption GetHyperUpgradeStepStats(const ItemSlotEquip& equip,
                                       const wz::ItemTemplate& equip_item,
                                       const int32_t step) {
  UpgradeOption option;
  const int32_t id = equip.base.item_id;
  if (equip.base.IsCashItem() || equip_item.cash() != 0 ||
      (equip_item.tuc() <= 0 && !IsTucIgnoreItem(id)) || step < 0 ||
      step >= 25) {
    return option;
  }
  const ItemSlotEquipBase& base = equip.item;
  const int32_t defense_percent = Category(id) == EquipCategory::kLongcoat
                                      ? kOverallDefenseStarPercent
                                      : kDefenseStarPercent;
  option.Add(EnchantStat::kPdd, base.pdd * defense_percent / util::kPercent32);
  option.Add(EnchantStat::kMdd, base.mdd * defense_percent / util::kPercent32);
  const int32_t req_level = GetUpgradeReqLevel(equip, equip_item);
  const std::array<std::pair<EnchantStat, int16_t>, 4> main_stats = {
      {{EnchantStat::kStr, base.str},
       {EnchantStat::kDex, base.dex},
       {EnchantStat::kInt, base.int_},
       {EnchantStat::kLuk, base.luk}}};
  if (std::cmp_greater_equal(step, ec::kMaxHyperUpgrade)) {
    for (const auto& [stat, value] : main_stats) {
      if (value > 0) {
        option.Add(stat, 11);
      }
    }
    if (std::cmp_greater(step, ec::kMaxHyperUpgrade)) {
      const int32_t attack = step - 7;
      option.Add(EnchantStat::kPad, attack + base.pad / 50);
      option.Add(EnchantStat::kMad, attack + base.mad / 50);
    }
    return option;
  }
  if (equip_item.superior_eqp() != 0) {
    for (const auto& [stat, value] : main_stats) {
      if (value > 0) {
        option.Add(stat, GetSuperiorStepStat(req_level, step));
      }
    }
    option.Add(EnchantStat::kPad, GetSuperiorStepAttack(req_level, step));
    option.Add(EnchantStat::kMad, GetSuperiorStepAttack(req_level, step));
    return option;
  }
  const int32_t hp_mp = kStarHpMp.at(static_cast<size_t>(step));
  if (base.max_hp > 0) {
    option.Add(EnchantStat::kMhp, hp_mp);
  }
  if (base.max_mp > 0) {
    option.Add(EnchantStat::kMmp, hp_mp);
  }
  const int32_t main =
      step <= kStarMainStatLowLastStep ? kStarMainStatLow : kStarMainStatHigh;
  for (const auto& [stat, value] : main_stats) {
    if (value > 0) {
      option.Add(stat, main);
    }
  }
  if (IsStarWeapon(id)) {
    option.Add(EnchantStat::kPad,
               base.pad * kWeaponStarPercent / util::kPercent32);
    option.Add(EnchantStat::kMad,
               base.mad * kWeaponStarPercent / util::kPercent32);
  }
  if (Category(id) == EquipCategory::kGlove &&
      ((step <= kStarGloveLastEvenStep && step % 2 == 0) ||
       step >= kStarGloveHighFirstStep)) {
    option.Add(EnchantStat::kPad, 1);
    option.Add(EnchantStat::kMad, 1);
  }
  if (Category(id) == EquipCategory::kShoes && step <= kStarShoeLastStep) {
    if (base.speed > 0) {
      option.Add(EnchantStat::kSpeed, 1);
    }
    if (base.jump > 0) {
      option.Add(EnchantStat::kJump, 1);
    }
  }
  return option;
}

UpgradeStats GetUpgradeStats(const UpgradeOption& option) {
  return {.str = option.Get(EnchantStat::kStr),
          .dex = option.Get(EnchantStat::kDex),
          .int_ = option.Get(EnchantStat::kInt),
          .luk = option.Get(EnchantStat::kLuk),
          .max_hp = option.Get(EnchantStat::kMhp),
          .max_mp = option.Get(EnchantStat::kMmp),
          .pad = option.Get(EnchantStat::kPad),
          .mad = option.Get(EnchantStat::kMad),
          .pdd = option.Get(EnchantStat::kPdd),
          .mdd = option.Get(EnchantStat::kMdd),
          .acc = option.Get(EnchantStat::kAcc),
          .eva = option.Get(EnchantStat::kEva),
          .speed = option.Get(EnchantStat::kSpeed),
          .jump = option.Get(EnchantStat::kJump)};
}

ItemSlotEquipBase GetEquipStats(const ItemSlotEquip& equip,
                                const wz::ItemTemplate* const equip_item) {
  ItemSlotEquipBase stats = equip.item;
  if (equip.option.chuc == 0 || equip_item == nullptr) {
    return stats;
  }
  const int32_t id = equip.base.item_id;
  const wz::EquipItem* flat = wz::ItemInfo::Get().GetEquipItem(*equip_item);
  const bool cash = flat != nullptr ? flat->cash : equip_item->cash() != 0;
  const int32_t tuc = flat != nullptr ? flat->tuc : equip_item->tuc();
  if (equip.base.IsCashItem() || cash || (tuc <= 0 && !IsTucIgnoreItem(id))) {
    return stats;
  }
  const ItemSlotEquipBase& base = equip.item;
  const int32_t steps = std::min<int32_t>(equip.option.chuc, 25);
  const int32_t low_steps = std::min<int32_t>(steps, ec::kMaxHyperUpgrade);
  const int32_t high_steps = steps - low_steps;
  const EquipCategory category = Category(id);
  const int32_t defense_percent = category == EquipCategory::kLongcoat
                                      ? kOverallDefenseStarPercent
                                      : kDefenseStarPercent;
  const int32_t pdd_gain =
      (base.pdd * defense_percent / util::kPercent32) * steps;
  const int32_t mdd_gain =
      (base.mdd * defense_percent / util::kPercent32) * steps;

  int32_t main_gain = high_steps * 11;
  int32_t pad_gain = 0;
  int32_t mad_gain = 0;
  int32_t mhp_gain = 0;
  int32_t mmp_gain = 0;
  int32_t speed_gain = 0;
  int32_t jump_gain = 0;
  if (high_steps > 1) {
    const int32_t attack_steps = high_steps - 1;
    const int32_t flat_attack = attack_steps * (17 + attack_steps) / 2;
    pad_gain += flat_attack + attack_steps * (base.pad / 50);
    mad_gain += flat_attack + attack_steps * (base.mad / 50);
  }

  const bool superior =
      flat != nullptr ? flat->superior_eqp : equip_item->superior_eqp() != 0;
  if (superior) {
    const int32_t req_level =
        (flat != nullptr ? flat->req_level : equip_item->req_level()) +
        base.inc_req;
    const auto stat_steps = static_cast<size_t>(std::min<int32_t>(
        low_steps, static_cast<int32_t>(kSuperiorStatLow.size())));
    if (req_level < kSuperiorStatLowLevel) {
      main_gain += kSuperiorStatLowPrefix[stat_steps];
    } else if (req_level < kSuperiorStatMidLevel) {
      main_gain += kSuperiorStatMidPrefix[stat_steps];
    } else {
      main_gain += kSuperiorStatHighPrefix[stat_steps];
    }
    int32_t superior_attack = 0;
    if (low_steps > kSuperiorAttackFirstStep) {
      const auto early =
          static_cast<size_t>(std::min(low_steps, kSuperiorAttackLateStep) -
                              kSuperiorAttackFirstStep);
      superior_attack += req_level < kSuperiorAttackHighLevel
                             ? kSuperiorAttackLowPrefix[early]
                             : kSuperiorAttackHighPrefix[early];
    }
    if (low_steps > kSuperiorAttackLateStep) {
      const auto late =
          static_cast<size_t>(low_steps - kSuperiorAttackLateStep);
      superior_attack += kSuperiorAttackLatePrefix[late];
    }
    pad_gain += superior_attack;
    mad_gain += superior_attack;
  } else {
    const int32_t hp_mp = kStarHpMpPrefix[static_cast<size_t>(low_steps)];
    if (base.max_hp > 0) {
      mhp_gain += hp_mp;
    }
    if (base.max_mp > 0) {
      mmp_gain += hp_mp;
    }
    const int32_t low_main_steps =
        std::min(low_steps, kStarMainStatLowLastStep + 1);
    const int32_t high_main_steps = low_steps - low_main_steps;
    main_gain +=
        low_main_steps * kStarMainStatLow + high_main_steps * kStarMainStatHigh;
    if (IsStarWeapon(id)) {
      pad_gain +=
          (base.pad * kWeaponStarPercent / util::kPercent32) * low_steps;
      mad_gain +=
          (base.mad * kWeaponStarPercent / util::kPercent32) * low_steps;
    }
    if (category == EquipCategory::kGlove) {
      const int32_t even_steps =
          (std::min(low_steps, kStarGloveLastEvenStep + 1) + 1) / 2;
      const int32_t high_glove_steps =
          std::max(0, low_steps - kStarGloveHighFirstStep);
      const int32_t glove_bonus = even_steps + high_glove_steps;
      pad_gain += glove_bonus;
      mad_gain += glove_bonus;
    }
    if (category == EquipCategory::kShoes) {
      const int32_t shoe_bonus = std::min(low_steps, kStarShoeLastStep + 1);
      if (base.speed > 0) {
        speed_gain += shoe_bonus;
      }
      if (base.jump > 0) {
        jump_gain += shoe_bonus;
      }
    }
  }

  AddStatInPlace(stats.pad, pad_gain);
  AddStatInPlace(stats.mad, mad_gain);
  if (base.str > 0) {
    AddStatInPlace(stats.str, main_gain);
  }
  if (base.dex > 0) {
    AddStatInPlace(stats.dex, main_gain);
  }
  if (base.int_ > 0) {
    AddStatInPlace(stats.int_, main_gain);
  }
  if (base.luk > 0) {
    AddStatInPlace(stats.luk, main_gain);
  }
  AddStatInPlace(stats.pdd, pdd_gain);
  AddStatInPlace(stats.mdd, mdd_gain);
  AddStatInPlace(stats.max_hp, mhp_gain);
  AddStatInPlace(stats.max_mp, mmp_gain);
  AddStatInPlace(stats.jump, jump_gain);
  AddStatInPlace(stats.speed, speed_gain);
  return stats;
}

ItemSlotEquipBase GetEquipStats(const ItemSlotEquip& equip) {
  if (equip.option.chuc == 0) {
    return equip.item;
  }
  return GetEquipStats(equip, wz::ItemInfo::Get().GetItem(equip.base.item_id));
}

HyperUpgradeRates GetHyperUpgradeRates(const ItemSlotEquip& equip,
                                       const wz::ItemTemplate& equip_item,
                                       const int32_t fail_streak) {
  const uint8_t chuc = equip.option.chuc;
  const auto index =
      static_cast<size_t>(std::min<int32_t>(chuc, ec::kMaxHyperUpgrade - 1));
  const bool superior = equip_item.superior_eqp() != 0;
  HyperUpgradeRates rates{
      .success = superior ? ec::kSuperiorHyperUpgradeSuccess.at(index)
                          : ec::kHyperUpgradeSuccess.at(index),
      .destroy = superior ? ec::kSuperiorHyperUpgradeDestroy.at(index)
                          : ec::kHyperUpgradeDestroy.at(index),
      .downgrade = chuc > ec::kHyperUpgradeDropFloor &&
                   chuc != ec::kHyperUpgradeSafeStep};
  if (fail_streak >= ec::kHyperUpgradeChanceTimeFails) {
    rates.success = ec::kPermille;
    rates.destroy = 0;
  }
  return rates;
}

int32_t GetDestroyPermilleOfFailures(const HyperUpgradeRates& rates) {
  const int32_t failures = ec::kPermille - rates.success;
  if (failures <= 0 || rates.destroy <= 0) {
    return 0;
  }
  return (rates.destroy * ec::kPermille + failures / 2) / failures;
}

int64_t GetHyperUpgradeCost(const ItemSlotEquip& equip,
                            const wz::ItemTemplate& equip_item) {
  const auto level = static_cast<double>(GetUpgradeReqLevel(equip, equip_item));
  const double step = equip.option.chuc + 1.0;
  if (equip_item.superior_eqp() != 0) {
    return static_cast<int64_t>(
        std::pow(level, ec::kSuperiorHyperUpgradeCostPower));
  }
  const double cubed = level * level * level;
  if (equip.option.chuc < ec::kHyperUpgradeCostHighStep) {
    return static_cast<int64_t>(ec::kHyperUpgradeCostBase +
                                cubed * step / ec::kHyperUpgradeCostDivisor);
  }
  return static_cast<int64_t>(
      ec::kHyperUpgradeCostBase +
      cubed * std::pow(step, ec::kHyperUpgradeCostHighPower) /
          ec::kHyperUpgradeCostHighDivisor);
}

uint32_t GetMiniGameProof(const uint32_t seed) {
  uint32_t value = seed;
  for (int round = 0; round < 3; ++round) {
    value = kProofMultiplier * value + kProofIncrement;
  }
  combat::Rand32 random;
  random.SetSeed(value | kProofSeed1Bits, value | kProofSeed2Bits,
                 value | kProofSeed3Bits);
  return random.Random();
}

size_t GetScrollUpgradeInfos(const ItemSlotEquip& equip,
                             const wz::ItemTemplate& equip_item,
                             const std::span<ScrollUnit> out) {
  const int32_t req_level = GetUpgradeReqLevel(equip, equip_item);
  const EnchantPart part = GetEnchantPart(equip.base.item_id);
  const bool weapon = part == EnchantPart::kWeapon;
  TierStats stats = GetTierStats(equip_item.req_job(), weapon);
  if (part == EnchantPart::kGlove) {
    stats = {.pad = (equip_item.req_job() & kReqJobMagician) == 0,
             .mad = (equip_item.req_job() & kReqJobMagician) != 0};
  }
  size_t level_step = 0;
  if (part == EnchantPart::kGlove) {
    level_step = req_level > ec::kSpellTraceGloveLevelStep ? 1 : 0;
  } else if (req_level >= ec::kSpellTraceLevelStep2) {
    level_step = 2;
  } else if (req_level >= ec::kSpellTraceLevelStep1) {
    level_step = 1;
  }
  const std::span<const int32_t> chances =
      weapon ? std::span<const int32_t>(ec::kSpellTraceWeaponChances)
             : std::span<const int32_t>(ec::kSpellTraceArmorChances);
  size_t count = 0;
  for (size_t index = 0; index < chances.size() && count < out.size();
       ++index) {
    const size_t tier = index + level_step;
    out[count++] = {
        .kind = SpellTraceKind::kNormal,
        .icon = ec::kSpellTraceNormalIcon,
        .name = weapon ? kWeaponTierNames.at(index) : kArmorTierNames.at(index),
        .option = MakeTierOption(part, stats, tier),
        .cost = ec::kSpellTraceBaseCost +
                req_level * static_cast<int32_t>(tier + 1),
        .chance = chances[index]};
  }
  const UpgradeTarget target{.equip = equip, .equip_item = equip_item};
  if (HasUsedUpgradeSlots(equip, equip_item) &&
      !CheckAvailableInnocentItem(target) && count < out.size()) {
    out[count++] = {.kind = SpellTraceKind::kInnocence,
                    .icon = ec::kSpellTraceInnocenceIcon,
                    .name = kInnocenceTierName,
                    .option = {},
                    .cost = ec::kSpellTraceInnocenceCost,
                    .chance = ec::kSpellTraceInnocenceChance};
  }
  if (FailedUpgradeSlots(equip, equip_item) > 0 && count < out.size()) {
    out[count++] = {.kind = SpellTraceKind::kCleanSlate,
                    .icon = ec::kSpellTraceCleanSlateIcon,
                    .name = kCleanSlateTierName,
                    .option = {},
                    .cost = ec::kSpellTraceCleanSlateCost,
                    .chance = ec::kSpellTraceCleanSlateChance};
  }
  return count;
}

UpgradeRefusal CheckScrollUpgradeEquip(const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  if (equip.IsProtectedItem()) {
    return "equip sealed";
  }
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  if (equip.base.IsCashItem() || target.equip_item.cash() != 0) {
    return "cash item";
  }
  return target.equip_item.tuc() <= 0 ? UpgradeRefusal{"takes no scrolls"}
                                      : UpgradeRefusal{};
}

UpgradeRefusal CheckTransmissionEquip(const UpgradeTarget& target) {
  if (target.equip.IsProtectedItem()) {
    return "equip sealed";
  }
  if (target.equip.base.IsCashItem() || target.equip_item.cash() != 0) {
    return "cash item";
  }
  return target.equip_item.tuc() <= 0 ? UpgradeRefusal{"takes no scrolls"}
                                      : UpgradeRefusal{};
}

UpgradeRefusal CheckEnchantablePair(const UpgradeTarget& item,
                                    const UpgradeTarget& trace) {
  if (UpgradeRefusal refused = CheckTransmissionEquip(item)) {
    return refused;
  }
  if (UpgradeRefusal refused = CheckTransmissionEquip(trace)) {
    return refused;
  }
  if (item.equip.IsVestige()) {
    return "the item is a trace";
  }
  if (!trace.equip.IsVestige()) {
    return "the second item is not a trace";
  }
  if (item.equip_item.islot() != trace.equip_item.islot() ||
      Category(item.equip.base.item_id) != Category(trace.equip.base.item_id)) {
    return "the items are not the same kind";
  }
  return std::nullopt;
}

}  // namespace lonems::game::item

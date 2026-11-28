#include "game/item/potential.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/new_character.h"
#include "game/constants/item/cube_constants.h"
#include "game/constants/item/enchant_constants.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "util/rng.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"

namespace lonems::game::item {

namespace {

using constants::CubeTierUpRates;
using constants::ItemUpgradeResult;
using constants::kPotentialChanceScale;

// GetItemReleaseCost 0x100F8F0 bands: 0 to 30, to 70, to 120, above
constexpr int32_t kReleaseCostFreeLevel = 30;
constexpr int32_t kReleaseCostLowLevel = 70;
constexpr int32_t kReleaseCostMidLevel = 120;
// Its doubles 0.5 (0x1AC7890), 2.5 (0x1BB0A80) and 20.0 (0x1AC81E0), in halves
constexpr int64_t kReleaseCostLowHalves = 1;
constexpr int64_t kReleaseCostMidHalves = 5;
constexpr int64_t kReleaseCostHighHalves = 40;
constexpr int64_t kReleaseCostHalfDivisor = 2;

// The basic, average and advanced glasses, each free up to a level
constexpr int32_t kBasicMagnifyingGlass = 2460000;
constexpr int32_t kAverageMagnifyingGlass = 2460001;
constexpr int32_t kAdvancedMagnifyingGlass = 2460002;

// GetMagnifyingGlassesIDFromInsight 0x100F6B0 Insight bands
constexpr int32_t kInsightBasicGlass = 30;
constexpr int32_t kInsightAverageGlass = 60;
constexpr int32_t kInsightAdvancedGlass = 90;
constexpr int32_t kInsightMax = 100;

// UnReleaseEquipItem 0x716E30: these Occult Cubes stop at Epic (9262)
constexpr std::array<int32_t, 2> kEpicCappedOccultCubes = {2711000, 2711001};
// The same check reads the cube's req list for this Use cube too (12689)
constexpr int32_t kMapleSaintWeaponCube = 2711007;
// The cube's own node, beside info, read by RegisterMiracleCubeExItem
constexpr std::string_view kMiracleCubeExReqKey = "req";

constexpr std::array kMeisterCubes = {2710003, 2710004, 2711004, 2711006};
constexpr std::array kCraftsmanCubes = {2710002, 2710007, 2711003, 2711005};
constexpr int32_t kRedCube = 5062009;
constexpr int32_t kBlackCube = 5062010;
constexpr int32_t kEnlighteningMiracleCube = 5062005;
constexpr int32_t kPlatinumMiracleCube = 5062006;

// CheckItemOptionModifyEquipItem 0x70C5F0: scrolls tied to one equip range
constexpr int32_t kOrbPotentialScroll = 2049414;
constexpr int32_t kOrbPotentialScrollEquip = 1352602;
constexpr int32_t kOrbPotentialScroll2 = 2049415;
constexpr int32_t kOrbPotentialScroll2Equip = 1352603;
constexpr int32_t kFaceAccessoryPotentialScroll = 2049424;
constexpr int32_t kFaceAccessoryPotentialScrollFirst = 1012440;
constexpr int32_t kFaceAccessoryPotentialScrollSpan = 9;
constexpr int32_t kPendantPotentialScroll = 2049421;
constexpr int32_t kPendantPotentialScrollFirst = 1122224;
constexpr int32_t kPendantPotentialScrollSpan = 0x15;
// CheckAdditionalOptModifyEquipItem 0x70C9F0: the bonus scroll of that range
constexpr int32_t kPendantAdditionalOptScroll = 2048313;
// CheckCanUnRelease 0x716810, is_core_fragment_sub_weapon: these hold none
constexpr int32_t kNoPotentialSubWeaponFirst = 1352300;
constexpr int32_t kNoPotentialSubWeaponEnd = 1352400;

enum class PrimeMode : uint8_t {
  kNormal,
  kBoosted,
  kAll,
};

struct CubeInfo {
  CubeTierUpRates tier_up = constants::kDefaultCubeTierUp;
  PotentialGrade max_grade = PotentialGrade::kUnique;
  PrimeMode prime = PrimeMode::kNormal;
  bool reroll_count = false;
  bool additional = false;
};

[[nodiscard]] int32_t SuccessPercent(const wz::ItemTemplate& item) {
  return item.info_ints().Has(wz::ItemInfoInt::kSuccess)
             ? item.success()
             : constants::kMaxSuccessPercent;
}

[[nodiscard]] CubeInfo GetCubeInfo(const int32_t cube_id) {
  CubeInfo info;
  const CubeCashSlotItemType type = GetCubeCashSlotItemType(cube_id);
  info.additional = type == CubeCashSlotItemType::kAdditionalUnrelease;
  info.reroll_count = type == CubeCashSlotItemType::kLineCountMiracleCube;
  if (info.additional) {
    info.tier_up = constants::kBonusCubeTierUp;
  } else if (cube_id == kRedCube) {
    info.tier_up = constants::kRedCubeTierUp;
  } else if (cube_id == kBlackCube) {
    info.tier_up = constants::kBlackCubeTierUp;
  } else if (std::ranges::contains(kMeisterCubes, cube_id)) {
    info.tier_up = constants::kMeisterCubeTierUp;
  } else if (std::ranges::contains(kCraftsmanCubes, cube_id)) {
    info.tier_up = constants::kCraftsmanCubeTierUp;
  } else if (std::ranges::contains(kOccultFreeMiracleCubes, cube_id)) {
    info.tier_up = constants::kOccultCubeTierUp;
  }
  if (IsLegendaryGradeAvailableCube(cube_id) || info.additional) {
    info.max_grade = PotentialGrade::kLegendary;
  } else if (std::ranges::contains(kEpicCappedOccultCubes, cube_id)) {
    info.max_grade = PotentialGrade::kEpic;
  }
  if (cube_id == kPlatinumMiracleCube) {
    info.prime = PrimeMode::kAll;
  } else if (cube_id == kBlackCube || cube_id == kEnlighteningMiracleCube) {
    info.prime = PrimeMode::kBoosted;
  }
  return info;
}

// CItemInfo::IsMiracleCubeExAvailableItem 0x987A40
[[nodiscard]] bool IsMiracleCubeExAvailableItem(const wz::ItemTemplate& cube,
                                                const int32_t equip_id) {
  return cube.property()[kMiracleCubeExReqKey].ListsInt(equip_id);
}

[[nodiscard]] bool HasUpgradeSlotsOrIgnore(const wz::ItemTemplate& equip_item) {
  return equip_item.tuc() > 0 || IsTucIgnoreItem(equip_item.item_id());
}

// is_tuc_ignore_item_by_scroll 0x709DF0
[[nodiscard]] bool IsTucIgnoreItemByScroll(const int32_t scroll_id,
                                           const int32_t equip_id) {
  return (equip_id == kOrbPotentialScrollEquip &&
          scroll_id == kOrbPotentialScroll) ||
         (equip_id == kOrbPotentialScroll2Equip &&
          scroll_id == kOrbPotentialScroll2);
}

[[nodiscard]] bool IsPendantScrollEquip(const int32_t equip_id) {
  return static_cast<uint32_t>(equip_id - kPendantPotentialScrollFirst) <=
         static_cast<uint32_t>(kPendantPotentialScrollSpan);
}

[[nodiscard]] bool IsCashEquip(const UpgradeTarget& target) {
  return target.equip.base.IsCashItem() || target.equip_item.cash() != 0;
}

// The tier a line rolls at: the rank, or one lower for a line that is not
[[nodiscard]] int32_t LineBand(const int32_t rank, const bool prime) {
  return prime ? rank : std::max(0, rank - 1);
}

[[nodiscard]] int32_t RollOption(const int32_t band, const bool additional,
                                 const wz::OptionPart part, const int32_t level,
                                 util::Rng& rng) {
  static_assert(constants::kDefaultOptionWeight ==
                wz::kDefaultPotentialOptionWeight);
  const std::span<const wz::PotentialOptionCandidate> all =
      wz::ItemOptionInfo::Get().GetPotentialOptions(band, additional, part);
  const auto end = std::ranges::upper_bound(
      all, level, {}, &wz::PotentialOptionCandidate::req_level);
  const std::span candidates(all.begin(), end);
  if (candidates.empty()) {
    return 0;
  }
  const uint32_t total = candidates.back().cumulative_weight;
  if (total == 0) {
    return 0;
  }
  const auto pick =
      static_cast<uint32_t>(rng.NextInt(1, static_cast<int32_t>(total)));
  const auto found = std::ranges::lower_bound(
      candidates, pick, {}, &wz::PotentialOptionCandidate::cumulative_weight);
  return found != candidates.end() ? found->option_id : 0;
}

struct OptionStringKey {
  std::string_view key;
  wz::ItemOptionLevelInt field;
};

#define LONEMS_OPTION_STRING_KEY(name, accessor, key) \
  OptionStringKey{key, wz::ItemOptionLevelInt::name},
constexpr std::array kOptionStringKeys = {
    LONEMS_ITEM_OPTION_LEVEL_INTS(LONEMS_OPTION_STRING_KEY)};
#undef LONEMS_OPTION_STRING_KEY

// The WZ strings hold a backslash and an n where a line would break
constexpr std::string_view kOptionStringBreak = "\\n";
// The same stat is spelled "STR : +" and "STR: +", written as the second
constexpr std::string_view kOptionStringSpacedColon = " :";
// Stands for every value in a stat's name, "STR: +N%"
constexpr std::string_view kOptionStatValueMark = "N";

// The longest key the text starts with, so #incSTRr wins over #incSTR
[[nodiscard]] const OptionStringKey* MatchOptionStringKey(
    const std::string_view text) {
  const OptionStringKey* best = nullptr;
  for (const OptionStringKey& key : kOptionStringKeys) {
    if (text.starts_with(key.key) &&
        (best == nullptr || key.key.size() > best->key.size())) {
      best = &key;
    }
  }
  return best;
}

[[nodiscard]] int32_t RollLineCount(util::Rng& rng) {
  return rng.RollIfUncertain(constants::kThirdLineChance, kPotentialChanceScale)
             ? static_cast<int32_t>(kMainPotentialOptionCount)
             : static_cast<int32_t>(kMainPotentialOptionCount) - 1;
}

[[nodiscard]] bool RollPrimeLine(const PrimeMode mode, const size_t line,
                                 const bool previous_prime, util::Rng& rng) {
  if (line == 0 || mode == PrimeMode::kAll) {
    return true;
  }
  if (line == 1) {
    return rng.RollIfUncertain(mode == PrimeMode::kBoosted
                                   ? constants::kBoostedPrimeLine2Chance
                                   : constants::kPrimeLine2Chance,
                               kPotentialChanceScale);
  }
  return previous_prime && rng.RollIfUncertain(constants::kPrimeLine3Chance,
                                               kPotentialChanceScale);
}

// Writes count lines of the part at the rank, the rest of the part empty
void RollLines(ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
               const bool additional, const int32_t rank, const int32_t count,
               const PrimeMode mode, util::Rng& rng) {
  const wz::OptionPart part = GetOptionPart(equip.base.item_id);
  const int32_t level = GetPotentialLevel(equip, equip_item);
  const size_t first = additional ? kMainPotentialOptionCount : 0;
  bool previous_prime = true;
  for (size_t line = 0; line < kMainPotentialOptionCount; ++line) {
    uint16_t option = 0;
    if (std::cmp_less(line, count)) {
      const bool prime = RollPrimeLine(mode, line, previous_prime, rng);
      previous_prime = prime;
      option = static_cast<uint16_t>(
          RollOption(LineBand(rank, prime), additional, part, level, rng));
    }
    equip.option.options[first + line] = option;
  }
}

void SetRank(ItemSlotEquip& equip, const int32_t rank) {
  equip.option.grade = static_cast<uint8_t>((equip.option.grade & ~kRankMask) |
                                            (rank & kRankMask));
}

[[nodiscard]] PotentialGrade RollDropGrade(util::Rng& rng) {
  int32_t total = 0;
  for (const int32_t weight : constants::kDropPotentialGradeWeights) {
    total += weight;
  }
  int32_t pick = rng.NextInt(1, total);
  for (size_t i = 0; i < constants::kDropPotentialGradeWeights.size(); ++i) {
    pick -= constants::kDropPotentialGradeWeights[i];
    if (pick <= 0) {
      return static_cast<PotentialGrade>(i + 1);
    }
  }
  return PotentialGrade::kRare;
}

[[nodiscard]] PotentialGrade GetItemOptionUpgradeGrade(
    const int32_t scroll_id) {
  if (IsUniqueUpgradeItem(scroll_id)) {
    return PotentialGrade::kUnique;
  }
  return IsEpicUpgradeItem(scroll_id) ? PotentialGrade::kEpic
                                      : PotentialGrade::kRare;
}

// The assist bits act as on a CP 201 scroll that uses no upgrade slot
[[nodiscard]] UpgradeOutcome UsePotentialScroll(const wz::ItemTemplate& scroll,
                                                const UpgradeTarget& target,
                                                const UpgradeRates& rates,
                                                const PotentialGrade grade,
                                                const bool additional,
                                                util::Rng& rng) {
  const ItemSlotEquip& equip = target.equip;
  UpgradeOutcome out{.result = ItemUpgradeResult::kSuccess,
                     .consume_scroll = true,
                     .equip = equip};
  int32_t rate = SuccessPercent(scroll);
  if (equip.HasAttribute(kLuckyDayAttribute)) {
    rate += constants::kLuckyDayBonusPercent;
  }
  if (rng.RollIfUncertain(std::min(rate, constants::kMaxSuccessPercent),
                          constants::kMaxSuccessPercent)) {
    SetHiddenPotential(out.equip, grade, additional);
  } else {
    out.result = ItemUpgradeResult::kFail;
    out.consume_scroll = !equip.HasAttribute(kScrollBarrierAttribute);
    if (scroll.cursed() > 0 &&
        rng.RollIfUncertain(scroll.cursed(), constants::kMaxSuccessPercent) &&
        !equip.HasAttribute(kBarrierAttribute) &&
        !rng.RollIfUncertain(rates.item_cursed_protect_r,
                             constants::kMaxSuccessPercent)) {
      out.result = ItemUpgradeResult::kDestroyed;
    }
  }
  out.equip.item.attribute = static_cast<int16_t>(out.equip.item.attribute &
                                                  ~kUpgradeAssistAttributes);
  return out;
}

}  // namespace

bool IsNoPotentialBodyPart(const int32_t item_id) {
  switch (static_cast<EquipCategory>(ItemSubType(item_id))) {
    case EquipCategory::kDragonCap:
    case EquipCategory::kDragonPendant:
    case EquipCategory::kDragonWing:
    case EquipCategory::kDragonShoes:
    case EquipCategory::kMechanicEngine:
    case EquipCategory::kMechanicArm:
    case EquipCategory::kMechanicLeg:
    case EquipCategory::kMechanicFrame:
    case EquipCategory::kMechanicTransister:
    case EquipCategory::kTotem:
    case EquipCategory::kMonsterBattleCap:
    case EquipCategory::kMonsterBattleClothes:
    case EquipCategory::kMonsterBattleGloves:
    case EquipCategory::kMonsterBattleShoes:
    case EquipCategory::kMonsterBattleCape:
    case EquipCategory::kMonsterBattleWeapon:
      return true;
    default:
      return false;
  }
}

int32_t GetPotentialOptionCount(const ItemSlotEquip& equip) {
  return static_cast<int32_t>(std::ranges::count_if(
      std::span(equip.option.options).first(kMainPotentialOptionCount),
      [](const uint16_t option) { return option != 0; }));
}

int32_t GetAdditionalOptionCount(const ItemSlotEquip& equip) {
  if (equip.option.options[kMainPotentialOptionCount] <
      kAdditionalGradeLineMin) {
    return 0;
  }
  return static_cast<int32_t>(std::ranges::count_if(
      std::span(equip.option.options)
          .subspan(kMainPotentialOptionCount, kMainPotentialOptionCount),
      [](const uint16_t option) { return option != 0; }));
}

int32_t GetPotentialLevel(const ItemSlotEquip& equip,
                          const wz::ItemTemplate& equip_item) {
  return equip_item.req_level() + equip.item.inc_req;
}

wz::OptionPart GetOptionPart(const int32_t item_id) {
  using wz::OptionPart;
  switch (static_cast<EquipCategory>(ItemSubType(item_id))) {
    case EquipCategory::kCap:
      return OptionPart::kCap;
    case EquipCategory::kFaceAccessory:
    case EquipCategory::kEyeAccessory:
    case EquipCategory::kEarrings:
    case EquipCategory::kRing:
    case EquipCategory::kPendant:
      return OptionPart::kAccessory;
    case EquipCategory::kCoat:
      return OptionPart::kClothes;
    case EquipCategory::kLongcoat:
      return OptionPart::kLongcoat;
    case EquipCategory::kPants:
      return OptionPart::kPants;
    case EquipCategory::kShoes:
      return OptionPart::kShoes;
    case EquipCategory::kGlove:
      return OptionPart::kGloves;
    case EquipCategory::kShield:
    case EquipCategory::kKatara:
    case EquipCategory::kSecondary:
      return OptionPart::kSecondary;
    case EquipCategory::kCape:
      return OptionPart::kCape;
    case EquipCategory::kBelt:
      return OptionPart::kBelt;
    case EquipCategory::kShoulder:
      return OptionPart::kShoulder;
    case EquipCategory::kEmblem:
      return OptionPart::kEmblem;
    default:
      break;
  }
  if (IsNewSubWeapon(item_id)) {
    return OptionPart::kSecondary;
  }
  return character::GetWeaponType(item_id) != WeaponType::kNone
             ? OptionPart::kWeapon
             : OptionPart::kOther;
}

int64_t GetItemReleaseCost(const int32_t level) {
  const int64_t squared = int64_t{level} * level;
  if (level <= kReleaseCostFreeLevel) {
    return 0;
  }
  if (level <= kReleaseCostLowLevel) {
    return squared * kReleaseCostLowHalves / kReleaseCostHalfDivisor;
  }
  if (level <= kReleaseCostMidLevel) {
    return squared * kReleaseCostMidHalves / kReleaseCostHalfDivisor;
  }
  return squared * kReleaseCostHighHalves / kReleaseCostHalfDivisor;
}

int64_t GetItemReleaseCostAppliedGlass(const int32_t level,
                                       const int32_t glass_id) {
  if (glass_id == kBasicMagnifyingGlass || !IsReleaseItem(glass_id)) {
    return level > kReleaseCostFreeLevel ? GetItemReleaseCost(level) : 0;
  }
  if (glass_id == kAverageMagnifyingGlass) {
    return level > kReleaseCostLowLevel ? GetItemReleaseCost(level) : 0;
  }
  if (glass_id == kAdvancedMagnifyingGlass) {
    return level > kReleaseCostMidLevel ? GetItemReleaseCost(level) : 0;
  }
  return 0;
}

int32_t GetMagnifyingGlassesIdFromInsight(const int32_t insight) {
  if (insight < kInsightBasicGlass || insight > kInsightMax) {
    return kNoMagnifyingGlass;
  }
  if (insight < kInsightAverageGlass) {
    return kBasicMagnifyingGlass;
  }
  return insight < kInsightAdvancedGlass ? kAverageMagnifyingGlass
                                         : kAdvancedMagnifyingGlass;
}

UpgradeRefusal CheckPotentialEquip(const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  const int32_t equip_id = equip.base.item_id;
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  if (IsNoPotentialBodyPart(equip_id) || IsCashEquip(target) ||
      !HasUpgradeSlotsOrIgnore(target.equip_item) ||
      (equip_id >= kNoPotentialSubWeaponFirst &&
       equip_id < kNoPotentialSubWeaponEnd)) {
    return "equip cannot hold potential";
  }
  if (target.equip_item.fixed_potential() != 0 ||
      target.equip_item.fixed_grade() > 0 ||
      target.equip_item.no_potential() != 0) {
    return "fixed or blocked potential";
  }
  return std::nullopt;
}

UpgradeRefusal CheckUnReleaseEquipItem(const wz::ItemTemplate& cube,
                                       const UpgradeTarget& target) {
  if (const UpgradeRefusal refused = CheckPotentialEquip(target)) {
    return refused;
  }
  const ItemSlotEquip& equip = target.equip;
  const int32_t cube_id = cube.item_id();
  const auto grade = static_cast<PotentialGrade>(equip.GetGrade());
  if (grade == PotentialGrade::kNone || !equip.IsReleased()) {
    return "no revealed potential";
  }
  if (grade >= PotentialGrade::kUnique &&
      std::ranges::contains(kEpicCappedOccultCubes, cube_id)) {
    return "Occult Cube past Epic";
  }
  if (grade == PotentialGrade::kLegendary &&
      !IsLegendaryGradeAvailableCube(cube_id)) {
    return "cube cannot reset Legendary";
  }
  if ((cube_id == kMapleSaintWeaponCube ||
       GetCubeCashSlotItemType(cube_id) ==
           CubeCashSlotItemType::kMiracleCubeEx) &&
      !IsMiracleCubeExAvailableItem(cube, equip.base.item_id)) {
    return "equip not in the cube's req list";
  }
  if (cube_id == kHermesCubeItemId &&
      target.equip_item.req_level() > kHermesCubeMaxLevel) {
    return "Hermes Cube past its level";
  }
  return std::nullopt;
}

UpgradeRefusal CheckAdditionalUnRelease(const UpgradeTarget& target) {
  if (const UpgradeRefusal refused = CheckPotentialEquip(target)) {
    return refused;
  }
  if (!target.equip.IsAdditionalReleased() ||
      GetAdditionalOptionCount(target.equip) == 0) {
    return "no revealed bonus potential";
  }
  return std::nullopt;
}

UpgradeRefusal CheckItemOptionSlotExtend(const bool additional,
                                         const UpgradeTarget& target) {
  if (const UpgradeRefusal refused = CheckPotentialEquip(target)) {
    return refused;
  }
  const ItemSlotEquip& equip = target.equip;
  const int32_t count = additional ? GetAdditionalOptionCount(equip)
                                   : GetPotentialOptionCount(equip);
  const bool released =
      additional ? equip.IsAdditionalReleased() : equip.IsReleased();
  if (!released || count < 1 ||
      std::cmp_greater_equal(count, kMainPotentialOptionCount)) {
    return "needs a revealed potential with 1 or 2 lines";
  }
  return std::nullopt;
}

UpgradeRefusal CheckItemRelease(const int32_t glass_id,
                                const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  const bool hidden_main = equip.GetGrade() != 0 && !equip.IsReleased();
  const bool hidden_additional = !equip.IsAdditionalReleased();
  if (!hidden_main && !hidden_additional) {
    return "nothing hidden";
  }
  const int32_t req_level = target.equip_item.req_level();
  if ((glass_id == kBasicMagnifyingGlass &&
       req_level > kReleaseCostFreeLevel) ||
      (glass_id == kAverageMagnifyingGlass &&
       req_level > kReleaseCostLowLevel) ||
      (glass_id == kAdvancedMagnifyingGlass &&
       req_level > kReleaseCostMidLevel)) {
    return "glass below the equip's level";
  }
  return std::nullopt;
}

UpgradeRefusal CheckItemOptionModifyEquipItem(const wz::ItemTemplate& scroll,
                                              const bool scroll_protected,
                                              const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  const int32_t scroll_id = scroll.item_id();
  const int32_t equip_id = equip.base.item_id;
  if (scroll_protected) {
    return "scroll sealed";
  }
  if (equip.IsProtectedItem()) {
    return "equip sealed";
  }
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  if (IsNoPotentialBodyPart(equip_id) || IsCashEquip(target)) {
    return "equip cannot hold potential";
  }
  if (target.equip_item.tuc() == 0 && !IsTucIgnoreItem(equip_id) &&
      !IsTucIgnoreItemByScroll(scroll_id, equip_id)) {
    return "no upgrade slots";
  }
  if ((scroll_id == kOrbPotentialScroll &&
       equip_id != kOrbPotentialScrollEquip) ||
      (scroll_id == kOrbPotentialScroll2 &&
       equip_id != kOrbPotentialScroll2Equip) ||
      (scroll_id == kFaceAccessoryPotentialScroll &&
       static_cast<uint32_t>(equip_id - kFaceAccessoryPotentialScrollFirst) >
           static_cast<uint32_t>(kFaceAccessoryPotentialScrollSpan)) ||
      (scroll_id == kPendantPotentialScroll &&
       !IsPendantScrollEquip(equip_id)) ||
      (IsPendantScrollEquip(equip_id) &&
       scroll_id != kPendantPotentialScroll)) {
    return "scroll is not for this equip";
  }
  if (target.equip_item.no_potential() != 0) {
    return "potential blocked";
  }
  const auto grade = static_cast<PotentialGrade>(equip.GetGrade());
  if (IsEpicUpgradeItem(scroll_id)) {
    if (grade != PotentialGrade::kNone &&
        (!equip.IsReleased() || grade != PotentialGrade::kRare)) {
      return "Epic scroll needs no potential or a revealed Rare";
    }
  } else if (IsUniqueUpgradeItem(scroll_id)) {
    if (grade != PotentialGrade::kNone &&
        (!equip.IsReleased() ||
         (grade != PotentialGrade::kRare && grade != PotentialGrade::kEpic))) {
      return "Unique scroll needs a revealed Rare or Epic";
    }
  } else if (grade != PotentialGrade::kNone) {
    return "already has potential";
  }
  return std::nullopt;
}

UpgradeRefusal CheckAdditionalOptModifyEquipItem(const wz::ItemTemplate& scroll,
                                                 const bool scroll_protected,
                                                 const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  const int32_t scroll_id = scroll.item_id();
  const int32_t equip_id = equip.base.item_id;
  if (!IsAdditionalOptionUpgradeItem(scroll_id)) {
    return "not a bonus potential scroll";
  }
  if (scroll_protected || equip.IsProtectedItem()) {
    return "sealed";
  }
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  if (equip.GetGrade() == 0 || equip.GetAdditionalGrade() > 0 ||
      !equip.IsAdditionalReleased()) {
    return "needs potential and no bonus potential";
  }
  if (IsNoPotentialBodyPart(equip_id) || IsCashEquip(target)) {
    return "equip cannot hold potential";
  }
  if ((scroll_id == kPendantAdditionalOptScroll) !=
      IsPendantScrollEquip(equip_id)) {
    return "scroll is not for this equip";
  }
  if (!HasUpgradeSlotsOrIgnore(target.equip_item) &&
      !IsTucIgnoreItemByScroll(scroll_id, equip_id)) {
    return "no upgrade slots";
  }
  if (target.equip_item.no_potential() != 0) {
    return "potential blocked";
  }
  return std::nullopt;
}

CubeOutcome RollCube(const int32_t cube_id, const UpgradeTarget& target,
                     util::Rng& rng) {
  const auto [tier_up, max_grade, prime, reroll_count, additional] =
      GetCubeInfo(cube_id);
  CubeOutcome out{.equip = target.equip};
  const int32_t rank =
      additional ? target.equip.GetAdditionalGrade() : target.equip.GetGrade();
  int32_t new_rank = rank;
  if (rank >= int32_t{std::to_underlying(PotentialGrade::kRare)} &&
      rank < int32_t{std::to_underlying(max_grade)} &&
      rng.RollIfUncertain(tier_up[static_cast<size_t>(rank - 1)],
                          kPotentialChanceScale)) {
    ++new_rank;
  }
  int32_t count = additional ? GetAdditionalOptionCount(target.equip)
                             : GetPotentialOptionCount(target.equip);
  if (reroll_count || count == 0) {
    count = RollLineCount(rng);
  }
  RollLines(out.equip, target.equip_item, additional, new_rank, count, prime,
            rng);
  if (!additional) {
    SetRank(out.equip, new_rank);
  }
  out.grade_up = new_rank > rank;
  return out;
}

std::vector<int32_t> GetCubeOptionCandidates(const int32_t cube_id,
                                             const UpgradeTarget& target) {
  const CubeInfo info = GetCubeInfo(cube_id);
  const int32_t rank = info.additional ? target.equip.GetAdditionalGrade()
                                       : target.equip.GetGrade();
  std::vector<int32_t> options;
  if (rank < int32_t{std::to_underlying(PotentialGrade::kRare)}) {
    return options;
  }
  const int32_t top = rank < int32_t{std::to_underlying(info.max_grade)} &&
                              info.tier_up[static_cast<size_t>(rank - 1)] > 0
                          ? rank + 1
                          : rank;
  const int32_t bottom =
      info.prime == PrimeMode::kAll ? rank : LineBand(rank, false);
  const wz::OptionPart part = GetOptionPart(target.equip.base.item_id);
  const int32_t level = GetPotentialLevel(target.equip, target.equip_item);
  for (int32_t band = bottom; band <= top; ++band) {
    for (const wz::PotentialOptionCandidate& candidate :
         wz::ItemOptionInfo::Get().GetPotentialOptions(band, info.additional,
                                                       part)) {
      if (candidate.req_level > level) {
        break;
      }
      if (!std::ranges::contains(options, candidate.option_id)) {
        options.push_back(candidate.option_id);
      }
    }
  }
  return options;
}

PotentialLine DescribePotentialOption(const int32_t option_id,
                                      const int32_t level) {
  PotentialLine line;
  line.grade = GetOptionGrade(option_id);
  const wz::ItemOptionEntry* entry =
      wz::ItemOptionInfo::Get().GetItemOption(option_id);
  if (entry == nullptr) {
    return line;
  }
  const wz::ItemOptionLevelData* data = entry->GetLevelData(level);
  std::string_view text = entry->string();
  line.text.reserve(text.size());
  line.stat.reserve(text.size());
  const auto append = [&](const std::string_view part) {
    line.text += part;
    line.stat += part;
  };
  bool measured = false;
  while (!text.empty()) {
    if (text.starts_with(kOptionStringSpacedColon)) {
      text.remove_prefix(1);
    } else if (text.starts_with(kOptionStringBreak)) {
      append(" ");
      text.remove_prefix(kOptionStringBreak.size());
    } else if (text.front() != '#') {
      append(text.substr(0, 1));
      text.remove_prefix(1);
    } else {
      text.remove_prefix(1);
      const OptionStringKey* key = MatchOptionStringKey(text);
      if (key == nullptr) {
        continue;
      }
      const int32_t value =
          data != nullptr ? data->values().Get(key->field) : 0;
      line.text += std::to_string(value);
      line.stat += kOptionStatValueMark;
      if (!measured || key->field != wz::ItemOptionLevelInt::kProp) {
        line.value = value;
        measured = key->field != wz::ItemOptionLevelInt::kProp;
      }
      text.remove_prefix(key->key.size());
    }
  }
  return line;
}

std::vector<PotentialLine> DescribePotentialLines(
    const ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
    const bool additional) {
  std::vector<PotentialLine> lines;
  if (additional ? GetAdditionalOptionCount(equip) == 0 : !equip.IsReleased()) {
    return lines;
  }
  const PotentialOptionLevels levels =
      GetItemPotentialOptionLevel(equip, &equip_item);
  const size_t first = additional ? kMainPotentialOptionCount : 0;
  for (size_t line = first; line < first + kMainPotentialOptionCount; ++line) {
    if (const int32_t option = equip.GetPotentialOption(line); option != 0) {
      lines.push_back(DescribePotentialOption(option, levels[line]));
    }
  }
  return lines;
}

void RollDropPotential(ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
                       util::Rng& rng, const bool guaranteed) {
  const UpgradeTarget target{.equip = equip, .equip_item = equip_item};
  if (CheckPotentialEquip(target) || equip.GetGrade() != 0 ||
      (!guaranteed && !rng.RollIfUncertain(constants::kDropPotentialChance,
                                           kPotentialChanceScale))) {
    return;
  }
  SetHiddenPotential(equip, RollDropGrade(rng), false);
}

void SetHiddenPotential(ItemSlotEquip& equip, const PotentialGrade grade,
                        const bool additional) {
  const size_t first = additional ? kMainPotentialOptionCount : 0;
  for (size_t line = 0; line < kMainPotentialOptionCount; ++line) {
    equip.option.options[first + line] = 0;
  }
  if (additional) {
    equip.option.options[first] = uint16_t{std::to_underlying(grade)};
    equip.option.grade =
        static_cast<uint8_t>(grade == PotentialGrade::kNone
                                 ? equip.option.grade & ~kAdditionalHiddenGrade
                                 : equip.option.grade | kAdditionalHiddenGrade);
    return;
  }
  equip.option.grade =
      static_cast<uint8_t>((equip.option.grade & kAdditionalHiddenGrade) |
                           std::to_underlying(grade));
}

void RevealPotential(ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
                     const bool additional, util::Rng& rng) {
  if (additional) {
    if (const int32_t rank = equip.GetAdditionalGrade();
        rank != 0 && equip.option.options[kMainPotentialOptionCount] <
                         kAdditionalGradeLineMin) {
      RollLines(equip, equip_item, true, rank, RollLineCount(rng),
                PrimeMode::kNormal, rng);
    }
    equip.option.grade =
        static_cast<uint8_t>(equip.option.grade & ~kAdditionalHiddenGrade);
    return;
  }
  RollLines(equip, equip_item, false, equip.GetGrade(), RollLineCount(rng),
            PrimeMode::kNormal, rng);
  equip.option.grade =
      static_cast<uint8_t>(equip.option.grade | kReleasedGrade);
}

ReleaseOutcome ReleasePotential(const UpgradeTarget& target, util::Rng& rng) {
  ReleaseOutcome out{.equip = target.equip};
  const bool hidden_main =
      target.equip.GetGrade() != 0 && !target.equip.IsReleased();
  const bool hidden_additional = !target.equip.IsAdditionalReleased();
  if (hidden_main) {
    RevealPotential(out.equip, target.equip_item, false, rng);
  }
  if (hidden_additional) {
    RevealPotential(out.equip, target.equip_item, true, rng);
  }
  out.additional_only = !hidden_main && hidden_additional;
  return out;
}

SlotExtendOutcome UseItemOptionSlotExtend(const wz::ItemTemplate& stamp,
                                          const bool additional,
                                          const UpgradeTarget& target,
                                          util::Rng& rng) {
  SlotExtendOutcome out{.equip = target.equip};
  if (!rng.RollIfUncertain(SuccessPercent(stamp),
                           constants::kMaxSuccessPercent)) {
    out.destroyed =
        !target.indestructible && stamp.cursed() > 0 &&
        rng.RollIfUncertain(stamp.cursed(), constants::kMaxSuccessPercent);
    return out;
  }
  const size_t first = additional ? kMainPotentialOptionCount : 0;
  const int32_t rank =
      additional ? target.equip.GetAdditionalGrade() : target.equip.GetGrade();
  for (size_t line = 1; line < kMainPotentialOptionCount; ++line) {
    if (out.equip.option.options[first + line] != 0) {
      continue;
    }
    const bool prime = rng.RollIfUncertain(constants::kPrimeLine2Chance,
                                           kPotentialChanceScale);
    out.equip.option.options[first + line] = static_cast<uint16_t>(
        RollOption(LineBand(rank, prime), additional,
                   GetOptionPart(target.equip.base.item_id),
                   GetPotentialLevel(target.equip, target.equip_item), rng));
    out.success = out.equip.option.options[first + line] != 0;
    break;
  }
  return out;
}

UpgradeOutcome UseItemOptionUpgradeItem(const wz::ItemTemplate& scroll,
                                        const UpgradeTarget& target,
                                        const UpgradeRates& rates,
                                        util::Rng& rng) {
  return UsePotentialScroll(scroll, target, rates,
                            GetItemOptionUpgradeGrade(scroll.item_id()), false,
                            rng);
}

UpgradeOutcome UseAdditionalOptUpgradeItem(const wz::ItemTemplate& scroll,
                                           const UpgradeTarget& target,
                                           const UpgradeRates& rates,
                                           util::Rng& rng) {
  return UsePotentialScroll(scroll, target, rates, PotentialGrade::kRare, true,
                            rng);
}

UpgradeRefusal CheckSecondaryPotentialTransferEquip(
    const UpgradeTarget& target) {
  if (const UpgradeRefusal refused = CheckPotentialEquip(target)) {
    return refused;
  }
  const int32_t equip_id = target.equip.base.item_id;
  if (equip_id == constants::kStoneShieldItemId) {
    return "cannot use a Stone Shield as the secondary";
  }
  if (IsZeroWeaponItem(equip_id) || !IsSubWeapon(equip_id) ||
      GetOptionPart(equip_id) != wz::OptionPart::kSecondary) {
    return "not an eligible secondary weapon";
  }
  if (target.equip.IsProtectedItem()) {
    return "equip sealed";
  }
  return std::nullopt;
}

UpgradeRefusal CheckTransferablePotential(const ItemSlotEquip& equip) {
  const bool has_main = equip.GetGrade() != 0;
  if (has_main && !equip.IsReleased()) {
    return "potential not revealed";
  }
  if (!equip.IsAdditionalReleased()) {
    return "bonus potential not revealed";
  }
  if (!has_main && GetAdditionalOptionCount(equip) == 0) {
    return "no potential";
  }
  return std::nullopt;
}

void CopyPotential(const ItemSlotEquip& source, ItemSlotEquip& destination) {
  constexpr uint8_t kPotentialGradeMask =
      kRankMask | kReleasedGrade | kAdditionalHiddenGrade;
  destination.option.grade =
      static_cast<uint8_t>((destination.option.grade & ~kPotentialGradeMask) |
                           (source.option.grade & kPotentialGradeMask));
  std::copy_n(source.option.options.begin(), kPotentialOptionCount,
              destination.option.options.begin());
}

void ClearPotential(ItemSlotEquip& equip) {
  constexpr uint8_t kPotentialGradeMask =
      kRankMask | kReleasedGrade | kAdditionalHiddenGrade;
  equip.option.grade =
      static_cast<uint8_t>(equip.option.grade & ~kPotentialGradeMask);
  std::fill_n(equip.option.options.begin(), kPotentialOptionCount, uint16_t{0});
}

}  // namespace lonems::game::item

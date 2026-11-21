#include "game/item/ex_grade_option.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <numeric>
#include <optional>
#include <string_view>
#include <utility>

#include "game/character/new_character.h"
#include "game/constants/item/enchant_constants.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "util/rng.h"
#include "wz/item_info.h"

namespace lonems::game::item {

namespace {

namespace ec = constants;

enum class ExGradeField : uint8_t {
  kStr,
  kDex,
  kInt,
  kLuk,
  kMaxHp,
  kMaxMp,
  kPad,
  kMad,
  kPdd,
  kMdd,
  kAcc,
  kEva,
  kSpeed,
  kJump,
  kStatR,
  kBdr,
  kDamR,
  kReduceReq,
};

constexpr size_t kExGradeFieldCount = 18;

using FieldDeltas = std::array<int32_t, kExGradeFieldCount>;

struct LineFields {
  std::array<ExGradeField, 2> fields{};
  size_t count = 0;
};

constexpr std::array<std::string_view, kExGradeOptionTypeCount> kTypeNames = {
    "STR",          "DEX",     "INT",        "LUK",     "STR+DEX", "STR+INT",
    "STR+LUK",      "DEX+INT", "DEX+LUK",    "INT+LUK", "ATT",     "M.ATT",
    "DEF",          "Max HP",  "Max MP",     "Speed",   "Jump",    "All Stat%",
    "Boss Damage%", "Damage%", "Level -req", "ACC",     "AVOID"};

[[nodiscard]] constexpr LineFields One(const ExGradeField field) {
  return {.fields = {field}, .count = 1};
}

[[nodiscard]] constexpr LineFields Two(const ExGradeField first,
                                       const ExGradeField second) {
  return {.fields = {first, second}, .count = 2};
}

[[nodiscard]] constexpr LineFields GetLineFields(const ExGradeOptionType type) {
  using enum ExGradeOptionType;
  using F = ExGradeField;
  switch (type) {
    case kStr:
      return One(F::kStr);
    case kDex:
      return One(F::kDex);
    case kInt:
      return One(F::kInt);
    case kLuk:
      return One(F::kLuk);
    case kStrDex:
      return Two(F::kStr, F::kDex);
    case kStrInt:
      return Two(F::kStr, F::kInt);
    case kStrLuk:
      return Two(F::kStr, F::kLuk);
    case kDexInt:
      return Two(F::kDex, F::kInt);
    case kDexLuk:
      return Two(F::kDex, F::kLuk);
    case kIntLuk:
      return Two(F::kInt, F::kLuk);
    case kPad:
      return One(F::kPad);
    case kMad:
      return One(F::kMad);
    case kDef:
      return Two(F::kPdd, F::kMdd);
    case kMaxHp:
      return One(F::kMaxHp);
    case kMaxMp:
      return One(F::kMaxMp);
    case kSpeed:
      return One(F::kSpeed);
    case kJump:
      return One(F::kJump);
    case kStatR:
      return One(F::kStatR);
    case kBdr:
      return One(F::kBdr);
    case kDamR:
      return One(F::kDamR);
    case kReduceReq:
      return One(F::kReduceReq);
    case kAcc:
      return One(F::kAcc);
    case kEva:
      return One(F::kEva);
  }
  return {};
}

[[nodiscard]] int32_t GetField(const ItemSlotEquipBase& equip,
                               const ExGradeField field) {
  using enum ExGradeField;
  switch (field) {
    case kStr:
      return equip.str;
    case kDex:
      return equip.dex;
    case kInt:
      return equip.int_;
    case kLuk:
      return equip.luk;
    case kMaxHp:
      return equip.max_hp;
    case kMaxMp:
      return equip.max_mp;
    case kPad:
      return equip.pad;
    case kMad:
      return equip.mad;
    case kPdd:
      return equip.pdd;
    case kMdd:
      return equip.mdd;
    case kAcc:
      return equip.acc;
    case kEva:
      return equip.eva;
    case kSpeed:
      return equip.speed;
    case kJump:
      return equip.jump;
    case kStatR:
      return equip.stat_r;
    case kBdr:
      return equip.bdr;
    case kDamR:
      return equip.dam_r;
    case kReduceReq:
      return equip.reduce_req;
  }
  return 0;
}

[[nodiscard]] constexpr int32_t FieldMax(const ExGradeField field) {
  switch (field) {
    case ExGradeField::kStatR:
    case ExGradeField::kBdr:
    case ExGradeField::kDamR:
    case ExGradeField::kReduceReq:
      return std::numeric_limits<uint8_t>::max();
    default:
      return std::numeric_limits<int16_t>::max();
  }
}

void SetField(ItemSlotEquipBase& equip, const ExGradeField field,
              const int32_t value) {
  using enum ExGradeField;
  const auto wide = static_cast<int16_t>(value);
  const auto narrow = static_cast<uint8_t>(value);
  switch (field) {
    case kStr:
      equip.str = wide;
      return;
    case kDex:
      equip.dex = wide;
      return;
    case kInt:
      equip.int_ = wide;
      return;
    case kLuk:
      equip.luk = wide;
      return;
    case kMaxHp:
      equip.max_hp = wide;
      return;
    case kMaxMp:
      equip.max_mp = wide;
      return;
    case kPad:
      equip.pad = wide;
      return;
    case kMad:
      equip.mad = wide;
      return;
    case kPdd:
      equip.pdd = wide;
      return;
    case kMdd:
      equip.mdd = wide;
      return;
    case kAcc:
      equip.acc = wide;
      return;
    case kEva:
      equip.eva = wide;
      return;
    case kSpeed:
      equip.speed = wide;
      return;
    case kJump:
      equip.jump = wide;
      return;
    case kStatR:
      equip.stat_r = narrow;
      return;
    case kBdr:
      equip.bdr = narrow;
      return;
    case kDamR:
      equip.dam_r = narrow;
      return;
    case kReduceReq:
      equip.reduce_req = narrow;
      return;
  }
}

void AddLines(const ExGradeLines& lines, const wz::ItemTemplate& equip_item,
              const int32_t sign, FieldDeltas& deltas) {
  for (const ExGradeLine& line : lines.all()) {
    const int32_t value = GetExGradeLineValue(line, equip_item);
    const LineFields fields = GetLineFields(line.type);
    for (size_t i = 0; i < fields.count; ++i) {
      deltas.at(static_cast<size_t>(fields.fields.at(i))) += sign * value;
    }
  }
}

[[nodiscard]] int32_t RollExGrade(const wz::ItemTemplate& flame,
                                  util::Rng& rng) {
  const int32_t grade = flame.ex_grade();
  if (grade >= ec::kMinExGrade) {
    return std::min(grade, ec::kMaxExGrade);
  }
  const int32_t total = std::accumulate(ec::kExGradeWeights.begin(),
                                        ec::kExGradeWeights.end(), 0);
  int32_t roll = rng.NextInt(1, total);
  int32_t rolled = ec::kMinExGrade;
  for (const int32_t weight : ec::kExGradeWeights) {
    if (roll <= weight) {
      return rolled;
    }
    roll -= weight;
    ++rolled;
  }
  return ec::kMinExGrade;
}

}  // namespace

std::string_view ExGradeOptionTypeName(const ExGradeOptionType type) {
  const auto index = static_cast<size_t>(type);
  return index < kTypeNames.size() ? kTypeNames.at(index) : "?";
}

std::optional<ExGradeLines> DecodeExGradeOption(int64_t ex_grade_option) {
  if (ex_grade_option < 0) {
    return std::nullopt;
  }
  ExGradeLines out;
  while (ex_grade_option != 0) {
    if (out.count == ec::kMaxExGradeLines) {
      return std::nullopt;
    }
    const int64_t group = ex_grade_option % ec::kExGradeOptionGroupBase;
    ex_grade_option /= ec::kExGradeOptionGroupBase;
    const int64_t type = group / ec::kExGradeLineTypeBase;
    const int64_t tier = group % ec::kExGradeLineTypeBase;
    if (std::cmp_greater_equal(type, kExGradeOptionTypeCount) || tier < 1 ||
        tier > ec::kMaxExGradeTier) {
      return std::nullopt;
    }
    out.lines.at(out.count) = {.type = static_cast<ExGradeOptionType>(type),
                               .tier = static_cast<uint8_t>(tier)};
    ++out.count;
  }
  return out;
}

int64_t EncodeExGradeOption(const ExGradeLines& lines) {
  int64_t value = 0;
  int64_t place = 1;
  for (const ExGradeLine& line : lines.all()) {
    value +=
        place * (static_cast<int64_t>(line.type) * ec::kExGradeLineTypeBase +
                 line.tier);
    place *= ec::kExGradeOptionGroupBase;
  }
  return value;
}

int32_t GetExGradeLineValue(const ExGradeLine& line,
                            const wz::ItemTemplate& equip_item) {
  using enum ExGradeOptionType;
  const int32_t level = equip_item.req_level();
  const int32_t tier = line.tier;
  const bool weapon =
      character::GetWeaponType(equip_item.item_id()) != WeaponType::kNone;
  const int32_t stat_step = level / ec::kExGradeStatLevelStep + 1;
  const int32_t double_step = level / ec::kExGradeDoubleStatLevelStep + 1;
  switch (line.type) {
    case kStr:
    case kDex:
    case kInt:
    case kLuk:
    case kDef:
    case kAcc:
    case kEva:
      return tier * stat_step;
    case kStrDex:
    case kStrInt:
    case kStrLuk:
    case kDexInt:
    case kDexLuk:
    case kIntLuk:
      return tier * double_step;
    case kPad:
    case kMad: {
      if (!weapon) {
        return tier;
      }
      const int32_t base =
          line.type == kPad ? equip_item.inc_pad() : equip_item.inc_mad();
      if (base <= 0) {
        return 0;
      }
      return std::max(tier,
                      base * tier * double_step / ec::kExGradePercentBase);
    }
    case kMaxHp:
    case kMaxMp:
      return tier * level * ec::kExGradeHpMpPerLevel;
    case kSpeed:
    case kJump:
    case kStatR:
      return tier;
    case kBdr:
      return weapon ? tier * ec::kExGradeBossDamagePerTier : 0;
    case kDamR:
      return weapon ? tier : 0;
    case kReduceReq: {
      const int32_t reduce = tier * ec::kExGradeReduceReqPerTier;
      return reduce <= level ? reduce : 0;
    }
  }
  return 0;
}

bool ReplaceExGradeLines(const ExGradeLines& removed, const ExGradeLines& added,
                         const wz::ItemTemplate& equip_item,
                         ItemSlotEquipBase& equip) {
  FieldDeltas deltas{};
  AddLines(removed, equip_item, -1, deltas);
  AddLines(added, equip_item, 1, deltas);
  std::array<int32_t, kExGradeFieldCount> values{};
  for (size_t i = 0; i < kExGradeFieldCount; ++i) {
    const auto field = static_cast<ExGradeField>(i);
    const int32_t current = GetField(equip, field);
    const int32_t value = deltas.at(i) < 0 ? std::max(current + deltas.at(i),
                                                      std::min(current, 0))
                                           : current + deltas.at(i);
    if (deltas.at(i) != 0 && value > FieldMax(field)) {
      return false;
    }
    values.at(i) = value;
  }
  for (size_t i = 0; i < kExGradeFieldCount; ++i) {
    if (deltas.at(i) != 0) {
      SetField(equip, static_cast<ExGradeField>(i), values.at(i));
    }
  }
  return true;
}

ExGradeLines RollExGradeLines(const wz::ItemTemplate& flame,
                              const wz::ItemTemplate& equip_item,
                              util::Rng& rng) {
  const int32_t grade = RollExGrade(flame, rng);
  const int32_t count = rng.NextInt(ec::kMinExGradeLines,
                                    static_cast<int32_t>(ec::kMaxExGradeLines));
  std::array<bool, kExGradeOptionTypeCount> used{};
  ExGradeLines out;
  for (int32_t i = 0; i < count; ++i) {
    const auto tier =
        static_cast<uint8_t>(rng.NextInt(grade, grade + ec::kExGradeTierSpan));
    std::array<ExGradeOptionType, kExGradeOptionTypeCount> candidates{};
    size_t candidate_count = 0;
    for (size_t type = 0; type < kExGradeOptionTypeCount; ++type) {
      const ExGradeLine line{.type = static_cast<ExGradeOptionType>(type),
                             .tier = tier};
      if (!used.at(type) && GetExGradeLineValue(line, equip_item) > 0) {
        candidates.at(candidate_count) = line.type;
        ++candidate_count;
      }
    }
    if (candidate_count == 0) {
      break;
    }
    const ExGradeOptionType picked = candidates.at(static_cast<size_t>(
        rng.NextInt(0, static_cast<int32_t>(candidate_count) - 1)));
    used.at(static_cast<size_t>(picked)) = true;
    out.lines.at(out.count) = {.type = picked, .tier = tier};
    ++out.count;
  }
  return out;
}

std::expected<UpgradeOutcome, std::string_view> UseExItemUpgradeItem(
    const wz::ItemTemplate& flame, const UpgradeTarget& target,
    util::Rng& rng) {
  const ExGradeLines old =
      DecodeExGradeOption(target.equip.item.ex_grade_option)
          .value_or(ExGradeLines{});
  const ExGradeLines rolled = RollExGradeLines(flame, target.equip_item, rng);
  UpgradeOutcome out{.result = constants::ItemUpgradeResult::kSuccess,
                     .consume_scroll = true,
                     .equip = target.equip};
  if (!ReplaceExGradeLines(old, rolled, target.equip_item, out.equip.item)) {
    return std::unexpected("flame stats would pass a field's maximum");
  }
  out.equip.item.ex_grade_option = EncodeExGradeOption(rolled);
  return out;
}

}  // namespace lonems::game::item

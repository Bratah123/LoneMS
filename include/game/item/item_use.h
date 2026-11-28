#ifndef LONEMS_GAME_ITEM_ITEM_USE_H_
#define LONEMS_GAME_ITEM_ITEM_USE_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_stat.h"
#include "game/stat/character_temporary_stat.h"

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::wz {
class ItemInfo;
struct ItemReward;
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// Item.wz spec keys that cure a disease, as bits of StatChangeEffect::cures
enum class StatChangeCure : uint8_t {
  kPoison = 1U << 0U,
  kDarkness = 1U << 1U,
  kWeakness = 1U << 2U,
  kCurse = 1U << 3U,
  kSeal = 1U << 4U,
  kDeathMark = 1U << 5U,
};

struct ItemCureStat {
  StatChangeCure cure = StatChangeCure::kPoison;
  stat::CharacterTemporaryStat stat = stat::CharacterTemporaryStat::kPoison;
};

inline constexpr std::array kItemCureStats = {
    ItemCureStat{.cure = StatChangeCure::kPoison,
                 .stat = stat::CharacterTemporaryStat::kPoison},
    ItemCureStat{.cure = StatChangeCure::kDarkness,
                 .stat = stat::CharacterTemporaryStat::kDarkness},
    ItemCureStat{.cure = StatChangeCure::kWeakness,
                 .stat = stat::CharacterTemporaryStat::kWeakness},
    ItemCureStat{.cure = StatChangeCure::kCurse,
                 .stat = stat::CharacterTemporaryStat::kCurse},
    ItemCureStat{.cure = StatChangeCure::kSeal,
                 .stat = stat::CharacterTemporaryStat::kSeal},
    ItemCureStat{.cure = StatChangeCure::kDeathMark,
                 .stat = stat::CharacterTemporaryStat::kDeathMark},
};

// Temporary stats one item sets, above the largest timed item in Item.wz
inline constexpr size_t kMaxItemBuffStats = 16;
// spec/con field ranges one item keeps, above the most any item lists
inline constexpr size_t kMaxItemBuffFieldRanges = 8;

// One stat an item buff sets: n of the entry whose reason is -item id
struct ItemBuffStat {
  stat::CharacterTemporaryStat stat = stat::CharacterTemporaryStat{};
  int32_t value = 0;
};

// spec/con type 0: the fields sMap .. eMap the buff may be used in
struct ItemFieldRange {
  int32_t first = 0;
  int32_t last = 0;
};

// The temporary stats a timed CP 160 item sets (spec time > 0)
struct ItemBuffEffect {
  int32_t duration_ms = 0;
  std::array<ItemBuffStat, kMaxItemBuffStats> stats{};
  size_t count = 0;
  std::array<ItemFieldRange, kMaxItemBuffFieldRanges> field_ranges{};
  size_t field_range_count = 0;
  // spec/defenseAtt: the element letter DefenseAtt n applies to, 0 for none
  uint8_t defense_att = 0;

  [[nodiscard]] std::span<const ItemBuffStat> entries() const {
    return std::span(stats).first(count);
  }
  [[nodiscard]] bool empty() const { return count == 0; }
  // spec/con, which the client never reads: no range allows every field
  [[nodiscard]] bool AllowsField(int32_t field_id) const;
};

// What a CP 160 item does, read from its Item.wz spec
struct StatChangeEffect {
  int32_t hp = 0;
  int32_t mp = 0;
  // Percent of max HP / MP
  int32_t hp_rate = 0;
  int32_t mp_rate = 0;
  uint8_t cures = 0;
  character::NonCombatStatExp trait_exp{};
  ItemBuffEffect buff;
  // A spec key no part of this effect handles yet (exp, imhp, ...)
  bool unsupported = false;
  // The first such key, for the refusal log
  std::string_view unsupported_key;

  [[nodiscard]] bool heals() const {
    return hp > 0 || mp > 0 || hp_rate > 0 || mp_rate > 0;
  }
  [[nodiscard]] bool Cures(const StatChangeCure cure) const {
    return (cures & std::to_underlying(cure)) != 0;
  }
  [[nodiscard]] bool GivesTraitExp() const {
    return std::ranges::any_of(trait_exp,
                               [](const int32_t exp) { return exp > 0; });
  }
  [[nodiscard]] bool Applicable() const {
    return heals() || cures != 0 || GivesTraitExp() || !buff.empty();
  }
  [[nodiscard]] bool Partial() const { return unsupported; }
  // A timed item is applied whole or not at all
  [[nodiscard]] bool RefusedWhole() const {
    return unsupported && buff.duration_ms > 0;
  }
};

struct StatChangeHeal {
  int32_t hp = 0;
  int32_t mp = 0;
};

[[nodiscard]] StatChangeEffect GetStatChangeEffect(
    const wz::ItemTemplate& item);

// A familiar passive's 0286 spec: no time, so its buffs last until reset
[[nodiscard]] StatChangeEffect GetFamiliarPassiveEffect(
    const wz::ItemTemplate& item);

// The HP rate of every user without a potion mastery
inline constexpr int32_t kNormalHealRate = 100;

// The HP and MP the effect restores. hp_rate_percent scales the HP part
[[nodiscard]] StatChangeHeal ResolveHeal(
    const StatChangeEffect& effect, int32_t max_hp, int32_t max_mp,
    int32_t hp_rate_percent = kNormalHealRate);

// The CTS a spec key (indiePad, ...) sets with its own value, else nullopt
[[nodiscard]] std::optional<stat::CharacterTemporaryStat> FindItemBuffStat(
    std::string_view spec_key);

// Startup: how many CP 160 timed items are fully mapped, and the keys left
void LogItemBuffCoverage(const wz::ItemInfo& items);

// get_cashslot_item_type 0x55A1D0 case 553: thousands digit 0 or 2 is type 72
[[nodiscard]] constexpr bool IsRewardBoxCashItem(const int32_t item_id) {
  const int32_t kind = item_id / 1000 % 10;
  return item_id / 10000 == 553 && (kind == 0 || kind == 2);
}

// get_cashslot_item_type 0x55A1D0 case 580 is type 125, a Dress-Up outfit
[[nodiscard]] constexpr bool IsDressUpClotheItem(const int32_t item_id) {
  return item_id / 10000 == 580;
}

// One line picked by prob against the sum of all lines, nullptr for none
[[nodiscard]] const wz::ItemReward* RollItemReward(
    std::span<const wz::ItemReward> rewards, util::Rng& rng);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_USE_H_

#ifndef LONEMS_GAME_CHARACTER_CORE_AURA_CORE_AURA_H_
#define LONEMS_GAME_CHARACTER_CORE_AURA_CORE_AURA_H_

#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

#include "game/character/character_records.h"
#include "util/rng.h"

namespace lonems::game::character {

class CharacterData;

// 0 below level 30, then one rank per 10 levels up to level 120's
[[nodiscard]] int32_t GetCoreAuraLevelRank(int32_t level);
[[nodiscard]] int32_t GetCoreAuraStatCap(int32_t rank);

// A Jett (1214) or a link receiver (80001151): the only ones with an aura
[[nodiscard]] bool HasCoreAuraSkill(const CharacterData& character);
// The worn secondary is Jett's Core
[[nodiscard]] bool IsJettFullCoreWorn(const CharacterData& character);

// A dust's sharedStatCostGrade and levelVariation
struct CoreAuraDust {
  int32_t grade = 0;
  int32_t level_variation = 0;
};

// A solidifier's addTime (s), maxDays and extendLimit
struct CoreAuraSolidifier {
  int64_t add_seconds = 0;
  int32_t max_days = 0;
  bool extend_limit = false;
};

// CP 466 / 467 / 468, one per item group of the bohabManager window
enum class JettCoreRequest : uint8_t { kReconfigure, kSolidify, kRotate };

enum class CoreAuraError : uint8_t {
  kNoAura,
  // StringPool 10112: an extendLimit solidifier on an aura it locked already
  kLocked,
};
[[nodiscard]] std::string_view CoreAuraErrorName(CoreAuraError error);

// Every stat uniform from the grade's floor to the rank's cap, a new period
[[nodiscard]] CoreAura RollCoreAura(const CoreAura& aura, int32_t rank,
                                    int32_t grade, int64_t now_millis,
                                    util::Rng& rng);

// The level rank, a first aura, a rank the level raised, an expired period
[[nodiscard]] std::optional<CoreAura> PlanCoreAuraRefresh(const CoreAura& aura,
                                                          int32_t level,
                                                          bool holder,
                                                          int64_t now_millis,
                                                          util::Rng& rng);

// A dust's reroll: at level 120 with the full Core the rank may move first
[[nodiscard]] std::expected<CoreAura, CoreAuraError> PlanCoreAuraReconfigure(
    const CoreAura& aura, int32_t level, bool full_core,
    const CoreAuraDust& dust, int64_t now_millis, util::Rng& rng);

// The period extended by addTime, never past maxDays from now
[[nodiscard]] std::expected<CoreAura, CoreAuraError> PlanCoreAuraSolidify(
    const CoreAura& aura, const CoreAuraSolidifier& solidifier,
    int64_t now_millis);

// Each stat one place clockwise on PAD, DEX, LUK, MAD, INT, STR
[[nodiscard]] std::expected<CoreAura, CoreAuraError> PlanCoreAuraRotate(
    const CoreAura& aura);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CORE_AURA_CORE_AURA_H_

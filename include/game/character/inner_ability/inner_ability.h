#ifndef LONEMS_GAME_CHARACTER_INNER_ABILITY_INNER_ABILITY_H_
#define LONEMS_GAME_CHARACTER_INNER_ABILITY_INNER_ABILITY_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/character/character_records.h"
#include "util/rng.h"

namespace lonems::game::character {

// GW_CharacterPotentialSkill nGrade
enum class CharacterPotentialGrade : uint8_t {
  kRare = 0,
  kEpic = 1,
  kUnique = 2,
  kLegendary = 3,
};

// UpdatePassiveSkillData 0x152C360 applies keys 1 to 3, the senders refuse 4
inline constexpr size_t kMaxCharacterPotentialLines = 3;
inline constexpr uint8_t kFirstCharacterPotentialPos = 1;

// What reconfigures the lines, each with its own grade rules
enum class CharacterPotentialReset : uint8_t {
  kHonor,
  kAbilityCirculator,
  kMiracleCirculator,
};

// The lines after a reset or an unlock, in key order
struct CharacterPotentialLines {
  std::array<CharacterPotentialSkill, kMaxCharacterPotentialLines> values{};
  size_t count = 0;

  [[nodiscard]] std::span<const CharacterPotentialSkill> view() const {
    return std::span(values).first(count);
  }
};

// CWvsContext::GetCharacterPotentialGrade 0x165D3D0, nullopt for its -1
[[nodiscard]] std::optional<uint8_t> GetCharacterPotentialGrade(
    std::span<const CharacterPotentialSkill> lines);

// is_circulator_item 0x6DA6D0 for the Use tab: id / 1000 == 2702
[[nodiscard]] constexpr bool IsAbilityCirculatorItem(const int32_t item_id) {
  return item_id / 1000 == 2702;
}

// get_cashslot_item_type 0x55A1D0 type 126: 5062800 and 5062801
[[nodiscard]] constexpr bool IsMiracleCirculatorItem(const int32_t item_id) {
  return item_id == 5062800 || item_id == 5062801;
}

// Rerolls every line whose key is not locked. Keeps the grade if rank_locked
[[nodiscard]] CharacterPotentialLines RollCharacterPotentialReset(
    std::span<const CharacterPotentialSkill> lines,
    CharacterPotentialReset reset, bool rank_locked,
    std::span<const int32_t> locked_positions, util::Rng& rng);

// The line an unlock adds after the others, nullopt when all 3 are open
[[nodiscard]] std::optional<CharacterPotentialSkill>
RollNewCharacterPotentialLine(std::span<const CharacterPotentialSkill> lines,
                              util::Rng& rng);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_INNER_ABILITY_INNER_ABILITY_H_

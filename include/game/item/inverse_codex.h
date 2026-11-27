#ifndef LONEMS_GAME_ITEM_INVERSE_CODEX_H_
#define LONEMS_GAME_ITEM_INVERSE_CODEX_H_

#include <cstdint>
#include <optional>
#include <utility>

#include "game/item/body_part.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::item {

// Hirrel levels only the Codex worn in the pocket slot, Character.wz islot Po
inline constexpr auto kInverseCodexPosition =
    static_cast<int16_t>(-std::to_underlying(BodyPart::kPocket));

struct InverseCodexQuote {
  int32_t level = 0;
  int32_t max_level = 0;
  // Anti-magic Stones to leave level, 0 at the last level
  int32_t cost = 0;
};

// nullopt for a level the Codex's info/level rows do not hold
[[nodiscard]] std::optional<InverseCodexQuote> QuoteInverseCodex(int32_t level);
// The Codex at kInverseCodexPosition, a level 0 copy quoted as InitGrowth's
[[nodiscard]] std::optional<InverseCodexQuote> QuoteWornInverseCodex(
    const character::CharacterData& character);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_INVERSE_CODEX_H_

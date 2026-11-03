#ifndef LONEMS_GAME_SKILL_EXPLORER_PIRATE_PIRATE_H_
#define LONEMS_GAME_SKILL_EXPLORER_PIRATE_PIRATE_H_

#include <cstdint>

#include "game/field/field.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// One die, or two when second is above 0 (Double Down)
struct DiceRoll {
  int32_t first = 0;
  int32_t second = 0;
};

// A face 1-6, or 4-6 when the enhance prop roll passes
[[nodiscard]] int32_t RollDiceFace(const field::Field& field,
                                   int32_t enhance_prop);

// Dice with its DiceInfo, then each face as UserEffect type 5 to all
void CastDice(user::User& user, const wz::SkillEntry& skill, int32_t level,
              const DiceRoll& roll);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_PIRATE_PIRATE_H_

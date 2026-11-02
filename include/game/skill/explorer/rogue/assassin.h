#ifndef LONEMS_GAME_SKILL_EXPLORER_ROGUE_ASSASSIN_H_
#define LONEMS_GAME_SKILL_EXPLORER_ROGUE_ASSASSIN_H_

#include <cstdint>

#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// Marked targets send their stars as atom attacks, unmarked ones roll a mark
void ApplyAssassinMark(user::User& user, const wz::SkillEntry& mark,
                       int32_t level, SkillId atom_skill, int32_t inc,
                       const SkillEventData::AttackResolved& attack);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_ROGUE_ASSASSIN_H_

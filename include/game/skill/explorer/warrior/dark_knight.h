#ifndef LONEMS_GAME_SKILL_EXPLORER_WARRIOR_DARK_KNIGHT_H_
#define LONEMS_GAME_SKILL_EXPLORER_WARRIOR_DARK_KNIGHT_H_

#include <cstdint>

#include "game/skill/skill_event.h"
#include "game/stat/temporary_stat.h"

namespace lonems::game::skill {

// CWvsContext+28756 from CheckReincarnation 0x16D56E0, 0 with the passive off
[[nodiscard]] int32_t GetReincarnationDamage(const SkillValues& values);
// CWvsContext+28760, the pddR CheckReincarnation keeps beside the damage
[[nodiscard]] int32_t GetReincarnationPddR(const SkillValues& values);

// CUser::IsReincarnation 0x1410050: the Final Pact invincibility is running
[[nodiscard]] bool IsReincarnation(const stat::TemporaryStats& temporary);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WARRIOR_DARK_KNIGHT_H_

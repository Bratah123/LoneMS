#ifndef LONEMS_GAME_SKILL_CYGNUS_NIGHT_WALKER_NIGHT_WALKER_H_
#define LONEMS_GAME_SKILL_CYGNUS_NIGHT_WALKER_NIGHT_WALKER_H_

#include <array>
#include <cstddef>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

inline constexpr int32_t kShadowBatSkill =
    SkillIdValue(SkillId::kNightWalkerShadowBat);
inline constexpr int32_t kShadowBatAtomSkill =
    SkillIdValue(SkillId::kUnknownNightWalkerSkill29);
inline constexpr int32_t kDarkElementalSkill =
    SkillIdValue(SkillId::kNightWalkerDarkElemental);
inline constexpr int32_t kDominionSkill =
    SkillIdValue(SkillId::kNightWalker4Dominion);
inline constexpr int32_t kDarknessAscendingSkill =
    SkillIdValue(SkillId::kNightWalker3DarknessAscending);

// GetSummonedCount 0x1416C90 and TryDoingDominion 0x1497370 sum each y
inline constexpr std::array<SkillId, 4> kShadowBatCapSkills = {
    SkillId::kNightWalkerShadowBat,
    SkillId::kNightWalker2BatAffinity,
    SkillId::kNightWalker3BatAffinityIi,
    SkillId::kNightWalker4BatAffinityIii,
};

// How early a request may come on the client's IsOverTime intervals
inline constexpr int64_t kNightWalkerIntervalSlackMs = 100;

// The bats the client counts before it summons one more
[[nodiscard]] int32_t GetShadowBatCap(const user::User& user);
[[nodiscard]] size_t CountShadowBats(const user::User& user);
// One bat at the user while below the cap. False when none came
bool SummonShadowBat(user::User& user);
// GetAbnormalityStateResistantTotal 0xD0B070: n x 14120051 x, at most 100
[[nodiscard]] int32_t GetVitalitySiphonAsrR(const user::User& user);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_CYGNUS_NIGHT_WALKER_NIGHT_WALKER_H_

#ifndef LONEMS_GAME_SKILL_NOVA_A_BURSTER_A_BURSTER_H_
#define LONEMS_GAME_SKILL_NOVA_A_BURSTER_A_BURSTER_H_

#include <array>
#include <cstdint>
#include <span>

#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The skills sub_15304B0 passes for job 65xx, one off-mask bit each in order
inline constexpr auto kOnOffSkills = std::to_array<SkillId>({
    SkillId::kABurster1StarBubble,
    SkillId::kABurster2LovelySting,
    SkillId::kABurster3SoulSeeker1100,
    SkillId::kABurster3ShiningStarBurst,
    SkillId::kABurster4CelestialRoar,
    SkillId::kABurster4Trinity,
});

// is_onoff_skill sub_15304B0: job 6001 or 65xx, skill / 100 % 10 == 1
[[nodiscard]] bool IsOnOffSkill(int32_t job, int32_t skill_id);
// IsOffStateSkill 0x1668180 on the server's copy of CWvsContext+30420
[[nodiscard]] bool IsOffStateSkill(const user::User& user, int32_t skill_id);

// One recharge roll for an accepted cast of skill_id that hit something
void RollSoulRecharge(user::User& user, int32_t skill_id);
// Clears the off mask and failures, then LP 259 with the recharge effect
void ResetOnState(user::User& user);
// CP 410 from SendSetOffPacketForTrinity 0x1493600
void OnRequestSetOffTrinity(user::User& user);

// LP 411 type 3: that many Soul Seeker orbs over the mobs, a permit each
void IssueSoulSeekerOrbs(user::User& user, int32_t orb_skill_id, int32_t orbs,
                         std::span<const uint32_t> mobs);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_NOVA_A_BURSTER_A_BURSTER_H_

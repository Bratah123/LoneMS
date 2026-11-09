#ifndef LONEMS_GAME_SKILL_CYGNUS_SOUL_FIGHTER_SOUL_FIGHTER_H_
#define LONEMS_GAME_SKILL_CYGNUS_SOUL_FIGHTER_SOUL_FIGHTER_H_

#include <cstddef>
#include <cstdint>
#include <span>

#include "game/skill/skill.h"
#include "game/stat/temporary_stat.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// CAvatar::SetPose 0x560530 a3: 0 plays action 6 for 120 ms, 1 is silent
enum class PoseChange : uint8_t {
  kWithAction = 0,
  kSilent = 1,
};

// GlimmeringTime n, which TryDoingMeleeAttack 0x14E2F0D tests for nonzero
inline constexpr int32_t kGlimmeringTimeActive = 1;
// The most entries one stance or one Equinox half sets
inline constexpr size_t kMaxStanceStats = 3;

// is_soulmaster_job 0x4A1060: 1100, 1110, 1111 and 1112
[[nodiscard]] bool IsSoulFighterJob(int32_t job);
// PoseType n while it is held, kNone otherwise
[[nodiscard]] Pose GetHeldPose(const user::User& user);
[[nodiscard]] bool IsEquinoxActive(const user::User& user);
[[nodiscard]] Pose GetOtherPose(Pose pose);

// A pose's stance stats under reason, Master of the Sword's once learned
[[nodiscard]] size_t MakeStanceStats(
    const user::User& user, Pose pose, int32_t reason,
    std::span<stat::TemporaryStatEntry, kMaxStanceStats> entries,
    stat::TemporaryStatClock::time_point now);

// Ends the other stance, then the pose's PoseType and stats in one LP 45
void ApplyStance(user::User& user, Pose pose, PoseChange change);
// PoseType alone, r the pose's stance skill, as an Equinox switch or flip
void SetPoseOnly(user::User& user, Pose pose, PoseChange change);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_CYGNUS_SOUL_FIGHTER_SOUL_FIGHTER_H_

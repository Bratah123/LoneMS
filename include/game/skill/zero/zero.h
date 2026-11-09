#ifndef LONEMS_GAME_SKILL_ZERO_ZERO_H_
#define LONEMS_GAME_SKILL_ZERO_ZERO_H_

#include <cstddef>
#include <cstdint>
#include <span>

#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::game::combat {
struct AttackTargetResult;
}  // namespace lonems::game::combat

namespace lonems::game::skill {

inline constexpr int32_t kDualCombat =
    SkillIdValue(SkillId::kZeroJrDualCombat1270);

// SkillValues of Dual Combat 100001270
inline constexpr size_t kZeroLastTagValue = 0;
inline constexpr size_t kZeroTimeForceTickValue = 1;
inline constexpr size_t kZeroTimeForceCarryValue = 2;
// SkillValues of Dual Combat 100000282
inline constexpr size_t kZeroSubHpRegenTickValue = 0;
inline constexpr size_t kZeroLastAssistSentValue = 1;
// The LP 683s whose effect CP 390 may still relay to the field
inline constexpr size_t kZeroAffectedSplitValue = 2;
// SkillValues of Moon Strike 101001200: the follow-ups a parent hit paid for
inline constexpr size_t kZeroFollowUpValue = 0;
inline constexpr size_t kZeroFollowUpDeadlineValue = 1;
inline constexpr size_t kZeroTwisterValue = 2;

// is_zero_skill 0xC6D5E0: the skill's root is a Zero job
[[nodiscard]] bool IsZeroSkill(int32_t skill_id);
// is_zero_alpha_skill 0xC6D630
[[nodiscard]] bool IsZeroAlphaSkill(int32_t skill_id);
// is_zero_beta_skill 0xC6D6A0
[[nodiscard]] bool IsZeroBetaSkill(int32_t skill_id);
// is_match_skill 0xC6D710: whether a skill counts in this Zero form
[[nodiscard]] bool IsZeroMatchSkill(bool beta, int32_t skill_id);

[[nodiscard]] bool IsZeroUser(const user::User& user);
[[nodiscard]] bool IsHitTarget(const field::Field& field,
                               const combat::AttackTargetResult& target);

// ZeroInfo bIsBeta: Beta is the main form
[[nodiscard]] bool IsZeroBetaMain(const user::User& user);
// is_match_skill 0xC6D710 for the main form of a Zero job
[[nodiscard]] bool IsZeroMainFormSkill(const user::User& user,
                                       int32_t skill_id);
// OnZeroCombatRecovery 0x15391B0: LP 683, then TF on Alpha, main or sub
void RecoverZeroTimeForce(user::User& user, int32_t level, int32_t amount);
// BroadcastAffectedEffectToSplit 0x149BF40, CP 390 after an LP 683
void RelayZeroAffectedEffect(user::User& user, int32_t skill_id, int32_t level);
// CUserLocal::IsTagPossible 0x1530A40 as CheckConsumeForActiveSkill reads it
[[nodiscard]] bool IsZeroTagFreeSkill(const user::User& user, int32_t skill_id);

// The tag on the server alone, LP 192 and LP 44 for the client. False if none
bool SwapZeroForm(user::User& user);

// The Beta look, LP 192 0x8 / 0x10 / 0x20. False for an invalid look
bool SetZeroSubLook(user::User& user, uint8_t skin, int32_t hair, int32_t face);

// A Skill.wz 10000 skill with lock 1: taught at its max once req/level is met
struct ZeroLockedSkill {
  int32_t skill_id = 0;
  int32_t req_level = 0;
  int32_t level = 0;
};
// Built from Skill.wz on the first call
[[nodiscard]] std::span<const ZeroLockedSkill> GetZeroLockedSkills();

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_ZERO_ZERO_H_

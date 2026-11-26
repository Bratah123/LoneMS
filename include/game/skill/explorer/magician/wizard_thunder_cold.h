#ifndef LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_WIZARD_THUNDER_COLD_H_
#define LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_WIZARD_THUNDER_COLD_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/skill/skill_id.h"
#include "wz/skill_info.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The Ice / Lightning ids of MDamageForPvM's ice block reasons
inline constexpr std::array kIceStackSkills = {
    SkillId::kWizardThunderColdColdBeam,
    SkillId::kWizardThunderColdChillingStep,
    SkillId::kMageThunderColdIceStrike,
    SkillId::kMageThunderColdGlacierChain,
    SkillId::kArchmageThunderColdBlizzard14,
    SkillId::kArchmageThunderColdBlizzard1007,
    SkillId::kArchmageThunderColdFrozenOrb,
};

// How long a Chilling Step teleport waits for the move path that lands it
inline constexpr std::chrono::milliseconds kChillingStepLandingWait{1000};
// Chilling Step tiles one user keeps, a new one removes the oldest
inline constexpr size_t kMaxChillingStepAreas = 6;
// Each Freezing Breath guard lasts this long, so it lapses after a release
inline constexpr std::chrono::milliseconds kFreezingBreathGuardTime{1000};
// The guard is renewed once less than this of it is left
inline constexpr std::chrono::milliseconds kFreezingBreathGuardRenew =
    constants::kFreezingBreathTickInterval * 2;
// How far outside the breath's rect a listed mob may stand
inline constexpr int32_t kFreezingBreathRectSlack = 100;
// A hold may tick this long past the skill's time before it is ended
inline constexpr std::chrono::milliseconds kFreezingBreathHoldSlack{500};
// A freeze on a boss lasts this fraction of its time
inline constexpr int32_t kBossFreezeDivisor = 2;
// How far past the chain range a Chain Lightning target may lie
inline constexpr int32_t kChainLightningRangeSlack = 100;
// How often an aura caster's members and a member's caster are checked
inline constexpr std::chrono::milliseconds kIceAuraSyncInterval{1000};

[[nodiscard]] bool IsIceStackSkill(int32_t skill_id);

// IceAura n with bIceAura set: the user's own aura, never a member copy
[[nodiscard]] bool IsIceAuraCaster(const user::User& user);

// One more stack: Speed n max(v, s x count), extra 0 the count, none on I1
bool AddIceStack(field::Field& field, uint32_t mob_id, int32_t skill_id,
                 const wz::SkillLevelData& data,
                 std::chrono::steady_clock::time_point now);

// AddIceStack on every live target the attack damaged
void AddIceStacks(const user::User& user, int32_t skill_id,
                  const wz::SkillLevelData& data,
                  const combat::AttackResult& result);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_WIZARD_THUNDER_COLD_H_

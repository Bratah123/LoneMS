#ifndef LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_MAGICIAN_H_
#define LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_MAGICIAN_H_

#include <array>
#include <chrono>
#include <cstdint>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/stat/character_temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// Arcane Aim's text: a stack needs this many hits in a row first
inline constexpr int32_t kArcaneAimHitsBeforeStack = 3;
// Arcane Aim has no time: stacks and the hit chain last this long unfed
inline constexpr std::chrono::seconds kArcaneAimStackTime{5};

// The diseases Elemental Adaptation and Divine Protection call critical
inline constexpr std::array kCriticalMobDiseases = {
    stat::CharacterTemporaryStat::kStun,
    stat::CharacterTemporaryStat::kSeal,
    stat::CharacterTemporaryStat::kDarkness,
    stat::CharacterTemporaryStat::kWeakness,
    stat::CharacterTemporaryStat::kCurse,
    stat::CharacterTemporaryStat::kPoison,
    stat::CharacterTemporaryStat::kAttract,
    stat::CharacterTemporaryStat::kReverseInput,
    stat::CharacterTemporaryStat::kStopMotion,
    stat::CharacterTemporaryStat::kFear,
    stat::CharacterTemporaryStat::kFrozen,
};

void ApplyMagicGuard(user::User& user, const wz::SkillEntry& skill,
                     int32_t level);
void ApplyMagicBooster(user::User& user, const wz::SkillEntry& skill,
                       int32_t level);
// MDamageForPvM 0xD34740 lowers the element rate by ElementalReset n percent
void ApplyElementalDecrease(user::User& user, const wz::SkillEntry& skill,
                            int32_t level);
// CheckConsumeForActiveSkill 0x14C1210 adds n to a teleport's MP cost
void ApplyTeleportMastery(user::User& user, const wz::SkillEntry& skill,
                          int32_t level);

// Opens Teleport Mastery's window while one is on, then runs kTeleported
void OpenTeleportWindow(user::User& user, int32_t teleport_skill_id);
// A window no Teleport Mastery hit took frees its SkillValues slot
void ExpireTeleportWindow(user::User& user, int32_t teleport_skill_id);
// One CP 108 per window, within the rect's mobCount plus extra_targets
[[nodiscard]] combat::AttackGate GateTeleportMastery(
    user::User& user, const combat::AttackRequest& request,
    const wz::SkillLevelData& data, std::chrono::steady_clock::time_point now,
    int32_t teleport_skill_id, int32_t extra_targets);
// The String.wz text: a subProp roll stuns a normal target for time s
void StunTeleportMasteryTargets(const user::User& user,
                                const combat::AttackRequest& request,
                                const wz::SkillLevelData& data,
                                const combat::AttackResult& result);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_MAGICIAN_H_

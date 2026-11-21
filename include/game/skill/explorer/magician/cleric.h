#ifndef LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_CLERIC_H_
#define LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_CLERIC_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field_state.h"
#include "game/skill/skill_handler.h"
#include "game/stat/temporary_stat.h"
#include "world/party/party.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// A Heal or Angel Ray CP 107 is free only this soon after its CP 229
inline constexpr std::chrono::milliseconds kHealAttackWindow{1000};
// A 2321055 CP 229 counts only this soon after an accepted 2321052 attack
inline constexpr std::chrono::milliseconds kHeavensDoorBlessWindow{1000};
// How far a listed Heal or Dispel mob may lie outside the skill's rect
inline constexpr int32_t kSkillTargetMobSlack =
    constants::kPartySkillRangeSlackX;
// The HP a user Heaven's Door saves from a lethal hit keeps
inline constexpr int32_t kHeavensDoorSavedHp = 1;
// The SkillValues slot a CP 229 fills for the attack it already paid
inline constexpr size_t kAttackPermitValue = 0;

// FindParty 0x1531470 rect offsets for a caster facing left
struct PartySkillRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
};

using PartySkillTargets =
    std::span<user::User*, world::party::kMaxPartyMembers>;

// The bits' members in the rect plus slack, checked as ApplyPartySkill does
size_t FindPartySkillTargets(const user::User& caster, int32_t skill_id,
                             const PartySkillRect& rect, uint8_t bits,
                             PartySkillTargets out);
// The same with the level's lt / rb, none when it has no rect
size_t FindPartySkillTargets(const user::User& caster,
                             const wz::SkillEntry& skill, int32_t level,
                             uint8_t bits, PartySkillTargets out);
// Each target gets the stats and its SkillAffected effect
void ShareTemporaryStats(const user::User& caster, const wz::SkillEntry& skill,
                         int32_t level, std::span<user::User* const> targets,
                         std::span<const stat::TemporaryStatEntry> stats);

struct PartyBuff {
  // What the caster and every member get
  std::span<const stat::TemporaryStatEntry> shared;
  // What only the caster gets
  std::span<const stat::TemporaryStatEntry> caster_only;
};
// False keeps the target out of the buff
using PartyBuffFilter = bool (*)(const user::User& target);
// Runs on each target after it got the buff
using PartyBuffApplied = void (*)(user::User& target,
                                  const wz::SkillEntry& skill, int32_t level);

// Every caster entry is caster_only, so ApplyPartySkill copies none of them
size_t ApplyPartyBuff(user::User& caster, const wz::SkillEntry& skill,
                      int32_t level, uint8_t bits, const PartyBuff& buff,
                      PartyBuffFilter accept, PartyBuffApplied applied);

// Blessed Ensemble n for the members a party buff reached, for its time
void UpdateBlessedEnsemble(user::User& caster, size_t members,
                           int32_t duration_ms);
// The same, counting the members a generic party buff's bits reach
void UpdateBlessedEnsemble(user::User& caster, const wz::SkillEntry& skill,
                           int32_t level, uint8_t bits);

void GrantAttackPermit(user::User& user, int32_t skill_id,
                       std::chrono::steady_clock::time_point now);
// kAllowFree once per grant inside the window, else kRefuse
[[nodiscard]] combat::AttackGate TakeAttackPermit(
    user::User& user, int32_t skill_id,
    std::chrono::steady_clock::time_point now,
    std::chrono::milliseconds window);

// CP 147 (CUserLocal::HandleUpKeyDown 0x14DA2A0)
struct HolidomRequest {
  uint8_t field_key = 0;
  uint32_t area_id = 0;
  int32_t skill_id = 0;
  field::FieldPoint point;
};

// One Holy Fountain use. Nothing answers it
void OnUserCreateHolidom(user::User& user, const HolidomRequest& request,
                         std::chrono::steady_clock::time_point now);

void HealPercentOfMax(user::User& user, int64_t percent);

// Dispel's text: each listed mob in the rect loses its buffs on a prop roll
void DispelMobs(const user::User& user, const wz::SkillEntry& skill,
                int32_t level, const SkillTargetMobs& mobs);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_CLERIC_H_

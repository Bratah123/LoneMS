#include <chrono>
#include <cstdint>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/jett_constants.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// CAddAttackAfterSkill's one slot (CUserLocal+54588), kept for every Jett chain
constexpr int32_t kJettChainKey = SkillIdValue(SkillId::kJettStarlineOne);

void OpenJettFollowUp(user::User& user, const combat::AttackRequest& request) {
  combat::OpenAddAttackFollowUps(user, kJettChainKey, request.skill_id,
                                 constants::kJettFollowUpWindow);
}

// A hotkey cast of the same id sends add_attack_proc 0 and pays
[[nodiscard]] combat::AttackGate TakeJettFollowUp(
    user::User& user, const combat::AttackRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (request.add_attack_proc != 0 &&
      combat::TakeAddAttackFollowUp(user, kJettChainKey, request.skill_id,
                                    now)) {
    return combat::AttackGate{.result = combat::AttackGateResult::kAllowFree,
                              .reason = {}};
  }
  return combat::AttackGate{};
}

}  // namespace

LONEMS_ATTACK_GATE(SkillId::kJettStarlineOne) {
  return TakeJettFollowUp(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kJett2StarlineTwo) {
  return TakeJettFollowUp(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kJett3StarlineThree) {
  return TakeJettFollowUp(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kJett4StarlineFour) {
  return TakeJettFollowUp(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kUnknownJett3Skill23) {
  return TakeJettFollowUp(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kUnknownJett3Skill24) {
  return TakeJettFollowUp(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kUnknownJett3Skill25) {
  return TakeJettFollowUp(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kUnknownJett3Skill26) {
  return TakeJettFollowUp(user, request, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kJettStarlineOne) {
  OpenJettFollowUp(user, request);
}
LONEMS_ATTACK_HANDLER(SkillId::kJettVortexJump) {
  OpenJettFollowUp(user, request);
}
LONEMS_ATTACK_HANDLER(SkillId::kJettTutorialSkill1012) {
  OpenJettFollowUp(user, request);
}
// Its String.wz text names hcProp and hcTime as the stun
LONEMS_ATTACK_HANDLER(SkillId::kJett2StarlineTwo) {
  StunHitMobsOnHcProp(user, result, request.skill_id, skill);
  OpenJettFollowUp(user, request);
}
LONEMS_ATTACK_HANDLER(SkillId::kJett2StellarImpact) {
  OpenJettFollowUp(user, request);
}
LONEMS_ATTACK_HANDLER(SkillId::kJett3StarlineThree) {
  OpenJettFollowUp(user, request);
}
LONEMS_ATTACK_HANDLER(SkillId::kJett3SpacialShift) {
  OpenJettFollowUp(user, request);
}
LONEMS_ATTACK_HANDLER(SkillId::kUnknownJett3Skill23) {
  OpenJettFollowUp(user, request);
}
LONEMS_ATTACK_HANDLER(SkillId::kUnknownJett3Skill26) {
  OpenJettFollowUp(user, request);
}

}  // namespace lonems::game::skill

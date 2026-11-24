#include <chrono>
#include <cstdint>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// Ether Pulse's CP 105 follows its CP 229 by about 480 ms
constexpr std::chrono::milliseconds kEtherPulseAttackWindow{1000};

void StunEtherPulseTargets(user::User& user,
                           const combat::AttackRequest& request,
                           const wz::SkillLevelData&,
                           const combat::AttackResult& result) {
  const int32_t source =
      request.skill_id == SkillIdValue(SkillId::kUnknownKannaSkill1007)
          ? SkillIdValue(SkillId::kKannaEtherPulse)
          : request.skill_id;
  const stat::LearnedSkill pulse = user.skills().GetLearnedSkill(source);
  if (!pulse.learned() || user.dead()) {
    return;
  }
  const wz::SkillLevelData data = pulse.data();
  StunHitMobs(user, result, source, data.prop(), data.time());
}

// CUserLocal::TryRegisterTeleport 0x14D3C41
void CastEtherPulse(user::User& user, const wz::SkillEntry& skill, int32_t,
                    const SkillUseRequest&) {
  GrantAttackPermit(user, skill.skill_id(), std::chrono::steady_clock::now());
}

// CUserLocal::TryDoingMeleeAttack 0x14E223A
combat::AttackGate CheckEtherPulseAttack(
    user::User& user, const combat::AttackRequest& request,
    const wz::SkillLevelData&,
    const std::chrono::steady_clock::time_point now) {
  if (request.type != combat::AttackType::kMelee ||
      request.skill_id == SkillIdValue(SkillId::kCommon2SoulBomb)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "only directional Ether Pulse produces a melee attack"};
  }
  return TakeAttackPermit(user, request.skill_id, now, kEtherPulseAttackWindow);
}

[[maybe_unused]] const bool kEtherPulseRegistered = [] {
  for (const SkillId pulse :
       {SkillId::kKannaEtherPulse, SkillId::kCommon2EtherPulse}) {
    const int32_t id = SkillIdValue(pulse);
    RegisterSkillHandler(id, &CastEtherPulse);
    combat::RegisterAttackGate(id, &CheckEtherPulseAttack);
    combat::RegisterAttackHandler(id, &StunEtherPulseTargets);
  }
  combat::RegisterAttackGate(SkillIdValue(SkillId::kCommon2SoulBomb),
                             &CheckEtherPulseAttack);
  combat::RegisterAttackHandler(SkillIdValue(SkillId::kUnknownKannaSkill1007),
                                &StunEtherPulseTargets);
  return true;
}();

}  // namespace

}  // namespace lonems::game::skill

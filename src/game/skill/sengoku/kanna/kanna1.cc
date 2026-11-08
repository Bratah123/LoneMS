#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// Ether Pulse's CP 105 follows its CP 229 by about 480 ms
constexpr std::chrono::milliseconds kEtherPulseAttackWindow{1000};

// Its text: a prop % stun for time s on what the teleport passes through
void StunEtherPulseTargets(const user::User& user,
                           const combat::AttackResult& result) {
  const stat::LearnedSkill pulse =
      user.GetLearnedSkill(SkillIdValue(SkillId::kKannaEtherPulse));
  if (!pulse.learned() || user.dead()) {
    return;
  }
  const wz::SkillLevelData data = pulse.data();
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = SkillIdValue(SkillId::kKannaEtherPulse),
      .expire = field::FieldClock::now() + std::chrono::seconds(data.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), data.prop(), false);
}

}  // namespace

// TryRegisterTeleport 0x14D3C41: the cast pays, the move rides the next CP 100
LONEMS_SKILL_HANDLER(SkillId::kKannaEtherPulse) {
  GrantAttackPermit(user, skill.skill_id(), std::chrono::steady_clock::now());
}

// 0x14D43C9 with no direction key: a random foothold and no attack after
LONEMS_SKILL_HANDLER(SkillId::kUnknownKannaSkill1007) {}

// TryDoingMeleeAttack 0x14E223A hits along the teleport the CP 229 paid for
LONEMS_ATTACK_GATE(SkillId::kKannaEtherPulse) {
  return TakeAttackPermit(user, request.skill_id, now, kEtherPulseAttackWindow);
}

LONEMS_ATTACK_HANDLER(SkillId::kKannaEtherPulse) {
  StunEtherPulseTargets(user, result);
}

LONEMS_ATTACK_HANDLER(SkillId::kUnknownKannaSkill1007) {
  StunEtherPulseTargets(user, result);
}

}  // namespace lonems::game::skill

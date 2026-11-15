#include <chrono>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/heroes/shade/shade.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_ATTACK_HANDLER(SkillId::kHidden2GroundPound) {
  OpenShadeChain(user, request.skill_id);
}

// 25100001's type 1 addAttack loops back for free, a fresh press pays
LONEMS_ATTACK_GATE(SkillId::kHidden2GroundPound) {
  const combat::AttackGate looped = TakeShadeChain(user, request.skill_id, now);
  if (looped.result == combat::AttackGateResult::kAllowFree) {
    return looped;
  }
  return combat::AttackGate{.result = combat::AttackGateResult::kAllow,
                            .reason = {}};
}

LONEMS_ATTACK_GATE(SkillId::kHidden2GroundPound2ndHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kHidden2GroundPound2ndHit) {
  OpenShadeChain(user, request.skill_id);
}

// The finalAttack of both hits: x is the Speed n, even on a target it missed
LONEMS_ATTACK_HANDLER(SkillId::kHidden2GroundPoundShockwave) {
  field::Field* field = user.field();
  if (field == nullptr || skill.time() <= 0 || skill.x() >= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry slow{
      .stat = mob::MobStatFlag::kSpeed,
      .value = skill.x(),
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(skill.time())};
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead() ||
        !RollSkillProp(*field, skill.prop())) {
      continue;
    }
    if (const mob::MobTemporaryStatEntry* held =
            mob->GetTemporaryStat(mob::MobStatFlag::kSpeed);
        held != nullptr && held->reason != request.skill_id) {
      continue;
    }
    std::ignore =
        field->SetMobTemporaryStat(target.mob_id, std::span(&slow, 1), now);
  }
}

}  // namespace lonems::game::skill

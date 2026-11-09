#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// Its text: the blind is half as strong on bosses, which the time carries
constexpr int64_t kBossVenomBlindDivisor = 2;

}  // namespace

LONEMS_SKILL_EVENT(SkillId::kDual3Venom, SkillEvent::kAttackResolved) {
  ApplyVenom(user, skill, level, SkillId::kDual5ToxicVenom,
             event.attack_resolved);
}

// Its text: blinds on prop for time, mes darkness. MobStat Blind n is x
LONEMS_ATTACK_HANDLER(SkillId::kDual3Flashbang) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const std::chrono::milliseconds time = std::chrono::seconds(skill.time());
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        !RollSkillProp(*field, skill.prop())) {
      continue;
    }
    const mob::MobTemporaryStatEntry blind{
        .stat = mob::MobStatFlag::kBlind,
        .value = skill.x(),
        .reason = request.skill_id,
        .expire =
            now + (mob->IsBossMob() ? time / kBossVenomBlindDivisor : time)};
    std::ignore =
        field->SetMobTemporaryStat(target.mob_id, std::span(&blind, 1), now);
  }
}

// Its text: stuns on prop for time, mes stun. Not bosses
LONEMS_ATTACK_HANDLER(SkillId::kDual3FlyingAssaulter) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

}  // namespace lonems::game::skill

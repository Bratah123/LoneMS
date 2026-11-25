#include <cstdint>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/wizard_thunder_cold.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// CMob::OnSpecialEffectBySkill 0xAD56F0 u16, the special UOL's start delay
constexpr uint16_t kStormMagicEffectDelay = 0;

// A skill magic attack, or a Frozen Orb pass whose hits come as CP 105
[[nodiscard]] bool IsStormMagicAttack(const combat::AttackRequest& request) {
  return request.skill_id != 0 && (request.type == combat::AttackType::kMagic ||
                                   combat::IsRushBombSkill(request.skill_id));
}

}  // namespace

LONEMS_ATTACK_HANDLER(SkillId::kMageThunderColdIceStrike) {
  AddIceStacks(user, request.skill_id, skill, result);
}

// The client pulls each damaged target in front of the user itself
LONEMS_ATTACK_HANDLER(SkillId::kMageThunderColdGlacierChain) {
  AddIceStacks(user, request.skill_id, skill, result);
}

// Its text: a normal mob left below x percent HP dies on a y percent roll
LONEMS_SKILL_EVENT(SkillId::kMageThunderColdStormMagic,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& resolved = event.attack_resolved;
  field::Field* field = user.field();
  if (level <= 0 || resolved.result == nullptr || resolved.request == nullptr ||
      field == nullptr || user.dead() ||
      !IsStormMagicAttack(*resolved.request)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.x() <= 0 || data.y() <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target :
       resolved.result->target_list()) {
    if (user.field() != field || user.dead()) {
      return;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        mob->IsBossMob() ||
        mob->hp() * util::kPercent >= mob->max_hp() * data.x() ||
        !RollSkillProp(*field, data.y())) {
      continue;
    }
    field->user_pool().Broadcast(
        net::packets::mob_pool::MobSpecialEffectBySkill(
            target.mob_id, skill.skill_id(), user.character_id(),
            kStormMagicEffectDelay),
        nullptr);
    std::ignore = field->KillMob(user, target.mob_id, now);
  }
}

}  // namespace lonems::game::skill

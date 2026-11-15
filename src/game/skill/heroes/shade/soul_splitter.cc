#include <chrono>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/mob/seperate_soul.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_ATTACK_HANDLER(SkillId::kHidden4SoulSplitter) {
  field::Field* field = user.field();
  if (field == nullptr || skill.time() <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::SeperateSoulSplit split{
      .owner = user.character_id(),
      .skill_id = request.skill_id,
      .intake_cut = skill.x(),
      .exp_bonus_r = skill.y(),
      .end = now + std::chrono::seconds(skill.time())};
  // AddDamSkill branch 0xD33718: this reason adds n to every skill's damage
  const mob::MobTemporaryStatEntry amplify{
      .stat = mob::MobStatFlag::kAddDamSkill,
      .value = skill.z(),
      .reason = request.skill_id,
      .expire = split.end};
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        mob::IsSeperateSoulDummy(*mob) || mob::IsSeperateSoulOriginal(*mob)) {
      continue;
    }
    if (!mob::CanSeperateSoul(*mob)) {
      static_cast<void>(field->SetMobTemporaryStat(
          target.mob_id, std::span(&amplify, 1), now));
      continue;
    }
    static_cast<void>(field->SeperateMobSoul(target.mob_id, split, now));
  }
}

}  // namespace lonems::game::skill

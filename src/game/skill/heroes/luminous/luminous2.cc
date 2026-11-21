#include <chrono>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/constants/skill/combat_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"

namespace lonems::game::skill {

LONEMS_SKILL_EVENT(SkillId::kLuminous2PressureVoid,
                   SkillEvent::kSkillPrepared) {
  const auto now = stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry moving =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kKeyDownAreaMoving,
                             skill.GetLevelData(level).x(), skill, level, now);
  HoldUntilToggledOff(moving, now);
  user.SetTemporaryStat(std::span(&moving, 1));
}

LONEMS_SKILL_EVENT(SkillId::kLuminous2PressureVoid, SkillEvent::kComboRequest) {
  if (event.combo_request.kind == ComboRequestKind::kClear) {
    user.ResetTemporaryStat(skill.skill_id());
  }
}

LONEMS_SKILL_EVENT(SkillId::kLuminous2PressureVoid, SkillEvent::kFieldTick) {
  const auto* moving = user.temporary_stats().Get(
      stat::CharacterTemporaryStat::kKeyDownAreaMoving);
  if (moving == nullptr || moving->reason != skill.skill_id()) {
    return;
  }
  const auto& hold = user.keydown_hold();
  if (!hold || hold->skill_id != skill.skill_id() || hold->released ||
      user.dead() ||
      stat::TemporaryStatClock::now() - hold->last_request >
          constants::kKeydownHoldTimeout) {
    user.ResetTemporaryStat(skill.skill_id());
  }
}

LONEMS_SKILL_EVENT(SkillId::kLuminous2PressureVoid, SkillEvent::kEnterField) {
  user.ResetTemporaryStat(skill.skill_id());
}

LONEMS_SKILL_HANDLER(SkillId::kLuminous2MagicBooster) {
  ApplyWeaponBooster(user, skill, level);
}

LONEMS_ATTACK_HANDLER(SkillId::kLuminous2BlindingPillar) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(skill.time())};
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead() || mob->IsBossMob() ||
        !RollSkillProp(*field, skill.prop())) {
      continue;
    }
    std::ignore =
        field->SetMobTemporaryStat(target.mob_id, std::span(&stun, 1), now);
  }
}

}  // namespace lonems::game::skill

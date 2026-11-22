#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// Its text: a boss is slowed by y for half the time
constexpr int32_t kNetTossBossTimeDivisor = 2;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kCrossbowmanCrossbowBooster) {
  ApplyWeaponBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCrossbowmanSoulArrowCrossbow) {
  ApplySoulArrow(user, skill, level);
}

// CMob::SetShoeAttr 0xAB2800 floors the slowed speed at 10 percent
LONEMS_ATTACK_HANDLER(SkillId::kCrossbowmanNetToss) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const int32_t time_ms = skill.time() * util::kMillisPerSecond32;
  ForEachLiveHitMob(
      *field, result, HitDamage::kDamaged,
      [&](const combat::AttackTargetResult& target, const mob::Mob& mob) {
        if (!RollSkillProp(*field, skill.prop())) {
          return;
        }
        const bool boss = mob.IsBossMob();
        const mob::MobTemporaryStatEntry slow{
            .stat = mob::MobStatFlag::kSpeed,
            .value = boss ? skill.y() : skill.x(),
            .reason = request.skill_id,
            .expire =
                now + std::chrono::milliseconds(
                          boss ? time_ms / kNetTossBossTimeDivisor : time_ms)};
        std::ignore =
            field->SetMobTemporaryStat(target.mob_id, std::span(&slow, 1), now);
      });
}

}  // namespace lonems::game::skill

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The SkillValues slot of 4200013 holding the last step's steady millis
constexpr size_t kCriticalGrowthStepValue = 0;

// Its text: the rate grows every interval or attack, past the cap it restarts
void StepCriticalGrowth(user::User& user, const wz::SkillEntry& growth,
                        const int32_t growth_level) {
  const stat::LearnedSkill prime =
      user.GetLearnedSkill(SkillIdValue(SkillId::kShadowerPrimeCritical));
  const wz::SkillEntry* source = prime.learned() ? prime.entry : &growth;
  const int32_t level = prime.learned() ? prime.level : growth_level;
  const int32_t step = source->GetLevelData(level).x();
  std::ignore = user.SetSkillValue(growth.skill_id(), kCriticalGrowthStepValue,
                                   util::NowSteadyMillis());
  if (step <= 0) {
    return;
  }
  int32_t rate = user.temporary_stats().GetValue(
                     CharacterTemporaryStat::kCriticalGrowing) +
                 step;
  if (rate > constants::kCriticalGrowingMax) {
    rate = step;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry growing = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kCriticalGrowing, rate, *source, level, now);
  HoldUntilToggledOff(growing, now);
  user.SetTemporaryStat(std::span(&growing, 1));
}

[[nodiscard]] bool DamagedLiveTarget(const combat::AttackResult& result) {
  return std::ranges::any_of(result.target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0 && !target.killed;
                             });
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kThiefDaggerBooster) {
  ApplyWeaponBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kThiefChannelKarma) {
  const stat::TemporaryStatEntry karma = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndiePAD, skill.GetLevelData(level).indie_pad(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&karma, 1));
}

// GetMesoGuardReduce 0xD06580 tests MesoGuard n only for nonzero
LONEMS_SKILL_HANDLER(SkillId::kThiefMesoguard) {
  const stat::TemporaryStatEntry guard = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kMesoGuard, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&guard, 1));
}

// 4200013 is fixLevel, so every 42x job holds it. Prime Critical steps faster
LONEMS_SKILL_EVENT(SkillId::kThiefCriticalGrowth, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || user.dead() || attack.result == nullptr ||
      combat::IsServerForceAtomSkill(attack.skill_id) ||
      !DamagedLiveTarget(*attack.result)) {
    return;
  }
  StepCriticalGrowth(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kThiefCriticalGrowth, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead()) {
    return;
  }
  const int32_t interval = skill.GetLevelData(level).sub_time();
  const int64_t last =
      user.skill_values().Get(skill.skill_id(), kCriticalGrowthStepValue);
  if (interval <= 0 ||
      util::NowSteadyMillis() - last <
          std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::seconds(interval))
              .count()) {
    return;
  }
  StepCriticalGrowth(user, skill, level);
}

// Its text: on prop an item and a potion, once each per mob, and a stun
LONEMS_ATTACK_HANDLER(SkillId::kThiefSteal) {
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
    mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        !RollSkillProp(*field, skill.prop())) {
      continue;
    }
    const bool boss = mob->IsBossMob();
    const bool item = mob->TrySetStolen(mob::StealKind::kItem);
    const bool potion = mob->TrySetStolen(mob::StealKind::kPotion);
    bool stolen = false;
    if (item && field->DropStolenItem(user, target.mob_id, now)) {
      stolen = true;
    }
    if (potion &&
        field->DropItemFromMob(user, target.mob_id,
                               boss ? skill.y() : skill.x(), 1, 0, now)) {
      stolen = true;
    }
    if (stolen) {
      field->user_pool().Broadcast(
          net::packets::mob_pool::MobStealEffect(target.mob_id));
    }
    if (!boss) {
      std::ignore =
          field->SetMobTemporaryStat(target.mob_id, std::span(&stun, 1), now);
    }
  }
}

}  // namespace lonems::game::skill

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned_handler.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
// Its text: immune to statuses for time s, so every ASR roll passes
constexpr int32_t kPainKillerAsrR = 100;

[[nodiscard]] bool HoldsPowerTransferGauge(const user::User& user,
                                           const int32_t skill_id) {
  return user.temporary_stats().GetReason(
             CharacterTemporaryStat::kPowerTransferGauge) == skill_id;
}

}  // namespace

LONEMS_SKILL_EVENT(SkillId::kSniperMortalBlow, SkillEvent::kAttackResolved) {
  if (level > 0 && event.attack_resolved.result != nullptr) {
    TryMortalBlow(user, skill.GetLevelData(level), skill.skill_id(),
                  *event.attack_resolved.result);
  }
}

LONEMS_SKILL_EVENT(SkillId::kSniperEvasionBoost, SkillEvent::kMobHitMissed) {
  if (level > 0) {
    SendDodgeSkillReadyOnEvasion(user, skill.skill_id(), event.mob_hit_missed);
  }
}

// Each attack makes a new barrier: y percent of the damage, z of max HP
LONEMS_SKILL_EVENT(SkillId::kSniperAggressiveResistance,
                   SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  if (level <= 0 || result == nullptr || user.dead()) {
    return;
  }
  int64_t damage = 0;
  for (const combat::AttackTargetResult& target : result->target_list()) {
    damage += std::max<int64_t>(0, target.damage);
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t pool =
      std::min(damage * data.y() / kPercent,
               int64_t{user.basic_stat().mhp} * data.z() / kPercent);
  if (pool <= 0) {
    return;
  }
  stat::TemporaryStatEntry gauge = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kPowerTransferGauge, util::ClampToInt32(pool),
      skill, level, stat::TemporaryStatClock::now());
  gauge.caster_only = true;
  user.SetTemporaryStat(std::span(&gauge, 1));
}

// SetDamaged 0x150D0B4 takes its share but never lowers n, the server does
LONEMS_SKILL_EVENT(SkillId::kSniperAggressiveResistance, SkillEvent::kHit) {
  const int32_t absorbed = event.hit.power_transfer;
  if (absorbed <= 0 || !HoldsPowerTransferGauge(user, skill.skill_id())) {
    return;
  }
  const stat::TemporaryStatEntry* gauge =
      user.temporary_stats().Get(CharacterTemporaryStat::kPowerTransferGauge);
  if (gauge == nullptr || gauge->value <= absorbed) {
    user.ResetTemporaryStat(skill.skill_id());
    return;
  }
  stat::TemporaryStatEntry next = *gauge;
  next.value -= absorbed;
  user.SetTemporaryStat(std::span(&next, 1));
}

// GetEVA 0xD0F2A5 scales by 100 - extra 0, 0xD3039E adds n to the max
LONEMS_SKILL_HANDLER(SkillId::kSniperRecklessHuntCrossbow) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  ApplyRecklessHunt(user, skill, level, data.y(), data.x(), 0);
}

// DoActiveSkill 0x154EC34 lets it through Seal and Stun like Hero's Will
LONEMS_SKILL_HANDLER(SkillId::kSniperPainKiller) {
  CureMobDiseases(user);
  const stat::TemporaryStatEntry immune =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, kPainKillerAsrR,
                             skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&immune, 1));
}

LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kSniperFreezer,
                               SkillId::kSniperFreezer) {
  const mob::MobTemporaryStatEntry freeze{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = summoned.skill_id(),
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.x())};
  SetHitMobStatus(user, result, std::span(&freeze, 1), kSkillPropAlways, false);
}

}  // namespace lonems::game::skill

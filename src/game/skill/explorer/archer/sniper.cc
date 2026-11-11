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

// Its text: immune to statuses for time s, so every ASR roll passes
constexpr int32_t kPainKillerAsrR = 100;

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
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t pool =
      std::min(SumAttackDamage(*result) * data.y() / util::kPercent32,
               int64_t{user.basic_stat().mhp} * data.z() / util::kPercent32);
  if (pool <= 0) {
    return;
  }
  FillPowerTransferGauge(
      user,
      MakeSkillTemporaryStat(CharacterTemporaryStat::kPowerTransferGauge, 0,
                             skill, level, stat::TemporaryStatClock::now()),
      pool);
}

LONEMS_SKILL_EVENT(SkillId::kSniperAggressiveResistance, SkillEvent::kHit) {
  DrainPowerTransferGauge(user, skill.skill_id(), event.hit.power_transfer);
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

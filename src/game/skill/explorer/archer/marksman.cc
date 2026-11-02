#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kCrossbowMasterMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCrossbowMasterEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCrossbowMasterHeroWill) {
  CureMobDiseases(user);
}

LONEMS_SKILL_HANDLER(SkillId::kCrossbowMasterSharpEyes) {
  ApplySharpEyes(user, skill, level, SkillId::kCrossbowMasterSharpEyesPersist,
                 SkillId::kCrossbowMasterSharpEyesGuardbreak,
                 SkillId::kCrossbowMasterSharpEyesCriticalChance);
}

LONEMS_SKILL_HANDLER(SkillId::kCrossbowMasterIllusionStep) {
  ApplyIllusionStep(user, skill, level);
}

// BullsEye has no ignore defense, so IgnoreMobpdpR carries ignoreMobpdpR
LONEMS_SKILL_HANDLER(SkillId::kCrossbowMasterBullseyeShot) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBullsEye,
                             (data.x() << combat::kCriticalPackRateShift) |
                                 (data.y() & combat::kCriticalPackMaxMask),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIgnoreMobpdpR,
                             data.ignore_mobpdp_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: non-boss targets are stunned on prop for subTime s
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kCrossbowMasterArrowIllusion,
                               SkillId::kCrossbowMasterArrowIllusion) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = summoned.skill_id(),
      .expire =
          field::FieldClock::now() + std::chrono::seconds(skill.sub_time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

// Its text: y percent of each hit the decoy takes goes back to the mob
LONEMS_SKILL_EVENT(SkillId::kCrossbowMasterArrowIllusion,
                   SkillEvent::kSummonedHit) {
  const SkillEventData::SummonedHit& hit = event.summoned_hit;
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || hit.mob_id == 0 || hit.damage <= 0) {
    return;
  }
  const int64_t reflected =
      int64_t{hit.damage} * skill.GetLevelData(level).y() / kPercent;
  if (reflected <= 0) {
    return;
  }
  std::ignore = field->DamageMob(
      hit.mob_id,
      field::MobDamageRequest{.attacker = user.character_id(),
                              .amount = reflected,
                              .source = mob::MobDamageSource::kSummonAttack,
                              .show_hp_to = &user},
      field::FieldClock::now());
}

}  // namespace lonems::game::skill

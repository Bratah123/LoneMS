#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/aran_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

void SetSkillTemporaryStat(user::User& user, const CharacterTemporaryStat stat,
                           const int32_t value, const wz::SkillEntry& skill,
                           const int32_t level) {
  const stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      stat, value, skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

void StunHitMobs(const user::User& user, const combat::AttackRequest& request,
                 const combat::AttackResult& result, const int32_t prop,
                 const int32_t seconds) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(seconds)};
  SetHitMobStatus(user, result, std::span(&stun, 1), prop, false);
}

}  // namespace

// UpdateAboutBodyAttack 0x151F01D sends CP 108 while BodyPressure n is set
LONEMS_SKILL_HANDLER(SkillId::kAran2BodyPressure) {
  SetSkillTemporaryStat(user, CharacterTemporaryStat::kBodyPressure,
                        skill.GetLevelData(level).x(), skill, level);
}

// Its text: a touched normal monster is stunned on prop for x seconds
LONEMS_ATTACK_HANDLER(SkillId::kAran2BodyPressure) {
  StunHitMobs(user, request, result, skill.prop(), skill.x());
}

// No client code reads ComboDrain n past its decode: the heal is the server's
LONEMS_SKILL_HANDLER(SkillId::kAran2ComboDrain) {
  SetSkillTemporaryStat(user, CharacterTemporaryStat::kComboDrain,
                        skill.GetLevelData(level).x(), skill, level);
}

// Its text: n percent of the damage dealt, at most 20% of max HP per attack
LONEMS_SKILL_EVENT(SkillId::kAran2ComboDrain, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const stat::TemporaryStatEntry* drain =
      user.temporary_stats().Get(CharacterTemporaryStat::kComboDrain);
  if (drain == nullptr || drain->reason != skill.skill_id() || user.dead() ||
      attack.result == nullptr) {
    return;
  }
  int64_t dealt = 0;
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    dealt += std::max<int64_t>(target.damage, 0);
  }
  const int64_t cap = int64_t{user.basic_stat().mhp} *
                      constants::kComboDrainCapPercent / util::kPercent;
  const int64_t heal = std::min(dealt * drain->value / util::kPercent, cap);
  if (heal > 0) {
    user.IncHp(static_cast<int32_t>(heal));
  }
}

// CalcDamage_ApplyWeaponChargeElemAttr 0xD03F00 only tests n against 0
LONEMS_SKILL_HANDLER(SkillId::kAran2SnowCharge) {
  SetSkillTemporaryStat(user, CharacterTemporaryStat::kWeaponCharge, level,
                        skill, level);
}

// Its text: every hit slows the target. ShowAffectedSkill 0xAD3688 draws r
LONEMS_SKILL_EVENT(SkillId::kAran2SnowCharge, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const stat::TemporaryStatEntry* charge =
      user.temporary_stats().Get(CharacterTemporaryStat::kWeaponCharge);
  if (charge == nullptr || charge->reason != skill.skill_id() ||
      attack.result == nullptr) {
    return;
  }
  const wz::SkillLevelData data =
      skill.GetLevelData(std::clamp(charge->value, 1, skill.max_level()));
  const mob::MobTemporaryStatEntry slow{
      .stat = mob::MobStatFlag::kSpeed,
      .value = data.x(),
      .reason = skill.skill_id(),
      .expire = field::FieldClock::now() + std::chrono::seconds(data.y())};
  SetHitMobStatus(user, *attack.result, std::span(&slow, 1), kSkillPropAlways,
                  true);
}

// Its text: stuns normal monsters on prop for time. Not used on bosses
LONEMS_ATTACK_HANDLER(SkillId::kAran2FinalCharge2) {
  StunHitMobs(user, request, result, skill.prop(), skill.time());
}

LONEMS_ATTACK_HANDLER(SkillId::kAran2FinalCharge1011) {
  StunHitMobs(user, request, result, skill.prop(), skill.time());
}

}  // namespace lonems::game::skill

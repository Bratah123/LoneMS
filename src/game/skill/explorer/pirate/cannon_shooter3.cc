#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// DoActiveSkill 0x1551BFE fires one full shot while KeyDownTimeIgnore n > 0
constexpr int32_t kKeyDownTimeIgnoreOn = 1;
// CalcDamage::GetMaxDamage reads the Evan dragon's fury, none here
constexpr int32_t kNoDragonFury = 0;

// Its text: darkness, stun, freeze or slow, one per roulette face
enum class RouletteFace : int32_t {
  kDarkness = 1,
  kStun = 2,
  kFreeze = 3,
  kSlow = 4,
};
constexpr int32_t kRouletteFaces = 4;

constexpr int32_t kMonkeyWaveSkill =
    SkillIdValue(SkillId::kCannonShooter3MonkeyWave1002);
constexpr int32_t kMonkeyWaveChargeSkill =
    SkillIdValue(SkillId::kCannonShooter3MonkeyWave8);

void SetMobStatus(const user::User& user, const combat::AttackResult& result,
                  const mob::MobStatFlag flag, const int32_t value,
                  const int32_t reason, const std::chrono::seconds duration,
                  const int32_t prop, const bool bosses) {
  if (duration.count() <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry status{
      .stat = flag,
      .value = value,
      .reason = reason,
      .expire = field::FieldClock::now() + duration};
  SetHitMobStatus(user, result, std::span(&status, 1), prop, bosses);
}

// 0xD33741 adds AddDamSkill2 n to every attacker's damage, not only r's
void SetMonkeyFuryMark(const user::User& user,
                       const combat::AttackResult& result, const int32_t value,
                       const int32_t reason) {
  const stat::LearnedSkill fury =
      user.GetLearnedSkill(SkillIdValue(SkillId::kCannonShooter3MonkeyFury));
  if (!fury.learned() || value <= 0) {
    return;
  }
  SetMobStatus(user, result, mob::MobStatFlag::kAddDamSkill2, value, reason,
               std::chrono::seconds(fury.data().dot_time()), kSkillPropAlways,
               true);
}

}  // namespace

// Its text: stuns on prop for time seconds, never a boss
LONEMS_ATTACK_HANDLER(SkillId::kCannonShooter3MonkeyWave1002) {
  SetMobStatus(user, result, mob::MobStatFlag::kStun, kSkillMobStatusActive,
               request.skill_id, std::chrono::seconds(skill.time()),
               skill.prop(), false);
  // OnTemporaryStatSet 0x16F1C6E: only a new set rearms the client's shot
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (temporary.IsSet(CharacterTemporaryStat::kKeyDownTimeIgnore) &&
      temporary.GetReason(CharacterTemporaryStat::kKeyDownTimeIgnore) ==
          kMonkeyWaveChargeSkill) {
    user.ResetTemporaryStat(kMonkeyWaveChargeSkill);
  }
}

// 5310008's text: after a critical hit, the next Monkey Wave on prop is full
LONEMS_SKILL_EVENT(SkillId::kCannonShooter3MonkeyWave1002,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || attack.result == nullptr ||
      attack.skill_id == kMonkeyWaveSkill ||
      user.temporary_stats().IsSet(
          CharacterTemporaryStat::kKeyDownTimeIgnore) ||
      !std::ranges::any_of(attack.result->target_list(),
                           &combat::AttackTargetResult::critical)) {
    return;
  }
  const stat::LearnedSkill charge =
      user.GetLearnedSkill(kMonkeyWaveChargeSkill);
  if (!charge.learned() || !RollSkillProp(*field, charge.data().prop())) {
    return;
  }
  const stat::TemporaryStatEntry ignore = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kKeyDownTimeIgnore, kKeyDownTimeIgnoreOn,
      *charge.entry, charge.level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&ignore, 1));
}

// get_mob_damage_by_powerguard 0xCE03F0 rolls the global CRand32: a cap only
LONEMS_SKILL_EVENT(SkillId::kCannonShooter3CounterCrush,
                   SkillEvent::kMobHitReflected) {
  const SkillEventData::MobHitReflected& hit = event.mob_hit_reflected;
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || hit.skill_id != skill.skill_id() ||
      !hit.countered) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(hit.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const wz::FieldTemplate& map = field->field_template();
  const combat::MaxDamageArgs args = combat::MakeMaxDamageArgs(
      user.character_data(), user.passive_skill_data(), user.secondary_stat(),
      map.field_id(), map.field_type(), kNoDragonFury);
  const combat::DamageRange range = combat::GetMaxDamage(
      user.character_data(), user.basic_stat(), user.secondary_stat(),
      user.passive_skill_data(), user.temporary_stats(), args);
  const int64_t by_damage =
      int64_t{range.max} * skill.GetLevelData(level).damage() / util::kPercent;
  const int64_t amount =
      std::min({int64_t{hit.damage}, by_damage, mob->max_hp() / 2});
  if (amount < hit.damage) {
    util::LogWarn("[Skill] {} countered {} at mob {}, at most {}",
                  user.character_id(), hit.damage, hit.mob_id, amount);
  }
  if (amount <= 0) {
    return;
  }
  std::ignore = field->DamageMob(
      hit.mob_id,
      field::MobDamageRequest{.attacker = user.character_id(),
                              .amount = amount,
                              .source = mob::MobDamageSource::kAttack,
                              .show_hp_to = &user},
      field::FieldClock::now());
}

// OnTemporaryStatSet 0x16F11C3 only shows the icon: the face is shown here
LONEMS_SKILL_HANDLER(SkillId::kCannonShooter3BarrelRoulette) {
  const field::Field* field = user.field();
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  const int32_t face = rng != nullptr ? rng->NextInt(1, kRouletteFaces) : 1;
  const stat::TemporaryStatEntry roulette =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kRoulette, face, skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&roulette, 1));
  ShowSkillAffectedSelect(user,
                          {.select = face,
                           .suffix = net::packets::user::kSkillAffectedNoSuffix,
                           .skill_id = skill.skill_id(),
                           .level = level,
                           .special = false});
}

// CMob::ShowAffectedSkill 0xAD22E8 shows mob2-4 for a status of reason r
LONEMS_SKILL_EVENT(SkillId::kCannonShooter3BarrelRoulette,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (level <= 0 || attack.result == nullptr ||
      !temporary.IsSet(CharacterTemporaryStat::kRoulette) ||
      temporary.GetReason(CharacterTemporaryStat::kRoulette) !=
          skill.skill_id()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::chrono::seconds duration(data.v());
  const int32_t reason = skill.skill_id();
  switch (static_cast<RouletteFace>(
      temporary.GetValue(CharacterTemporaryStat::kRoulette))) {
    case RouletteFace::kDarkness:
      SetMobStatus(user, *attack.result, mob::MobStatFlag::kBlind, data.x(),
                   reason, duration, data.w(), true);
      break;
    case RouletteFace::kStun:
      SetMobStatus(user, *attack.result, mob::MobStatFlag::kStun,
                   kSkillMobStatusActive, reason, duration, data.w(), false);
      break;
    case RouletteFace::kFreeze:
      SetMobStatus(user, *attack.result, mob::MobStatFlag::kFreeze,
                   kSkillMobStatusActive, reason, duration, data.w(), false);
      break;
    case RouletteFace::kSlow:
      SetMobStatus(user, *attack.result, mob::MobStatFlag::kSpeed, data.u(),
                   reason, duration, data.w(), true);
      break;
  }
}

// Its text: faces 1-6, a 1 grants nothing
LONEMS_SKILL_HANDLER(SkillId::kCannonShooter3LuckOfTheDie) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  CastDice(user, skill, level,
           {.first = RollDiceFace(*field, skill.GetLevelData(level),
                                  DiceCount::kOne, 0)});
}

// Its text: a burn for dotTime, and z% more damage taken
LONEMS_ATTACK_HANDLER(SkillId::kCannonShooter3MonkeyFury) {
  BurnHitMobsOnProp(user, result,
                    SkillBurn{.skill_id = request.skill_id,
                              .lines = std::max<int32_t>(request.hit_count, 1),
                              .dot = skill.dot(),
                              .interval_seconds = skill.dot_interval(),
                              .time_seconds = skill.dot_time()},
                    {}, skill.prop(), true);
  SetMonkeyFuryMark(user, result, skill.z(), request.skill_id);
}

LONEMS_ATTACK_HANDLER(SkillId::kUnknownCannonShooter3Skill11) {
  SetMonkeyFuryMark(user, result, skill.z(), request.skill_id);
}

}  // namespace lonems::game::skill

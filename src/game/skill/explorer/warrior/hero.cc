#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/fighter.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
constexpr int32_t kMillisPerSecond = 1000;
// Enrage's text costs one orb. CheckConsume 0x14C145C only needs n >= 1
constexpr int32_t kEnrageOrbCost = 1;

// Puncture's burn, dot percent of the target's mean line every dotInterval s
[[nodiscard]] mob::BurnedInfo MakePunctureBurn(
    const user::User& user, const wz::SkillLevelData& data,
    const int32_t skill_id, const combat::AttackTargetResult& target,
    const field::FieldClock::time_point now) {
  const int32_t interval = std::max(data.dot_interval(), 1) * kMillisPerSecond;
  const int32_t duration = data.dot_time() * kMillisPerSecond;
  const int64_t mean = target.damage / std::max(data.attack_count(), 1);
  return mob::BurnedInfo{.character_id = user.character_id(),
                         .skill_id = skill_id,
                         .damage = util::ClampToInt32(std::max<int64_t>(
                             mean * data.dot() / kPercent, 1)),
                         .interval = interval,
                         .end = now + std::chrono::milliseconds(duration),
                         .dot_animation = interval + duration,
                         .dot_count = duration / interval};
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kHeroMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kHeroEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kHeroHeroWill) { CureMobDiseases(user); }

// Enrage n % 100 caps the targets, n / 100 is the rate PDamageForPvM adds
LONEMS_SKILL_HANDLER(SkillId::kHeroEnrage) {
  SpendComboOrbs(user, kEnrageOrbCost);
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kEnrage,
          data.x() * combat::kEnrageRateScale + data.mob_count(), skill, level,
          now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEnrageCr, data.z(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEnrageCrDamMin, data.y(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: Weapon ATT, and Elemental and Abnormal Status defense by x
LONEMS_SKILL_HANDLER(SkillId::kHeroCryValhalla) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.y(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// AddDamParty's u percent reaches PDamageForPvM 0xD336BE
LONEMS_ATTACK_HANDLER(SkillId::kHeroPuncture) {
  if (GetComboOrbs(user.temporary_stats()) < skill.y()) {
    util::LogWarn("[Skill] {} used Puncture below {} orbs", user.character_id(),
                  skill.y());
    return;
  }
  SpendComboOrbs(user, skill.y());
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const field::FieldClock::time_point end =
      now + std::chrono::seconds(skill.dot_time());
  mob::MobTemporaryStatEntry party{.stat = mob::MobStatFlag::kAddDamParty,
                                   .value = skill.u(),
                                   .reason = request.skill_id,
                                   .expire = end};
  party.extra[mob::kAddDamPartyOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  party.extra[mob::kAddDamPartyPartyExtra] =
      static_cast<int32_t>(user.party_members().party_id);
  const std::array stats = {
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kHitCriDamR,
                                 .value = skill.x(),
                                 .reason = request.skill_id,
                                 .expire = end},
      party,
  };
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead() ||
        field->rng()->NextInt(0, kPercent - 1) >= skill.prop()) {
      continue;
    }
    std::ignore = field->SetMobBurned(
        target.mob_id,
        MakePunctureBurn(user, skill, request.skill_id, target, now), now);
    std::ignore = field->SetMobTemporaryStat(target.mob_id, stats, now);
  }
}

}  // namespace lonems::game::skill

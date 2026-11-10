#include "game/skill/explorer/rogue/rogue.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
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

constexpr int64_t kReflectMaxHpDivisor = 2;

[[nodiscard]] bool HasDamagedTarget(
    const SkillEventData::AttackResolved& attack) {
  return attack.result != nullptr && attack.request != nullptr &&
         std::ranges::any_of(attack.result->target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0 && !target.killed;
                             });
}

[[nodiscard]] SkillBurn MakeVenomBurn(const wz::SkillLevelData& data,
                                      const int32_t skill_id,
                                      const combat::AttackRequest& request) {
  return SkillBurn{.skill_id = skill_id,
                   .lines = std::max<int32_t>(request.hit_count, 1),
                   .dot = data.dot(),
                   .interval_seconds = data.dot_interval(),
                   .time_seconds = data.dot_time(),
                   .max_super_pos = 0,
                   .keep_one_hp = false};
}

}  // namespace

void ApplyShadowPartner(user::User& user, const wz::SkillEntry& skill,
                        const int32_t level) {
  const stat::TemporaryStatEntry partner = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kShadowPartner, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&partner, 1));
}

// Its text: not stackable, and the enemy's HP cannot drop below 1
void ApplyVenom(user::User& user, const wz::SkillEntry& skill,
                const int32_t level, const SkillId upgrade,
                const SkillEventData::AttackResolved& attack) {
  if (level <= 0 || !HasDamagedTarget(attack) ||
      user.GetLearnedSkill(SkillIdValue(upgrade)).learned()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  SkillBurn burn = MakeVenomBurn(data, skill.skill_id(), *attack.request);
  burn.keep_one_hp = true;
  BurnHitMobsOnProp(user, *attack.result, burn, {}, data.prop(), true);
}

void ApplyToxicVenom(const user::User& user, const wz::SkillEntry& skill,
                     const int32_t level,
                     const SkillEventData::AttackResolved& attack) {
  if (level <= 0 || !HasDamagedTarget(attack)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  SkillBurn burn = MakeVenomBurn(data, skill.skill_id(), *attack.request);
  burn.max_super_pos = data.dot_superpos();
  BurnHitMobsOnProp(user, *attack.result, burn, {}, data.prop(), true);
}

// Its text: cannot reflect more than half of the enemy's max HP
void ReflectAllyHit(user::User& owner, const wz::SkillLevelData& data,
                    const SkillEventData::SummonedAllyHit& hit) {
  field::Field* field = owner.field();
  if (field == nullptr || hit.damage <= 0 || data.x() <= 0) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(hit.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const int64_t reflected =
      std::min(int64_t{hit.damage} * data.x() / util::kPercent,
               mob->max_hp() / kReflectMaxHpDivisor);
  if (reflected <= 0) {
    return;
  }
  std::ignore = field->DamageMob(
      hit.mob_id,
      field::MobDamageRequest{.attacker = owner.character_id(),
                              .amount = reflected,
                              .source = mob::MobDamageSource::kSummonAttack,
                              .show_hp_to = &owner},
      field::FieldClock::now());
}

void ApplyDarkSight(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level) {
  const stat::TemporaryStatEntry sight = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDarkSight, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&sight, 1));
}

void ApplyHaste(user::User& user, const wz::SkillEntry& skill,
                const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSpeed, data.speed(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kJump, data.jump(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// A recast sends CP 230
LONEMS_SKILL_HANDLER(SkillId::kRogueDarkSight) {
  ApplyDarkSight(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kRogueHaste) { ApplyHaste(user, skill, level); }

bool DamagedLiveTarget(const combat::AttackResult& result) {
  return std::ranges::any_of(result.target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0 && !target.killed;
                             });
}

}  // namespace lonems::game::skill

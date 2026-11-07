#include "game/skill/explorer/warrior/fighter.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
// get_combo_damage_param 0xCDF280 reads ComboCounter n - 1 as the orbs
constexpr int32_t kComboCounterNoOrbs = 1;
// MobStat Stun n, which CMob only tests for nonzero
constexpr int32_t kStunValue = 1;
// Advanced Combo's prop charges this many orbs at once
constexpr int32_t kDoubleCharge = 2;

// The spenders and Combo Fury's own rule add no orb of the attack
[[nodiscard]] bool GainsComboOnAttack(const int32_t skill_id) {
  return skill_id != SkillIdValue(SkillId::kCrusaderPanic) &&
         skill_id != SkillIdValue(SkillId::kHeroPuncture) &&
         skill_id != SkillIdValue(SkillId::kFighterComboFury) &&
         !wz::SkillInfo::Get().IsFinalAttackSkill(skill_id) &&
         !IsFinalAttackUpgrade(skill_id);
}

[[nodiscard]] int32_t GetMaxComboOrbs(const user::User& user) {
  if (const stat::LearnedSkill advanced =
          user.GetLearnedSkill(SkillIdValue(SkillId::kHeroAdvancedCombo));
      advanced.learned()) {
    return advanced.data().x();
  }
  const stat::LearnedSkill combo =
      user.GetLearnedSkill(SkillIdValue(SkillId::kFighterComboAttack));
  return combo.learned() ? combo.data().x() : 0;
}

[[nodiscard]] int32_t GetComboProp(const user::User& user) {
  if (const stat::LearnedSkill synergy =
          user.GetLearnedSkill(SkillIdValue(SkillId::kCrusaderComboSynergy));
      synergy.learned()) {
    return synergy.data().prop();
  }
  const stat::LearnedSkill combo =
      user.GetLearnedSkill(SkillIdValue(SkillId::kFighterComboAttack));
  return combo.learned() ? combo.data().prop() : 0;
}

// Advanced Combo prop plus the Opportunity hyper's
[[nodiscard]] int32_t GetDoubleChargeProp(const user::User& user) {
  const stat::LearnedSkill advanced =
      user.GetLearnedSkill(SkillIdValue(SkillId::kHeroAdvancedCombo));
  if (!advanced.learned()) {
    return 0;
  }
  const stat::LearnedSkill opportunity = user.GetLearnedSkill(
      SkillIdValue(SkillId::kHeroAdvancedComboAttackOpportunity));
  return advanced.data().prop() +
         (opportunity.learned() ? opportunity.data().prop() : 0);
}

void SetComboOrbs(user::User& user, const int32_t orbs) {
  const stat::TemporaryStatEntry* combo =
      user.temporary_stats().Get(CharacterTemporaryStat::kComboCounter);
  if (combo == nullptr || combo->value == orbs + kComboCounterNoOrbs) {
    return;
  }
  stat::TemporaryStatEntry next = *combo;
  next.value = orbs + kComboCounterNoOrbs;
  user.SetTemporaryStat(std::span(&next, 1));
}

[[nodiscard]] bool Roll(const user::User& user, const int32_t prop) {
  const field::Field* field = user.field();
  return field != nullptr && field->rng() != nullptr &&
         field->rng()->NextInt(0, kPercent - 1) < prop;
}

}  // namespace

int32_t GetComboOrbs(const stat::TemporaryStats& temporary) {
  return std::max(temporary.GetValue(CharacterTemporaryStat::kComboCounter) - 1,
                  0);
}

void AddComboOrbs(user::User& user, const int32_t count) {
  SetComboOrbs(user, std::min(GetComboOrbs(user.temporary_stats()) + count,
                              GetMaxComboOrbs(user)));
}

void SpendComboOrbs(user::User& user, const int32_t count) {
  SetComboOrbs(user, std::max(GetComboOrbs(user.temporary_stats()) - count, 0));
}

// Booster n is the attack speed change, a negative x is faster
LONEMS_SKILL_HANDLER(SkillId::kFighterWeaponBooster) {
  const stat::TemporaryStatEntry booster = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kBooster, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&booster, 1));
}

// get_damage_reduce_by_powerguard 0xCE0A50: absorbs n percent, jobs 110 to 112
LONEMS_SKILL_HANDLER(SkillId::kFighterRage) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kPowerGuard, data.x(),
                             skill, level, now),
  };
  entries[1].caster_only = true;
  user.SetTemporaryStat(entries);
}

// get_mob_damage_by_powerguard 0xCE03F0: y percent of the hit, half the mob HP
LONEMS_SKILL_EVENT(SkillId::kFighterRage, SkillEvent::kMobHitReflected) {
  const SkillEventData::MobHitReflected& hit = event.mob_hit_reflected;
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || hit.skill_id != skill.skill_id() ||
      user.temporary_stats().GetValue(CharacterTemporaryStat::kPowerGuard) <=
          0) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(hit.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const int64_t by_hp = int64_t{std::min(hit.hit_damage, hit.hp_before_hit)} *
                        skill.GetLevelData(level).y() / kPercent;
  const int64_t amount =
      std::min({int64_t{hit.damage}, by_hp, mob->max_hp() / 2});
  if (amount < hit.damage) {
    util::LogWarn("[Skill] {} reflected {} at mob {}, at most {}",
                  user.character_id(), hit.damage, hit.mob_id, amount);
  }
  std::ignore = field->DamageMob(
      hit.mob_id,
      field::MobDamageRequest{.attacker = user.character_id(),
                              .amount = amount,
                              .source = mob::MobDamageSource::kAttack,
                              .show_hp_to = &user},
      field::FieldClock::now());
}

// A fixLevel skill the client toggles: CP 230 ends it once n is above 0
LONEMS_SKILL_HANDLER(SkillId::kFighterComboAttack) {
  stat::TemporaryStatEntry combo = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kComboCounter, kComboCounterNoOrbs, skill, level,
      stat::TemporaryStatClock::now());
  combo.expire = stat::TemporaryStatClock::time_point::max();
  user.SetTemporaryStat(std::span(&combo, 1));
}

// prop percent of the attacks that hit add an orb, Advanced Combo two
LONEMS_SKILL_EVENT(SkillId::kFighterComboAttack, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  if (result == nullptr ||
      !GainsComboOnAttack(event.attack_resolved.skill_id) ||
      user.temporary_stats().GetValue(CharacterTemporaryStat::kComboCounter) <=
          0 ||
      !std::ranges::any_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           }) ||
      !Roll(user, GetComboProp(user))) {
    return;
  }
  AddComboOrbs(user, Roll(user, GetDoubleChargeProp(user)) ? kDoubleCharge : 1);
}

// The client pulls targets in. A stun, or that roll on a boss, adds orbs
LONEMS_ATTACK_HANDLER(SkillId::kFighterComboFury) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kStunValue,
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(skill.time())};
  int32_t orbs = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead() ||
        field->rng()->NextInt(0, kPercent - 1) >= skill.prop()) {
      continue;
    }
    ++orbs;
    if (mob->mob_template().boss() == 0) {
      std::ignore =
          field->SetMobTemporaryStat(target.mob_id, std::span(&stun, 1), now);
    }
  }
  if (orbs > 0) {
    AddComboOrbs(user, orbs);
  }
}

}  // namespace lonems::game::skill

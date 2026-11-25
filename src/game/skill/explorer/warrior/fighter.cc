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
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// get_combo_damage_param 0xCDF280 reads ComboCounter n - 1 as the orbs
constexpr int32_t kComboCounterNoOrbs = 1;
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
  if (const stat::LearnedSkill advanced = user.skills().GetLearnedSkill(
          SkillIdValue(SkillId::kHeroAdvancedCombo));
      advanced.learned()) {
    return advanced.data().x();
  }
  return LearnedValue(user, SkillId::kFighterComboAttack,
                      &wz::SkillLevelData::x);
}

[[nodiscard]] int32_t GetComboProp(const user::User& user) {
  if (const stat::LearnedSkill synergy = user.skills().GetLearnedSkill(
          SkillIdValue(SkillId::kCrusaderComboSynergy));
      synergy.learned()) {
    return synergy.data().prop();
  }
  return LearnedValue(user, SkillId::kFighterComboAttack,
                      &wz::SkillLevelData::prop);
}

// Advanced Combo prop plus the Opportunity hyper's
[[nodiscard]] int32_t GetDoubleChargeProp(const user::User& user) {
  const stat::LearnedSkill advanced =
      user.skills().GetLearnedSkill(SkillIdValue(SkillId::kHeroAdvancedCombo));
  if (!advanced.learned()) {
    return 0;
  }
  return advanced.data().prop() +
         LearnedValue(user, SkillId::kHeroAdvancedComboAttackOpportunity,
                      &wz::SkillLevelData::prop);
}

void SetComboOrbs(user::User& user, const int32_t orbs) {
  const stat::TemporaryStatEntry* combo =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kComboCounter);
  if (combo == nullptr || combo->value == orbs + kComboCounterNoOrbs) {
    return;
  }
  stat::TemporaryStatEntry next = *combo;
  next.value = orbs + kComboCounterNoOrbs;
  user.buffs().SetTemporaryStat(std::span(&next, 1));
}

}  // namespace

int32_t GetComboOrbs(const stat::TemporaryStats& temporary) {
  return std::max(temporary.GetValue(CharacterTemporaryStat::kComboCounter) - 1,
                  0);
}

void AddComboOrbs(user::User& user, const int32_t count) {
  SetComboOrbs(user,
               std::min(GetComboOrbs(user.buffs().temporary_stats()) + count,
                        GetMaxComboOrbs(user)));
}

void SpendComboOrbs(user::User& user, const int32_t count) {
  SetComboOrbs(
      user, std::max(GetComboOrbs(user.buffs().temporary_stats()) - count, 0));
}

// Booster n is the attack speed change, a negative x is faster
LONEMS_SKILL_BUFF(SkillId::kFighterWeaponBooster,
                  {CharacterTemporaryStat::kBooster, wz::SkillField::kX})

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
  user.buffs().SetTemporaryStat(entries);
}

// get_mob_damage_by_powerguard 0xCE03F0: y percent of the hit, half the mob HP
LONEMS_SKILL_EVENT(SkillId::kFighterRage, SkillEvent::kMobHitReflected) {
  const SkillEventData::MobHitReflected& hit = event.mob_hit_reflected;
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || hit.skill_id != skill.skill_id() ||
      user.buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kPowerGuard) <= 0) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(hit.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const int64_t by_hp = int64_t{std::min(hit.hit_damage, hit.hp_before_hit)} *
                        skill.GetLevelData(level).y() / util::kPercent32;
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
  user.buffs().SetTemporaryStat(std::span(&combo, 1));
}

// prop percent of the attacks that hit add an orb, Advanced Combo two
LONEMS_SKILL_EVENT(SkillId::kFighterComboAttack, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const field::Field* field = user.field();
  if (result == nullptr ||
      !GainsComboOnAttack(event.attack_resolved.skill_id) ||
      user.buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kComboCounter) <= 0 ||
      !std::ranges::any_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           }) ||
      field == nullptr || !RollSkillProp(*field, GetComboProp(user))) {
    return;
  }
  AddComboOrbs(user, RollSkillProp(*field, GetDoubleChargeProp(user))
                         ? kDoubleCharge
                         : 1);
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
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(skill.time())};
  int32_t orbs = 0;
  ForEachLiveHitMob(
      *field, result, HitDamage::kAny,
      [&](const combat::AttackTargetResult& target, const mob::Mob& mob) {
        if (!RollSkillProp(*field, skill.prop())) {
          return;
        }
        ++orbs;
        if (mob.mob_template().boss() == 0) {
          std::ignore = field->SetMobTemporaryStat(target.mob_id,
                                                   std::span(&stun, 1), now);
        }
      });
  if (orbs > 0) {
    AddComboOrbs(user, orbs);
  }
}

}  // namespace lonems::game::skill

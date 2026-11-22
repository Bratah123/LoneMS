#include "game/skill/explorer/pirate/infighter.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The 5100013 SkillValues slot, the steady ms of the next recovery
constexpr size_t kPerseveranceReadyValue = 0;
// Its text: Supercharge and Ultra Charge charge twice on a boss
constexpr int32_t kBossEnergyFactor = 2;
// StringPool 4285, the client's refusal of a full-charge skill
constexpr std::string_view kNotFullyCharged = "energy not fully charged";

[[nodiscard]] bool IsChargeHookFor(const user::User& user,
                                   const wz::SkillEntry& skill,
                                   const int32_t level) {
  return level > 0 &&
         job::IsViperJob(user.character_data().character_stat().job) &&
         GetViperChargeSkill(user) == skill.skill_id();
}

// EnergyCharged is NoExpire. LP 551 goes out only when the full state flips
void SetGauge(user::User& user, const int32_t charge_skill,
              const int32_t energy, const bool full) {
  const bool was_full =
      user.buffs().temporary_stats().viper_energy_charge() != 0;
  stat::TemporaryStatEntry gauge = stat::MakeTwoStateTemporaryStat(
      CharacterTemporaryStat::kEnergyCharged, energy, charge_skill, 0,
      stat::TemporaryStatClock::now());
  gauge.extra[stat::kEnergyChargedFullExtra] = full ? 1 : 0;
  if (full != was_full) {
    user.buffs().SetTemporaryStat(std::span(&gauge, 1));
  } else {
    user.buffs().SetTemporaryStatLocal(std::span(&gauge, 1));
  }
}

[[nodiscard]] bool HitBoss(const user::User& user,
                           const combat::AttackResult& result) {
  const field::Field* field = user.field();
  return std::ranges::any_of(
      result.target_list(), [field](const combat::AttackTargetResult& target) {
        if (target.damage <= 0) {
          return false;
        }
        if (field != nullptr) {
          if (const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
              mob != nullptr && mob->template_id() == target.template_id) {
            return mob->IsBossMob();
          }
        }
        const wz::MobTemplate* mob_template =
            wz::MobInfo::Get().GetMobTemplate(target.template_id);
        return mob_template != nullptr && mob::IsBossTemplate(*mob_template);
      });
}

// Its text: x per attack that hit, none while full or on the paying attack
void GainEnergy(user::User& user, const wz::SkillEntry& skill,
                const int32_t level, const SkillEventData& event) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (!IsChargeHookFor(user, skill, level) || attack.result == nullptr ||
      attack.request == nullptr || attack.ex_jablin) {
    return;
  }
  if (user.skills().skill_values().Get(skill.skill_id(), kEnergyDrainedValue) !=
      0) {
    std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                              kEnergyDrainedValue, int64_t{0});
    return;
  }
  const bool hit =
      std::ranges::any_of(attack.result->target_list(),
                          [](const combat::AttackTargetResult& target) {
                            return target.damage > 0;
                          });
  if (!hit || IsEnergyFull(user.buffs().temporary_stats())) {
    return;
  }
  int32_t amount = skill.GetLevelData(level).x();
  if (skill.skill_id() != SkillIdValue(SkillId::kInfighterEnergyCharge) &&
      HitBoss(user, *attack.result)) {
    amount *= kBossEnergyFactor;
  }
  AddEnergy(user, amount);
}

// The gauge pays forceCon, and at 0 nViperEnergyCharge goes back to 0
void DrainEnergy(user::User& user, const wz::SkillEntry& skill,
                 const int32_t level, const SkillEventData& event) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (event.skill_cost_paid.force <= 0 ||
      !IsChargeHookFor(user, skill, level) ||
      temporary.viper_energy_charge() == 0) {
    return;
  }
  if (event.skill_cost_paid.attack) {
    std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                              kEnergyDrainedValue, int64_t{1});
  }
  const int32_t energy =
      std::max(temporary.GetValue(CharacterTemporaryStat::kEnergyCharged) -
                   event.skill_cost_paid.force,
               0);
  SetGauge(user, temporary.GetReason(CharacterTemporaryStat::kEnergyCharged),
           energy, energy > 0);
}

// Reset 0x446A3A also clears nViperEnergyCharge, so the full state goes too
void ResetGaugeOffViperJob(user::User& user) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (job::IsViperJob(user.character_data().character_stat().job) ||
      !temporary.IsSet(CharacterTemporaryStat::kEnergyCharged)) {
    return;
  }
  user.buffs().ResetTemporaryStat(
      temporary.GetReason(CharacterTemporaryStat::kEnergyCharged));
}

// The client's own test before a full-charge skill (0x1539F50, 0x153A93D)
combat::AttackGate GateFullCharge(const user::User& user) {
  if (IsEnergyFull(user.buffs().temporary_stats())) {
    return {};
  }
  return {.result = combat::AttackGateResult::kRefuse,
          .reason = kNotFullyCharged};
}

}  // namespace

int32_t GetViperChargeSkill(const user::User& user) {
  return stat::GetViperChargeSkill(user.character_data());
}

bool IsEnergyFull(const stat::TemporaryStats& temporary) {
  return temporary.viper_energy_charge() != 0 &&
         temporary.GetValue(CharacterTemporaryStat::kEnergyCharged) > 0;
}

void AddEnergy(user::User& user, const int32_t amount) {
  const int32_t charge_skill = GetViperChargeSkill(user);
  const stat::LearnedSkill charge = user.skills().GetLearnedSkill(charge_skill);
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (!charge.learned() || amount <= 0 ||
      temporary.viper_energy_charge() != 0) {
    return;
  }
  const int32_t max_energy = charge.data().z();
  const int32_t energy = std::min(
      temporary.GetValue(CharacterTemporaryStat::kEnergyCharged) + amount,
      max_energy);
  const bool full = energy >= max_energy;
  SetGauge(user, charge_skill, energy, full);
  if (full) {
    util::LogDebug("[Skill] {} energy full at {} ({})", user.character_id(),
                   energy, charge_skill);
  }
}

LONEMS_SKILL_EVENT(SkillId::kInfighterEnergyCharge,
                   SkillEvent::kAttackResolved) {
  GainEnergy(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kBuccaneerSupercharge,
                   SkillEvent::kAttackResolved) {
  GainEnergy(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kViperUltraCharge, SkillEvent::kAttackResolved) {
  GainEnergy(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kInfighterEnergyCharge,
                   SkillEvent::kSkillCostPaid) {
  DrainEnergy(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kBuccaneerSupercharge, SkillEvent::kSkillCostPaid) {
  DrainEnergy(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kViperUltraCharge, SkillEvent::kSkillCostPaid) {
  DrainEnergy(user, skill, level, event);
}

// The gauge's reason subscribes the hook once a job change drops the skill
LONEMS_SKILL_EVENT(SkillId::kInfighterEnergyCharge, SkillEvent::kStatChanged) {
  ResetGaugeOffViperJob(user);
}

LONEMS_SKILL_EVENT(SkillId::kBuccaneerSupercharge, SkillEvent::kStatChanged) {
  ResetGaugeOffViperJob(user);
}

LONEMS_SKILL_EVENT(SkillId::kViperUltraCharge, SkillEvent::kStatChanged) {
  ResetGaugeOffViperJob(user);
}

// 0x1540A48 throws Energy Vortex only at full charge
LONEMS_SKILL_USE_GATE(SkillId::kInfighterEnergyVortex) {
  if (!IsEnergyFull(user.buffs().temporary_stats())) {
    return kNotFullyCharged;
  }
  return std::nullopt;
}

LONEMS_ATTACK_GATE(SkillId::kBuccaneerHedgehogBuster) {
  return GateFullCharge(user);
}

LONEMS_ATTACK_GATE(SkillId::kBuccaneerStaticThumper1015) {
  return GateFullCharge(user);
}

LONEMS_ATTACK_GATE(SkillId::kViperDoubleBlast) { return GateFullCharge(user); }

LONEMS_ATTACK_GATE(SkillId::kViperDragonStrike1019) {
  return GateFullCharge(user);
}

LONEMS_ATTACK_GATE(SkillId::kViperOctopunchOutrage) {
  return GateFullCharge(user);
}

LONEMS_ATTACK_GATE(SkillId::kViperPowerUnity1052) {
  return GateFullCharge(user);
}

LONEMS_SKILL_HANDLER(SkillId::kInfighterKnuckleBooster) {
  ApplyWeaponBooster(user, skill, level);
}

// Its text: Weapon ATT +indiePad, Accuracy +indieAcc
LONEMS_SKILL_BUFF(SkillId::kInfighterDarkClarity,
                  {CharacterTemporaryStat::kIndiePAD,
                   wz::SkillField::kIndiePad},
                  {CharacterTemporaryStat::kIndieACC,
                   wz::SkillField::kIndieAcc})

// Its text: x% of max HP and MP every w seconds
LONEMS_SKILL_EVENT(SkillId::kInfighterPerseverance, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead()) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms < user.skills().skill_values().Get(skill.skill_id(),
                                                kPerseveranceReadyValue)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kPerseveranceReadyValue,
      now_ms + (int64_t{std::max(data.w(), 1)} * util::kMillisPerSecond));
  const character::CharacterStat& stat = user.character_data().character_stat();
  const int32_t hp =
      std::min(user.stat().basic_stat().mhp * data.x() / util::kPercent32,
               user.stat().basic_stat().mhp - stat.hp);
  if (hp > 0) {
    user.stat().IncHp(hp);
  }
  const int32_t mp =
      std::min(user.stat().basic_stat().mmp * data.x() / util::kPercent32,
               user.stat().basic_stat().mmp - stat.mp);
  if (mp > 0) {
    user.stat().IncMp(mp);
  }
}

}  // namespace lonems::game::skill

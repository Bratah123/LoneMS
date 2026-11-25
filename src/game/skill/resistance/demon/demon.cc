#include "game/skill/resistance/demon/demon.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/character/character_data.h"
#include "game/combat/combat.h"
#include "game/constants/job/demon_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using job::Job;

constexpr std::array kDemonLashSkills = {
    SkillId::kDSlayerDemonLash,
    SkillId::kUnknownDSlayerSkill1006,
    SkillId::kUnknownDSlayerSkill1007,
    SkillId::kUnknownDSlayerSkill1008,
};
// One kill orb, the extra Max Fury orb and the Curse of Fury orb
constexpr size_t kMaxFuryOrbsPerMob = 3;

[[nodiscard]] int32_t Roll(const field::Field& field, const int32_t low,
                           const int32_t high) {
  util::Rng* rng = field.rng();
  return rng == nullptr ? low : rng->NextInt(low, high);
}

[[nodiscard]] combat::ForceAtomInfo MakeFuryOrb(const field::Field& field,
                                                const bool job4,
                                                const bool boss) {
  int32_t inc = job4 ? constants::kFuryOrbIncJob4 : constants::kFuryOrbIncJob;
  if (boss) {
    inc = job4 ? constants::kFuryOrbIncBoss4 : constants::kFuryOrbIncBoss;
  }
  return combat::ForceAtomInfo{
      .inc = inc,
      .first_impact = Roll(field, constants::kFuryOrbFirstImpactMin,
                           constants::kFuryOrbFirstImpactMax),
      .second_impact = constants::kFuryOrbSecondImpact,
      .angle =
          Roll(field, constants::kFuryOrbAngleMin, constants::kFuryOrbAngleMax),
      .start_delay = constants::kFuryOrbStartDelay,
  };
}

void RepairBaseMaxFury(user::User& user) {
  if (user.character_data().character_stat().max_mp !=
      constants::kDemonSlayerBaseMaxFury) {
    user.stat().SetBaseMaxMp(constants::kDemonSlayerBaseMaxFury);
  }
}

}  // namespace

bool IsDemonLashSkill(const int32_t skill_id) {
  return std::ranges::contains(kDemonLashSkills,
                               static_cast<SkillId>(skill_id));
}

void IncFury(user::User& user, const int32_t amount) {
  if (amount != 0) {
    user.stat().IncMp(amount);
  }
}

LONEMS_JOB_EVENT(JobScope::Predicate(job::IsDSlayerJob),
                 JobEvent::kEnterField) {
  RepairBaseMaxFury(user);
}

LONEMS_JOB_EVENT(JobScope::Predicate(job::IsDSlayerJob),
                 JobEvent::kJobChanged) {
  RepairBaseMaxFury(user);
}

// CUserLocal::Jump 0x14C549B sends the up-up jump on CP 229 like a flash jump
LONEMS_SKILL_HANDLER(SkillId::kUnknownDSlayerJrSkill183) {}

// get_doublejump_skill_id 0xC6C7F0 for a demon-born job
LONEMS_SKILL_HANDLER(SkillId::kUnknownDSlayerJrSkill184) {}

// TryDoingWings 0x14AB180: a plain CP 229 with no temporary stat
LONEMS_SKILL_HANDLER(SkillId::kUnknownDSlayerJrSkill186) {}

// Every Demon Slayer holds its link original, so it carries the fury orbs
LONEMS_SKILL_EVENT(SkillId::kDSlayerJrFuryUnleashed,
                   SkillEvent::kAttackDamaging) {
  const int32_t job = user.character_data().character_stat().job;
  field::Field* field = user.field();
  if (field == nullptr || user.dead() || !job::IsDSlayerJob(job) ||
      job == job::JobId(Job::kDSlayerJr)) {
    return;
  }
  const SkillEventData::AttackDamaging& attack = event.attack_damaging;
  if (attack.targets.empty()) {
    return;
  }
  const bool job4 = job == job::JobId(Job::kDSlayer4);
  const bool lash = IsDemonLashSkill(attack.skill_id);
  const int32_t boss_bonus = skill.GetLevelData(level).x();
  bool max_fury_orb = false;
  if (lash) {
    const stat::LearnedSkill max_fury =
        user.skills().GetLearnedSkill(SkillIdValue(SkillId::kDSlayer3MaxFury));
    max_fury_orb =
        max_fury.learned() && RollSkillProp(*field, max_fury.data().prop());
  }
  bool curse = false;
  const stat::LearnedSkill curse_of_fury = user.skills().GetLearnedSkill(
      SkillIdValue(SkillId::kDSlayerJrCurseOfFury));
  if (curse_of_fury.learned() &&
      RollSkillProp(*field, curse_of_fury.data().prop())) {
    curse = true;
    user.stat().IncHp(
        static_cast<int32_t>(int64_t{user.stat().basic_stat().mhp} *
                             curse_of_fury.data().x() / util::kPercent));
  }
  const auto now = std::chrono::steady_clock::now();
  const auto first_hit = std::ranges::find_if(
      attack.targets, [](const SkillEventData::AttackDamagingTarget& target) {
        return target.damage > 0;
      });
  const uint32_t first_hit_mob =
      first_hit != attack.targets.end() ? first_hit->mob_id : 0;
  for (const SkillEventData::AttackDamagingTarget& target : attack.targets) {
    if (target.damage <= 0) {
      continue;
    }
    const bool killed = target.damage >= target.hp;
    size_t orbs = 0;
    if (lash || killed) {
      ++orbs;
    }
    if (max_fury_orb && target.mob_id == first_hit_mob) {
      ++orbs;
    }
    if (curse && killed) {
      ++orbs;
    }
    if (orbs == 0) {
      continue;
    }
    std::array<combat::ForceAtomInfo, kMaxFuryOrbsPerMob> atoms{};
    for (size_t index = 0; index < orbs; ++index) {
      atoms[index] = MakeFuryOrb(*field, job4, target.boss);
    }
    const int32_t value =
        (job4 ? constants::kFuryOrbValueJob4 : constants::kFuryOrbValueJob) +
        (target.boss ? boss_bonus : 0);
    user.force_atom().IssueOwnerForceAtoms(
        SkillIdValue(SkillId::kDSlayerJrFuryUnleashed),
        combat::ForceAtomType::kDemonFury, target.mob_id,
        std::span(atoms).first(orbs), value, now);
  }
}

LONEMS_SKILL_EVENT(SkillId::kDSlayerJrFuryUnleashed,
                   SkillEvent::kForceAtomArrived) {
  IncFury(user, event.force_atom_arrived.value);
}

bool HitAny(const combat::AttackResult& result) {
  return std::ranges::any_of(result.target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0;
                             });
}

}  // namespace lonems::game::skill

#include <algorithm>
#include <cstdint>

#include "game/character/job.h"
#include "game/combat/calc_damage.h"
#include "game/combat/damage_branch.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using character::Job;
using mob::MobStatFlag;
using skill::SkillId;
using Cts = stat::CharacterTemporaryStat;

namespace {

// 0xD3075F / 0xD307AC test these bits of SpiritLink n
constexpr int32_t kSpiritLinkCriticalRateBit = 0x2;
constexpr int32_t kSpiritLinkCriticalDamageBit = 0x1;

}  // namespace

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPCriticalPassive, 0xD2FC5A) {
  if (context.MobStatusValue(MobStatFlag::kStun) == 0) {
    return;
  }
  const LearnedSkill stun_mastery =
      context.Skill(SkillId::kBuccaneerStunMastery);
  if (!stun_mastery.learned()) {
    return;
  }
  const wz::SkillLevelData data = stun_mastery.data();
  context.critical_rate =
      util::AddWrapped(context.critical_rate, std::clamp(data.prop(), 0, 100));
  context.critical_min = util::AddWrapped(context.critical_min, data.damage());
}

// Ahoy Mateys' crew: bit 2 adds critical rate, bit 1 critical damage
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPCriticalSetup, 0xD30710) {
  const int32_t crew = context.TemporaryValue(Cts::kSpiritLink);
  if (crew <= 0 || context.TemporaryReason(Cts::kSpiritLink) !=
                       skill::SkillIdValue(SkillId::kCaptainAhoyMateys)) {
    return;
  }
  const LearnedSkill mateys = context.Skill(SkillId::kCaptainAhoyMateys);
  if (!mateys.learned()) {
    return;
  }
  const wz::SkillLevelData data = mateys.data();
  if ((crew & kSpiritLinkCriticalRateBit) != 0) {
    context.critical_rate =
        util::AddWrapped(context.critical_rate, std::clamp(data.s(), 0, 100));
  }
  if ((crew & kSpiritLinkCriticalDamageBit) != 0) {
    const int32_t damage = std::clamp(data.z(), 0, 100);
    context.critical_min = util::AddWrapped(context.critical_min, damage);
    context.critical_max = util::AddWrapped(context.critical_max, damage);
  }
}

// Typhoon Crush ignores the whole defense with chance x
LONEMS_DAMAGE_BRANCH_JOB(DamageBranchStep::kPBeforeDefense, 0xD320B7,
                         JobScope::Exact(Job::kViper)) {
  if (context.skip_defense || context.defense <= 0.0) {
    return;
  }
  const LearnedSkill typhoon = context.Skill(SkillId::kViperTyphoonCrush);
  if (!typhoon.learned()) {
    return;
  }
  const double chance = static_cast<double>(typhoon.data().x());
  if (chance >= context.Roll(0.0, 100.0)) {
    context.defense = 0.0;
  }
}

// The Starlines read the damage of the highest Starline the user learned
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamage, 0xD3219C,
                           SkillId::kJettStarlineOne,
                           SkillId::kJett2StarlineTwo,
                           SkillId::kJett3StarlineThree) {
  const wz::SkillEntry* entry =
      wz::SkillInfo::Get().GetSkill(context.skill.skill_id);
  const int32_t four = context.Skill(SkillId::kJett4StarlineFour).level;
  const int32_t three = context.Skill(SkillId::kJett3StarlineThree).level;
  const int32_t two = context.Skill(SkillId::kJett2StarlineTwo).level;
  int32_t damage = 0;
  if (four > 0) {
    damage = DamageBranchContext::LevelData(entry, four).damage_tw4();
  } else if (three > 0) {
    damage = DamageBranchContext::LevelData(entry, three).damage_tw3();
  } else if (two > 0) {
    damage = DamageBranchContext::LevelData(entry, two).damage_tw2();
  }
  if (damage > 0) {
    context.skill_damage = damage;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageChain, 0xD32367,
                           SkillId::kJett4BackupBeatdown) {
  if (context.attack.key_down > 0) {
    context.skill_damage = context.skill.data.y();
  }
}

// sub_D08120: Parrotargetting on the mob its GuidedBullet marked
LONEMS_DAMAGE_BRANCH_UNPORTED(0xD32F7C) {
  return user.skills != nullptr && user.temporary_stats != nullptr &&
         user.skills
             ->GetSkill(skill::SkillIdValue(SkillId::kCaptainParrotargetting))
             .learned() &&
         user.temporary_stats->IsSet(Cts::kGuidedBullet);
}

}  // namespace lonems::game::combat

#include <algorithm>
#include <cstdint>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using skill::SkillId;
using Cts = stat::CharacterTemporaryStat;

namespace {

// 0xD33837 skips this SpiritLink reason, an id Skill.wz lacks
constexpr int32_t kUnknownJettSpiritLinkReason = 5720010;

SkillId ToSkillId(const int32_t id) { return static_cast<SkillId>(id); }

}  // namespace

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPCriticalPassive, 0xD2F32D,
                         Cts::kUnityOfPower) {
  const int32_t count = context.TemporaryValue(Cts::kUnityOfPower);
  if (count <= 0) {
    return;
  }
  const int32_t extra = util::MulWrapped(
      count,
      context.SkillData(ToSkillId(context.TemporaryReason(Cts::kUnityOfPower)))
          .x());
  context.critical_min = util::AddWrapped(context.critical_min, extra);
  context.critical_max = util::AddWrapped(context.critical_max, extra);
}

// SecondaryStat::GetIndieTempStatValue 0xD07DF0: the ring's IndieCr is the rate
LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPCriticalSetup, 0xD30925,
                         Cts::kIndieCr) {
  if (context.user.temporary_stats == nullptr) {
    return;
  }
  for (const stat::TemporaryStatEntry& entry :
       context.user.temporary_stats->entries()) {
    if (entry.stat == Cts::kIndieCr &&
        entry.reason ==
            skill::SkillIdValue(SkillId::kCommonCriticalShiftRing)) {
      if (entry.value > 0) {
        context.critical_rate = entry.value;
      }
      return;
    }
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPLineBegin, 0xD30CCE,
                           SkillId::kCommonLiberateTheCollapsingRune1429) {
  // dbl_1AEC280, the share of a boss's max HP the rune deals
  constexpr double kBossHpRate = 0.1;
  const int32_t max_hp = context.mob.max_hp;
  const int32_t damage =
      context.mob.boss
          ? util::TruncateToInt32(static_cast<double>(max_hp) * kBossHpRate)
          : max_hp;
  context.EndLine(util::TruncateToInt32(
      GetStarForceDamageRate(context.attack.star_force_class) *
      static_cast<double>(damage)));
}

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPBeforeDarkness, 0xD30E95,
                         Cts::kIgnorePImmune) {
  if (context.TemporaryValue(Cts::kIgnorePImmune) != 0) {
    context.skip_darkness_roll = true;
  }
}

// is_ignore_pcounter_skill 0xCE0B60 below 10000000
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPBeforeDarkness, 0xD30EB9,
                           SkillId::kAssassinAssassinMark12,
                           SkillId::kNightLordNightLordMark19,
                           SkillId::kWizardFirePoisonIgnite,
                           SkillId::kPaladinSmiteShield,
                           SkillId::kUnknownHunterSkill10,
                           SkillId::kBowMasterEnchantedQuiver17,
                           SkillId::kCannonShooter4RollingRainbow) {
  if (skill::IsMarkOfNightLordSkill(context.skill.skill_id) &&
      !context.Skill(ToSkillId(context.skill.skill_id)).learned()) {
    return;
  }
  context.skip_darkness_roll = true;
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterDarkness, 0xD311E5,
                           SkillId::kCommon2FuryOfMars) {
  // dbl_1B0B070 is 0.01f widened, which turns the HP percent and y into rates
  constexpr double kFraction = static_cast<double>(0.01F);
  if (!context.mob.template_boss) {
    return;
  }
  const int32_t hp = util::TruncateToInt32(
      static_cast<double>(context.mob.hp_percent) * kFraction *
      static_cast<double>(context.mob.max_hp));
  const int32_t damage =
      util::TruncateToInt32(static_cast<double>(context.skill.data.y()) *
                            kFraction * static_cast<double>(hp));
  context.EndLine(std::max(damage, 1));
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPAfterHit, 0xD31450,
                           SkillId::kCommonMonsterTrap) {
  context.EndLine(0);
}

LONEMS_DAMAGE_BRANCH_SKILL(
    DamageBranchStep::kPAfterFixDamage, 0xD316EC, SkillId::kCrusaderRush,
    SkillId::kKnightRush, SkillId::kDragonKnightRush,
    SkillId::kDual1TornadoSpin, SkillId::kDual2SlashStorm,
    SkillId::kDual3FlyingAssaulter, SkillId::kDual4BloodyStorm,
    SkillId::kJettVortexJump, SkillId::kBuccaneerSpiralAssault,
    SkillId::kUnknownJett2Skill1012, SkillId::kJett3SpacialShift,
    SkillId::kUnknownJett3Skill23, SkillId::kUnknownJett3Skill24,
    SkillId::kUnknownJett3Skill25, SkillId::kUnknownJett3Skill26,
    SkillId::kJett3StarlineThree, SkillId::kJett4StarlineFour,
    SkillId::kCommon2HitokiriStrike, SkillId::kCommon2FalconDive) {
  context.SkipRandom();
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageBonus, 0xD32802,
                           SkillId::kCommon2GunpowderBlossomUltimateRange,
                           SkillId::kCommon2GunpowderBlossomMysteriousBurst) {
  if (context.skill.level > 0) {
    context.critical_rate = std::clamp(context.skill.data.cr(), 0, 100);
  }
}

// The keydown gauge, which a few keydown skills read as nX instead
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPKeyDown, 0xD32EDE) {
  // 0xD32EEE: a full gauge deals 100%, a tap 10%
  constexpr int32_t kGaugeRange = 90;
  constexpr int32_t kGaugeBase = 10;
  const int32_t key_down = context.attack.key_down;
  if (key_down == 0 ||
      context.UsedSkillIsAny(
          {SkillId::kABurster4SoulResonance, SkillId::kDAvenger3VitalityVeil,
           SkillId::kSoulFighter4StyxCrossing1052,
           SkillId::kDragonKnightLaManchaSpear, SkillId::kJett4BackupBeatdown,
           SkillId::kNightWalker4ShadowStitch})) {
    return;
  }
  const int32_t max_gauge_time = skill::GetMaxGaugeTime(context.skill.skill_id);
  if (max_gauge_time == 0) {
    return;
  }
  const int32_t gauge = util::AddWrapped(
      util::MulWrapped(kGaugeRange, key_down) / max_gauge_time, kGaugeBase);
  context.damage =
      static_cast<double>(gauge) / util::kPercentDouble * context.damage;
}

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPDamageRate, 0xD33820,
                         Cts::kSpiritLink) {
  if (context.TemporaryValue(Cts::kSpiritLink) <= 0) {
    return;
  }
  const int32_t reason = context.TemporaryReason(Cts::kSpiritLink);
  if (reason == skill::SkillIdValue(SkillId::kCaptainAhoyMateys) ||
      reason == kUnknownJettSpiritLinkReason) {
    return;
  }
  context.damage_rate = util::AddWrapped(
      context.damage_rate, context.SkillData(ToSkillId(reason)).damage());
}

// CUserRemote::IsRemoteRush 0xD028C0 picks the rush skills Mark applies to
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPDamageRateBonus, 0xD33B90,
                           SkillId::kUnknownCommon2Skill1067) {
  context.damage_rate = util::AddWrapped(
      context.damage_rate, context.TemporaryValue(Cts::kShikigamiHaunting));
}

// BossWaitingLinesBuff of a boss party buff, only on its targetMob mobs
LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPDamageRateBonus, 0xD33C9E,
                         Cts::kBossWaitingLinesBuff) {
  const int32_t reason = context.TemporaryReason(Cts::kBossWaitingLinesBuff);
  const bool boss_party_buff =
      (reason >= skill::SkillIdValue(SkillId::kCommonBossPartyBuff1535) &&
       reason <= skill::SkillIdValue(SkillId::kCommonBossPartyBuff1547)) ||
      reason == skill::SkillIdValue(SkillId::kCommonBossPartyBuff1634);
  if (!boss_party_buff) {
    return;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(reason);
  if (entry == nullptr || !std::ranges::binary_search(
                              entry->target_mobs(), context.mob.template_id)) {
    return;
  }
  context.damage_rate = util::AddWrapped(
      context.damage_rate, context.TemporaryValue(Cts::kBossWaitingLinesBuff));
}

// CSkillInfo::GetAdvancedMaxDamageOverByHyper 0xCE1580: the Limit Break cap
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPCap, 0xD34105,
                           SkillId::kCrossbowMasterSnipe,
                           SkillId::kShadowerAssassinate1014,
                           SkillId::kShadowerAssassinate1016) {
  // dbl_1B09600, the lowest cap a Limit Break gives
  constexpr double kLimitBreakMinCap = 50000000.0;
  const SkillId limit_break = context.UsedSkillIs(SkillId::kCrossbowMasterSnipe)
                                  ? SkillId::kCrossbowMasterSnipeLimitBreak
                                  : SkillId::kShadowerAssassinateLimitBreak;
  if (context.Skill(ToSkillId(context.skill.skill_id)).level <= 0) {
    return;
  }
  const LearnedSkill learned = context.Skill(limit_break);
  if (!learned.learned()) {
    return;
  }
  const double cap =
      std::max(static_cast<double>(DamageBranchContext::DamageOver(
                   learned.entry, learned.data())),
               kLimitBreakMinCap);
  context.cap = std::max(context.cap, cap);
}

}  // namespace lonems::game::combat

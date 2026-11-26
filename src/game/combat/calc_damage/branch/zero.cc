#include <algorithm>
#include <cstdint>

#include "game/combat/calc_damage/damage_branch.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"

namespace lonems::game::combat {

using mob::MobStatFlag;
using skill::SkillId;
using stat::CharacterTemporaryStat;

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPCriticalPassive, 0xD2FAD2,
                         CharacterTemporaryStat::kTimeFastABuff) {
  const int32_t level =
      context.TemporaryValue(CharacterTemporaryStat::kTimeFastABuff);
  if (level > 0) {
    context.critical_rate +=
        DamageBranchContext::SkillDataAt(SkillId::kZeroJrDoubletimeRecon, level)
            .x();
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPCriticalSetup, 0xD30888) {
  if (context.user.zero_beta) {
    return;
  }
  const LearnedSkill critical_bind = context.Skill(SkillId::kZero4CriticalBind);
  if (!critical_bind.learned() ||
      context.MobStatusValue(MobStatFlag::kFreeze) <= 0 ||
      context.MobStatusReason(MobStatFlag::kFreeze) !=
          skill::SkillIdValue(SkillId::kZero4CriticalBind)) {
    return;
  }
  const int32_t rate = critical_bind.data().x();
  if (rate > 0) {
    context.critical_rate += std::min(rate, 100);
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPLineBegin, 0xD30BF9,
                           SkillId::kZero3AdvancedBladeTempestDrawIn) {
  context.EndLine(0);
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamage, 0xD32336,
                           SkillId::kZeroJrShadowRain) {
  constexpr int32_t kShadowRainFinalHitFirstLine = 7;
  if (context.line >= kShadowRainFinalHitFirstLine) {
    context.skill_damage = context.skill.data.y();
    context.skip_skill_damage_chain = true;
  }
}

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPDamageRateBonus, 0xD33BF4,
                         CharacterTemporaryStat::kTimeFastBBuff) {
  const int32_t level =
      context.TemporaryValue(CharacterTemporaryStat::kTimeFastBBuff);
  if (level > 0) {
    context.damage_rate += DamageBranchContext::SkillDataAt(
                               SkillId::kZeroJrDoubletimeCombat, level)
                               .x();
  }
}

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPDamageRateBonus, 0xD33C57,
                         CharacterTemporaryStat::kQuickDraw) {
  const int32_t value =
      context.TemporaryValue(CharacterTemporaryStat::kQuickDraw);
  if (value > 1) {
    context.damage_rate += value;
  }
}

}  // namespace lonems::game::combat

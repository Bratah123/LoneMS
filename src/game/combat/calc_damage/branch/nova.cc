#include <cstdint>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"

namespace lonems::game::combat {

using skill::SkillId;
using stat::CharacterTemporaryStat;

LONEMS_DAMAGE_BRANCH_CTS(DamageBranchStep::kPBeforeDarkness, 0xD30E36,
                         CharacterTemporaryStat::kMorph) {
  const int32_t reason =
      context.TemporaryReason(CharacterTemporaryStat::kMorph);
  if (reason == skill::SkillIdValue(SkillId::kKaiser3FinalForm) ||
      reason == skill::SkillIdValue(SkillId::kKaiser4FinalForm) ||
      reason == skill::SkillIdValue(SkillId::kKaiser4FinalTrance)) {
    context.skip_darkness_roll = true;
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageChain, 0xD32399,
                           SkillId::kABurster4SoulSeekerExpert) {
  const LearnedSkill seeker = context.Skill(SkillId::kABurster3SoulSeeker1007);
  if (!seeker.learned()) {
    return;
  }
  // The client multiplies in 32 bits, so the product wraps
  const auto product = static_cast<int32_t>(int64_t{seeker.data().damage()} *
                                            context.skill.data.x());
  context.skill_damage = product / 100;
}

// is_Trinity 0x4A19E0
LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamageChain, 0xD32437,
                           SkillId::kABurster4Trinity,
                           SkillId::kABurster4Trinity2Hits,
                           SkillId::kABurster4Trinity3Hits) {
  const LearnedSkill extra =
      context.Skill(SkillId::kABurster4TrinityExtraStrike);
  if (extra.learned()) {
    context.skill_damage += extra.data().x();
  }
}

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPDamageRate, 0xD335BC,
                           SkillId::kABurster4Trinity,
                           SkillId::kABurster4Trinity2Hits,
                           SkillId::kABurster4Trinity3Hits) {
  const int32_t stacks =
      context.TemporaryValue(CharacterTemporaryStat::kTrinity);
  if (stacks > 0) {
    context.damage_rate += stacks;
  }
}

}  // namespace lonems::game::combat

#include "game/combat/calc_damage/damage_branch.h"
#include "game/skill/skill_id.h"

namespace lonems::game::combat {

using skill::SkillId;

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamage, 0xD322E2,
                           SkillId::kBeastTamerFortFollowUp) {
  if (context.line == 1) {
    context.skill_damage = context.skill.data.x();
  }
}

}  // namespace lonems::game::combat

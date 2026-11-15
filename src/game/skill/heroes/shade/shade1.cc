#include "game/combat/attack_handler.h"
#include "game/skill/heroes/shade/shade.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"

namespace lonems::game::skill {

// DoActiveAddAttackAfterSkill 0x1557A76 melees 25000001 with no cost check
LONEMS_ATTACK_HANDLER(SkillId::kHidden1SwiftStrike) {
  OpenShadeChain(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kHidden1SwiftStrike2ndHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kHidden1FlashFist) {
  OpenShadeChain(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kHidden1FlashFist2ndHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

// is_doublejump_skill 0xC6C4C4: the client jumps, the CP 229 pays the cost
LONEMS_SKILL_HANDLER(SkillId::kHidden1VulpesLeap) {}

}  // namespace lonems::game::skill

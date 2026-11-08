#include "game/skill/skill_id.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"

namespace lonems::game::skill {

// CSummoned::Init 0xD617A8 throws a move ability 6 summon at speed u
LONEMS_SUMMONED_TYPE(SkillId::kZero2ThrowingWeapon,
                     summoned::MoveAbility::kFixVMove,
                     summoned::AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kZero2AdvancedThrowingWeapon,
                     summoned::MoveAbility::kFixVMove,
                     summoned::AssistType::kAttack);

}  // namespace lonems::game::skill

#include "game/skill/cygnus/soul_fighter/soul_fighter.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// Under Equinox a stance cast moves only the pose, the stats stay Equinox's
LONEMS_SKILL_HANDLER(SkillId::kSoulFighter2FallingMoon) {
  if (IsEquinoxActive(user)) {
    SetPoseOnly(user, Pose::kFallingMoon, PoseChange::kWithAction);
    return;
  }
  ApplyStance(user, Pose::kFallingMoon, PoseChange::kWithAction);
}

LONEMS_SKILL_BUFF(SkillId::kSoulFighter2DivineHand,
                  {stat::CharacterTemporaryStat::kIndiePAD,
                   wz::SkillField::kIndiePad})

// DoActiveSkill_WeaponBooster(30, 40), Booster n the skill's x
LONEMS_SKILL_HANDLER(SkillId::kSoulFighter2SoulSpeed) {
  ApplyWeaponBooster(user, skill, level);
}

}  // namespace lonems::game::skill

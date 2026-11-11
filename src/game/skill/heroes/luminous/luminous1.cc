#include <span>

#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kLuminousLightSpeed) {
  SkillEventData teleported;
  teleported.teleported = {.skill_id = skill.skill_id(),
                           .from_x = user.position().x,
                           .from_y = user.position().y};
  RunSkillEvents(user, SkillEvent::kTeleported, teleported);
}

LONEMS_SKILL_HANDLER(SkillId::kLuminousManaWell) {
  const stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieMMPR,
                             skill.GetLevelData(level).indie_mmp_r(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

}  // namespace lonems::game::skill

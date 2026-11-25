#include "game/character/character_data.h"
#include "game/constants/job/luminous_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/skill/heroes/luminous/luminous.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "user/stat/user_stat.h"
#include "user/user.h"

namespace lonems::game::skill {

LONEMS_SKILL_EVENT(SkillId::kLuminousJrFlashBlink, SkillEvent::kFieldTick) {
  if (JobOf(user) != job::JobId(job::Job::kLuminousJr) || user.dead() ||
      user.field() == nullptr ||
      user.field()->field_id() != constants::kLuminousSealFieldId) {
    return;
  }
  const int32_t missing_mp =
      user.stat().basic_stat().mmp - user.character_data().character_stat().mp;
  if (missing_mp > 0) {
    user.stat().IncMp(missing_mp);
  }
}

LONEMS_SKILL_USE_GATE(SkillId::kLuminousJrSunfire) {
  return CheckLarknessSwitch(user, LarknessMode::kSunfire);
}

LONEMS_SKILL_USE_GATE(SkillId::kLuminousJrEclipse) {
  return CheckLarknessSwitch(user, LarknessMode::kEclipse);
}

LONEMS_SKILL_HANDLER(SkillId::kLuminousJrSunfire) {
  SwitchLarknessMode(user, LarknessMode::kSunfire);
}

LONEMS_SKILL_HANDLER(SkillId::kLuminousJrEclipse) {
  SwitchLarknessMode(user, LarknessMode::kEclipse);
}

LONEMS_SKILL_USE_GATE(SkillId::kLuminousJrChangeLightDarkMode) {
  return "the mode key sends Sunfire or Eclipse";
}

LONEMS_SKILL_HANDLER(SkillId::kLuminousJrFlashBlink) {
  SkillEventData teleported;
  teleported.teleported = {.skill_id = skill.skill_id(),
                           .from_x = user.position().x,
                           .from_y = user.position().y};
  RunSkillEvents(user, SkillEvent::kTeleported, teleported);
}

}  // namespace lonems::game::skill

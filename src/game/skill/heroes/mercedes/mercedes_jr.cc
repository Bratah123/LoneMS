#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/character/character_data.h"
#include "game/combat/attack_handler.h"
#include "game/constants/job/mercedes_constants.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"

namespace lonems::game::skill {

LONEMS_SKILL_EVENT(SkillId::kMercedesJrElvenHealing, SkillEvent::kFieldTick) {
  const auto& character = user.character_data().character_stat();
  if (!job::IsMercedesJob(character.job) || character.hp <= 0) {
    return;
  }
  const int64_t now = util::NowSteadyMillis();
  const int64_t next = user.skills().skill_values().Get(skill.skill_id(), 0);
  if (next > now) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), 0,
      now + std::chrono::duration_cast<std::chrono::milliseconds>(
                constants::kElvenHealingInterval)
                .count());
  if (next == 0) {
    return;
  }
  const int64_t rate = skill.GetLevelData(level).x();
  if (character.hp < user.stat().basic_stat().mhp) {
    user.stat().IncHp(util::ClampToInt32(user.stat().basic_stat().mhp * rate /
                                         util::kPercent));
  }
  if (character.mp < user.stat().basic_stat().mmp) {
    user.stat().IncMp(util::ClampToInt32(user.stat().basic_stat().mmp * rate /
                                         util::kPercent));
  }
}

LONEMS_SKILL_HANDLER(SkillId::kUnknownMercedesJrSkill1181) {}

LONEMS_ATTACK_HANDLER(SkillId::kUnknownMercedesJrSkill1166) {
  const mob::MobTemporaryStatEntry stun{.stat = mob::MobStatFlag::kStun,
                                        .value = kSkillMobStatusActive,
                                        .reason = request.skill_id,
                                        .expire = {}};
  SetHitMobStatus(user, result, std::span(&stun, 1),
                  MobStatusRoll{.prop = skill.prop(), .seconds = skill.time()});
}

}  // namespace lonems::game::skill

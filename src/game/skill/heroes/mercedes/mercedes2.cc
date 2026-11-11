#include <array>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "user/user.h"

namespace lonems::game::skill {

namespace {

// BasicStat::SetFrom 0xD2431C skips SpiritLink rates for reason 23101003
constexpr int32_t kSpiritSurgeLinkValue = 1;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kMercedes2DualBowgunsBoost) {
  ApplyWeaponBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMercedes2SpiritSurge) {
  const auto now = stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kSpiritLink,
                             kSpiritSurgeLinkValue, skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kCriticalBuff,
                             skill.GetLevelData(level).x(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_ATTACK_HANDLER(SkillId::kUnknownMercedes2Skill1007) {
  const auto rush =
      user.GetLearnedSkill(SkillIdValue(SkillId::kMercedes2RisingRush));
  if (!rush.learned()) {
    return;
  }
  const mob::MobTemporaryStatEntry toss{.stat = mob::MobStatFlag::kRiseByToss,
                                        .value = rush.data().x(),
                                        .reason = request.skill_id,
                                        .expire = {}};
  SetHitMobStatus(
      user, result, std::span(&toss, 1),
      MobStatusRoll{.prop = kSkillPropAlways, .seconds = skill.x()});
}

}  // namespace lonems::game::skill

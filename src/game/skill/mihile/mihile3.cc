#include <array>
#include <chrono>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kMichael3RadiantCharge) {
  const stat::TemporaryStatEntry charge =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             skill.GetLevelData(level).indie_dam_r(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&charge, 1));
}

// No client code reads 51120043-51120045, the handler adds their keys
LONEMS_SKILL_HANDLER(SkillId::kMichael3EnduringSpirit) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const wz::SkillLevelData preparation =
      GetLearnedData(user, SkillId::kMichael4EnduringSpiritPreparation);
  const int32_t duration_ms = util::ClampToInt32(
      (static_cast<int64_t>(data.time()) +
       LearnedValue(user, SkillId::kMichael4EnduringSpiritPersist,
                    &wz::SkillLevelData::time)) *
      util::kMillisPerSecond32);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kIndiePDDR,
          data.x() + LearnedX(user, SkillId::kMichael4EnduringSpiritSteelSkin),
          skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR,
                             data.y() + preparation.y(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR,
                             data.z() + preparation.z(), skill, level, now),
  };
  for (stat::TemporaryStatEntry& entry : entries) {
    entry.duration_ms = duration_ms;
    entry.expire = now + std::chrono::milliseconds(duration_ms);
  }
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_EVENT(SkillId::kMichael3SelfRecovery, SkillEvent::kFieldTick) {
  TickSelfRecovery(user, skill, level);
}

// String.wz hch: a boss is stunned at hcProp for hcTime seconds
LONEMS_ATTACK_HANDLER(SkillId::kMichael3RadiantBuster) {
  mob::MobTemporaryStatEntry stun;
  stun.stat = mob::MobStatFlag::kStun;
  stun.value = kSkillMobStatusActive;
  stun.reason = request.skill_id;
  SetHitMobStatus(user, result, std::span(&stun, 1),
                  MobStatusRoll{.prop = skill.prop(),
                                .seconds = skill.time(),
                                .boss_prop = skill.hc_prop(),
                                .boss_seconds = skill.hc_time()});
}

}  // namespace lonems::game::skill

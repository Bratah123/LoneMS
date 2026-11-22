#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/constants/job/xenon_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/xenon/xenon.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// 30020232's SkillValues: the last fill tick, then the last hit charge roll
constexpr size_t kSupplyFillTickValue = 0;
constexpr size_t kSupplyHitChargeValue = 1;
// One unit per fill tick and per passed hit roll, from the skill's text
constexpr int32_t kSupplyChargeUnit = 1;
// UpdateBoosterLayer 0x144D6D0 and the attack refusals test n for nonzero
constexpr int32_t kLibertyBoostersFlying = 1;
// StartFriends 0x57EB90 compares NewFlying extra0 only with 112110005
constexpr int32_t kNoXenonFlyingExtra = 0;
// DecodeForLocal kLocalAfterIndie u32 -> SS+9552, NewFlying's only extra
constexpr size_t kNewFlyingExtra = 0;

// Its text: a prop chance of one unit when hit or evading, twice a second
void RollSupplyHitCharge(user::User& user, const wz::SkillEntry& skill,
                         const int32_t level) {
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || user.dead()) {
    return;
  }
  const int32_t id = skill.skill_id();
  const int64_t now = util::NowSteadyMillis();
  const int64_t last =
      user.skills().skill_values().Get(id, kSupplyHitChargeValue);
  if (last > 0 &&
      now - last < constants::kSurplusSupplyHitChargeInterval.count()) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(id, kSupplyHitChargeValue, now);
  if (RollSkillProp(*field, skill.GetLevelData(level).prop())) {
    ChargeSurplusSupply(user, kSupplyChargeUnit);
  }
}

}  // namespace

// Its text: one unit every z s. The client has no fill timer of its own
LONEMS_SKILL_EVENT(SkillId::kResHybridJrSupplySurplus, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead() || user.field() == nullptr) {
    return;
  }
  const int64_t interval =
      int64_t{skill.GetLevelData(level).z()} * util::kMillisPerSecond;
  if (interval <= 0) {
    return;
  }
  const int32_t id = skill.skill_id();
  const int64_t now = util::NowSteadyMillis();
  const int64_t last =
      user.skills().skill_values().Get(id, kSupplyFillTickValue);
  if (last > 0 && now - last < interval) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(id, kSupplyFillTickValue, now);
  if (last > 0) {
    ChargeSurplusSupply(user, kSupplyChargeUnit);
  }
}

LONEMS_SKILL_EVENT(SkillId::kResHybridJrSupplySurplus, SkillEvent::kHit) {
  if (event.hit.mob_id != 0 && event.hit.damage > 0) {
    RollSupplyHitCharge(user, skill, level);
  }
}

LONEMS_SKILL_EVENT(SkillId::kResHybridJrSupplySurplus,
                   SkillEvent::kMobHitMissed) {
  RollSupplyHitCharge(user, skill, level);
}

// The cap follows the job. An advancement keeps the count, !job may clamp it
LONEMS_JOB_EVENT(JobScope::Predicate(job::IsXenonJob), JobEvent::kJobChanged) {
  SetSurplusSupply(user, GetSurplusSupply(user));
}

// A recast arrives as CP 230 (DoActiveSkill 0x154D174), which ends it
LONEMS_SKILL_HANDLER(SkillId::kResHybridJrLibertyBoosters) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry flying =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNewFlying,
                             kLibertyBoostersFlying, skill, level, now);
  flying.extra[kNewFlyingExtra] = kNoXenonFlyingExtra;
  flying.duration_ms = skill.GetLevelData(level).x() * util::kMillisPerSecond32;
  flying.expire = now + std::chrono::milliseconds(flying.duration_ms);
  user.buffs().SetTemporaryStat(std::span(&flying, 1));
}

}  // namespace lonems::game::skill

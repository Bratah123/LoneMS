#ifndef LONEMS_USER_MOB_SKILL_VICTIM_STATE_H_
#define LONEMS_USER_MOB_SKILL_VICTIM_STATE_H_

#include <chrono>
#include <cstdint>

namespace lonems::user {

using MobSkillVictimClock = std::chrono::steady_clock;

struct PendingOnekill {
  uint32_t mob_object_id = 0;
  MobSkillVictimClock::time_point deadline;
};

struct LapidificationState {
  int32_t level = 0;
  int32_t phase = 0;
  MobSkillVictimClock::time_point started;
  MobSkillVictimClock::time_point expire;
};

struct VenomSnakeState {
  int32_t level = 0;
  MobSkillVictimClock::time_point next_tick;
  MobSkillVictimClock::time_point expire;
};

struct UserBombState {
  int32_t level = 0;
  MobSkillVictimClock::time_point explode_at;
};

}  // namespace lonems::user

#endif

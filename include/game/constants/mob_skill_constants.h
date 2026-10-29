#ifndef LONEMS_GAME_CONSTANTS_MOB_SKILL_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_MOB_SKILL_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// Mob.wz info/skill entries one template may use. The data holds at most 19
inline constexpr size_t kMaxMobSkillSlots = 32;

// Percent of next-attack requests a non-boss mob turns into a skill command
inline constexpr int32_t kMobSkillCommandChance = 20;

// A command the client never casts expires, so the mob can get another
inline constexpr std::chrono::seconds kMobSkillCommandTimeout{10};

// How late a cooldown may be against the client's clock when a cast arrives
inline constexpr std::chrono::milliseconds kMobSkillCastSlack{500};

// How often Mob.wz mpRecovery is added to a mob's MP
inline constexpr std::chrono::seconds kMobMpRecoveryInterval{10};

// The chance in percent a MobSkill.img level with no prop lands
inline constexpr int32_t kDefaultMobSkillProp = 100;

// Users one cast affects at most when its level has no count
inline constexpr size_t kMaxMobDiseaseTargets = 6;

// Mobs one area buff or heal reaches at most
inline constexpr size_t kMaxMobSkillMobTargets = 32;

// HP thresholds one behavior may declare
inline constexpr size_t kMaxMobHpThresholds = 8;

// Behavior actions one channel holds between drains
inline constexpr size_t kMaxQueuedMobActions = 64;

// Behavior actions one drain applies. The rest are dropped and logged
inline constexpr size_t kMaxMobActionsPerDrain = 256;

// MobStat entries one SetMobStats action carries
inline constexpr size_t kMaxMobActionStats = 4;

// Ids one behavior context query returns
inline constexpr size_t kMaxMobBehaviorTargets = 32;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_MOB_SKILL_CONSTANTS_H_

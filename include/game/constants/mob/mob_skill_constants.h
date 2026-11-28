#ifndef LONEMS_GAME_CONSTANTS_MOB_MOB_SKILL_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_MOB_MOB_SKILL_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace lonems::game::constants {

// Mob.wz info/skill entries one template may use. The data holds at most 19
inline constexpr size_t kMaxMobSkillSlots = 32;

// Percent of next-attack requests a non-boss mob turns into a skill command
inline constexpr int32_t kMobSkillCommandChance = 20;

// A command the client never casts expires, so the mob can get another
inline constexpr std::chrono::seconds kMobSkillCommandTimeout{10};

// How late a cooldown may be against the client's clock when a cast arrives
inline constexpr std::chrono::milliseconds kMobSkillCastSlack{500};
inline constexpr int32_t kFieldWideMobSkillReach = 1 << 20;
inline constexpr std::chrono::seconds kDazzleFirstCastDelay{5};

// How often Mob.wz mpRecovery is added to a mob's MP
inline constexpr std::chrono::seconds kMobMpRecoveryInterval{10};
// How often Mob.wz hpRecovery is added to a damaged mob's HP
inline constexpr std::chrono::seconds kMobHpRecoveryInterval{10};

// The chance in percent a MobSkill.img level with no prop lands
inline constexpr int32_t kDefaultMobSkillProp = 100;

// CUserLocal::Update 0x1526600 deals mob skill poison every 1000 ms
inline constexpr std::chrono::milliseconds kPoisonTickInterval{1000};

// Users one cast affects at most when its level has no count
inline constexpr size_t kMaxMobDiseaseTargets = 6;

// Users one field holds restrained by MobSkill 162 at once
inline constexpr size_t kMaxUserRestraints = 8;
inline constexpr int32_t kMaxUserRestraintHits = 100;
// The least time between two counted CP 628 of one attacker on one user
inline constexpr std::chrono::milliseconds kUserRestraintHitInterval{300};

// Mobs one area buff or heal reaches at most
inline constexpr size_t kMaxMobSkillMobTargets = 32;

// Users one cast or behavior selector considers at most
inline constexpr size_t kMaxMobSkillUserTargets = 32;

// Warps a field holds for its manager between two runs
inline constexpr size_t kMaxPendingFieldWarps = 32;

// HP thresholds one behavior may declare
inline constexpr size_t kMaxMobHpThresholds = 8;

// Behavior actions one channel holds between drains
inline constexpr size_t kMaxQueuedMobActions = 64;

// Behavior actions one drain applies. The rest are dropped and logged
inline constexpr size_t kMaxMobActionsPerDrain = 256;

// MobStat entries one SetMobStats action carries
inline constexpr size_t kMaxMobActionStats = 4;

// MobStat entries one cast sets on each target, both counters for 145
inline constexpr size_t kMaxMobSkillPlanStats = 2;

// Ids one behavior context query returns
inline constexpr size_t kMaxMobBehaviorTargets = 32;

// The counter prob every mob sends: the client then counters every time
inline constexpr int32_t kMobCounterProb = 100;

// The aggro rank every mob sends: nonzero would turn the client's counters off
inline constexpr int32_t kMobAggroRank = 0;

// Mobs one summon cast spawns at most (Mob.wz lists at most 12)
inline constexpr size_t kMaxMobSkillPlanSummons = 16;

// Live summons of one caster when its summon level sets no limit
inline constexpr int32_t kDefaultMobSummonLimit = 50;

// How far from a self destruction mob a CP 646 sender may stand
inline constexpr int32_t kMobSelfDestructRangeX = 600;
inline constexpr int32_t kMobSelfDestructRangeY = 400;
// How far apart, on the server, the two mobs of a CP 647 pair may stand
inline constexpr int32_t kMobCollisionGroupRangeX = 300;
inline constexpr int32_t kMobCollisionGroupRangeY = 200;

// How far apart two mobs may stand when a CP 645 says their bodies met
inline constexpr int32_t kMobTouchMobRangeX = 400;
inline constexpr int32_t kMobTouchMobRangeY = 300;
// How far apart two mobs may stand when a CP 648 says an attack landed
inline constexpr int32_t kMobAttackMobRangeX = 1000;
inline constexpr int32_t kMobAttackMobRangeY = 600;
// CMob::Update 0xAEE9E0 waits sub_AA7920 between CP 645s of a non-escort mob
inline constexpr std::chrono::milliseconds kMobTouchMobInterval{1500};
// CMob::SetDamagedByMob 0xAE1410 waits this long between CP 648s per victim
inline constexpr std::chrono::milliseconds kMobAttackMobInterval{2000};
inline constexpr std::chrono::milliseconds kMobAttackEscortInterval{1500};
// Network jitter a mob-on-mob hit may arrive early by against the interval
inline constexpr std::chrono::milliseconds kMobHitByMobSlack{300};

// Mob deaths due on one field tick (removeAfter, self destruction)
inline constexpr size_t kMaxMobRemovalsPerTick = 64;
// Mobs whose burns tick in one field update, the rest tick the next update
inline constexpr size_t kMaxBurningMobsPerTick = 64;

// Actions one encounter queues before more are refused
inline constexpr size_t kMaxQueuedEncounterActions = 64;

// Encounter actions one drain applies
inline constexpr size_t kMaxEncounterActionsPerDrain = 256;

inline constexpr size_t kMaxVampDeathBindings = 8;
inline constexpr size_t kMaxExchangeSummons = 16;
inline constexpr int32_t kMaxVampDeathGaugeMillis =
    std::numeric_limits<int16_t>::max();
inline constexpr size_t kMaxExchangeSleepersPerTick = 16;
inline constexpr size_t kMaxBuffStageMobsPerDeath = 32;
inline constexpr int32_t kOnekillScreenDamageX = 999999;
inline constexpr size_t kMaxUserExplodeTargets = 32;
inline constexpr std::chrono::milliseconds kDarkTornadoTickMinInterval{900};
inline constexpr int32_t kFireBombBodyInflate = 50;
inline constexpr std::chrono::milliseconds kFireBombTickMinMs{900};
inline constexpr std::chrono::milliseconds kForcedMobAttackWindow{3000};
inline constexpr std::chrono::milliseconds kForcedMobSkillWindow{3000};
inline constexpr int32_t kAreaAttackSlackPx = 50;
inline constexpr std::chrono::milliseconds kAreaAttackSlack{500};
inline constexpr size_t kMaxPendingMobAreaAttacks = 64;
inline constexpr uint32_t kSmartMobNoticeDefaultType = 0;
inline constexpr uint32_t kSmartMobNoticeShowNow = 0;
inline constexpr uint32_t kUnknownSmartMobNoticeUnused = 0;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_MOB_MOB_SKILL_CONSTANTS_H_

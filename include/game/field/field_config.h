#ifndef LONEMS_GAME_FIELD_FIELD_CONFIG_H_
#define LONEMS_GAME_FIELD_FIELD_CONFIG_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace lonems::game::field {

// The gen index of a mob that no Map.wz life entry respawns
inline constexpr uint32_t kNoMobGen = std::numeric_limits<uint32_t>::max();

// A field's foothold area counts as at least this wide and high for capacity
inline constexpr int64_t kMinMobCapacityWidth = 800;
inline constexpr int64_t kMinMobCapacityHeight = 600;
// Square pixels per mob a field holds with one user, at mobRate 1
inline constexpr int64_t kMobCapacityArea = 128'000;
// A full field holds this many times the mobs of a field with one user
inline constexpr int32_t kMobCapacityMaxFactor = 2;
// Users as a percent of the minimum capacity, past which the capacity rises
inline constexpr int64_t kMobCapacityRiseStartPercent = 50;
// Users as a percent of the minimum capacity, where it reaches the maximum
inline constexpr int64_t kMobCapacityFullPercent = 200;
// How often a field refills its mobTime 0 lives when Map.wz sets no interval
inline constexpr std::chrono::milliseconds kDefaultCreateMobInterval{7000};
// The shortest refill interval a mob spawn rate above 1 may leave
inline constexpr std::chrono::milliseconds kMinScaledCreateMobInterval{500};
// How much earlier than its start an Effect.wz scene's CP 85 is accepted
inline constexpr std::chrono::milliseconds kReservedTransferSlack{1000};
// UTC hours that start the day and the night for Map.wz useDay / useNight
inline constexpr int32_t kDayStartHour = 6;
inline constexpr int32_t kNightStartHour = 18;

// Live field instances a channel holds at once
inline constexpr size_t kMaxFieldInstances = 512;
// Members an instance admits
inline constexpr size_t kMaxFieldInstanceMembers = 30;
// How long an instance with no user inside stays open for a re-entry
inline constexpr std::chrono::seconds kFieldInstanceEmptyGrace{30};
// No instance lives longer, whatever its script or time limit says
inline constexpr std::chrono::hours kFieldInstanceMaxLifetime{2};
// Instances one character may create in a row before it has to wait
inline constexpr std::chrono::seconds kFieldInstanceCreateInterval{3};
// Timers one instance holds at once
inline constexpr size_t kMaxFieldInstanceTimers = 16;
// A script spawns no mob into a field that already holds this many
inline constexpr size_t kMaxSpawnedMobsPerField = 200;
// The most mobs one spawnMobs call places
inline constexpr int32_t kMaxScriptSpawnMobs = 50;
// Events an instance hands to its owner in one field tick
inline constexpr size_t kMaxFieldInstanceEventsPerTick = 256;
// How far from a reactor a user may stand to hit or click it
inline constexpr int32_t kReactorReachX = 300;
inline constexpr int32_t kReactorReachY = 200;
// Hits one reactor takes at most this often, from any user
inline constexpr std::chrono::milliseconds kMinReactorHitInterval{200};
inline constexpr std::chrono::milliseconds kMaxReactorHitDelay{1000};
// One user's clicks on one reactor are taken at most this often
inline constexpr std::chrono::milliseconds kReactorClickInterval{300};
// Named Map.wz objs a field remembers a script-set state for
inline constexpr size_t kMaxFieldObjectStates = 32;
// A user's drop is matched to item drop reactors this long after it shows
inline constexpr std::chrono::milliseconds kReactorFindItemDelay{1000};
// Drops one field holds waiting for that match
inline constexpr size_t kMaxPendingFindItems = 64;
// Reactor scripts item drops queue in one field until the manager runs them
inline constexpr size_t kMaxPendingReactorScripts = 16;
// Mob death scripts kills queue in one field until the manager runs them
inline constexpr size_t kMaxPendingMobScripts = 16;
// Reactors a script may place in one field (never respawned)
inline constexpr size_t kMaxScriptedReactors = 32;
// Obstacle atoms one LP 415 carries
inline constexpr size_t kMaxObstacleAtomsPerPacket = 32;
inline constexpr size_t kMaxLiveObtacleAtoms = 256;
inline constexpr int64_t kObtacleAtomAccelerationMs = 1000;
inline constexpr int64_t kObtacleAtomExpirySlackMs = 2000;
inline constexpr size_t kMaxObtacleAtomCollisions = 64;
inline constexpr size_t kMaxDebuffObjs = 16;
inline constexpr int64_t kDebuffObjRepeatReportMs = 3000;
inline constexpr int32_t kDebuffObjContactSlackPx = 60;
inline constexpr int64_t kDebuffObjOneShotTailMs = 30;
inline constexpr size_t kMaxTaggedObjectsPerField = 64;
inline constexpr size_t kMaxRecentLtrbDamageSkills = 8;
inline constexpr std::chrono::milliseconds kLtrbDamageHitWindow{5000};
inline constexpr size_t kMaxLtrbDamageHitUsers = 32;
inline constexpr size_t kMaxRecentSelfDestructs = 16;
inline constexpr std::chrono::milliseconds kRecentSelfDestructWindow{2000};
inline constexpr size_t kMaxLaserHitStamps = 32;
inline constexpr std::chrono::milliseconds kDebuffAreaReportMinInterval{400};

static_assert(kMobCapacityMaxFactor >= 1);
static_assert(kMobCapacityRiseStartPercent >= 0 &&
              kMobCapacityRiseStartPercent < kMobCapacityFullPercent);
static_assert(kDefaultCreateMobInterval.count() > 0);
static_assert(0 <= kDayStartHour && kDayStartHour < kNightStartHour &&
              kNightStartHour <= 24);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_CONFIG_H_

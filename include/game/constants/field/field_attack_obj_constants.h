#ifndef LONEMS_GAME_CONSTANTS_FIELD_FIELD_ATTACK_OBJ_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_FIELD_FIELD_ATTACK_OBJ_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// Field attack objects one field may hold at once, every owner together
inline constexpr size_t kMaxFieldAttackObjs = 32;

// A CP 549 may come this often. The client waits 3000 ms, less arrival jitter
inline constexpr std::chrono::milliseconds kMinArrowPlaterObjRequestInterval{
    2500};

// The Map.wz fieldAttackObj rows one field drives at once
inline constexpr size_t kMaxPlacedFieldAttackObjs = 16;
// UI.wz UIWindow4.img/aimBox2DUI/95001002/timer/info/totalTime, in seconds
inline constexpr std::chrono::seconds kAimBox2DTimerTotalTime{30};
// The aim buff outlasts the client's own timer, whose expiry fires a shot
inline constexpr std::chrono::seconds kAimBox2DBuffSlack{5};
// Etc.wz FieldAttackObjInfo.img/2/afterDesc frames: 500 + 2000 + 500 ms
inline constexpr std::chrono::milliseconds kAirplaneAfterDescTime{3000};
// A cannon shot may come this much sooner than subTime, for arrival jitter
inline constexpr std::chrono::milliseconds kAimBox2DShotIntervalSlack{300};
// How far past its Skill.wz reach a cannon ball may start
inline constexpr int32_t kAimBox2DBodyStartSlack = 30;
// How long a cannon ball may still hit, though Skill.wz time is 9000000
inline constexpr std::chrono::seconds kAimBox2DBodyLife{10};
// The harpoon's sealed mobs one field remembers at once
inline constexpr size_t kMaxSealedMobs = 32;

// How far from its owner's server position a CP 549 may place an object
inline constexpr int32_t kArrowPlaterObjPlaceSlackX = 200;
inline constexpr int32_t kArrowPlaterObjPlaceSlackY = 150;

// The CP 256 bodies one field attack object may relay in each window
inline constexpr uint32_t kMaxB2BodiesPerWindow = 20;
inline constexpr std::chrono::seconds kB2BodyWindow{1};

// How far from its object a CP 256 body may start (Box2DObjThough: 50, 40)
inline constexpr int32_t kMaxB2BodyOffsetX = 100;
inline constexpr int32_t kMaxB2BodyOffsetY = 100;
// MakePhysicalShape 0x1533D30 starts a shell 80 px ahead of a walking user
inline constexpr int32_t kMaxBroadsideBodyOffsetX = 250;
// MakePhysicalShape starts a Monkey Fury barrel 97 px ahead and 77 px up
inline constexpr int32_t kMaxMonkeyFuryBodyOffsetX = 150;
inline constexpr int32_t kMaxMonkeyFuryBodyOffsetY = 120;
// CUser::GetShootDelay 0x140EDE0: a shot's body follows it by its action delay
inline constexpr std::chrono::milliseconds kShotBodyAfterShotWindow{2500};

// Box2DObjThough 0x878110 density, friction, restitution -> CP 256 fixture
inline constexpr uint16_t kArrowBlasterBodyDensity = 30;
inline constexpr uint16_t kArrowBlasterBodyFriction = 0;
inline constexpr uint16_t kArrowBlasterBodyRestitution = 0;
// MakePhysicalShape 0x1533D30 caps a held arrow's friction and restitution
inline constexpr uint16_t kMaxHeldArrowBodyFixture = 10;

// The largest CP 256 velocity part relayed, either sign
inline constexpr int32_t kMaxB2BodyVelocity = 2000;
// Both senders aim (x, y) and keep its length, less the fast sqrt's error
inline constexpr int32_t kB2BodySpeedSquaredSlackPercent = 10;

// Live CP 256 bodies kept per owner and per field for their box attacks
inline constexpr size_t kMaxLiveB2BodiesPerOwner = 40;
inline constexpr size_t kMaxLiveB2Bodies = 512;
// A box attack may name a body this long after its tTime ran out
inline constexpr std::chrono::milliseconds kB2BodyAttackSlack{1000};
// How far a body may fly per second from its CP 256 point, in pixels
inline constexpr int64_t kMaxB2BodyTravelPerSecond = 2500;
inline constexpr int64_t kB2BodyTravelSlack = 200;

// How far a Hypogram box or orb may start from where its summon stands
inline constexpr int32_t kSummonedBodySlack = 50;
// The summon CP 256 requests one sender may make in each kB2BodyWindow
inline constexpr uint32_t kMaxSummonedBodiesPerWindow = 20;
// The (receiver, summon) body sets one field remembers at once
inline constexpr size_t kMaxSummonedBodySets = 256;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_FIELD_FIELD_ATTACK_OBJ_CONSTANTS_H_

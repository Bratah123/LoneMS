#ifndef LONEMS_GAME_CONSTANTS_FIELD_ATTACK_OBJ_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_FIELD_ATTACK_OBJ_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// Field attack objects one field may hold at once, every owner together
inline constexpr size_t kMaxFieldAttackObjs = 32;

// A CP 549 may come this often. The client waits 3000 ms, less arrival jitter
inline constexpr std::chrono::milliseconds kMinArrowPlaterObjRequestInterval{
    2500};

// How far from its owner's server position a CP 549 may place an object
inline constexpr int32_t kArrowPlaterObjPlaceSlackX = 200;
inline constexpr int32_t kArrowPlaterObjPlaceSlackY = 150;

// The CP 256 bodies one field attack object may relay in each window
inline constexpr uint32_t kMaxB2BodiesPerWindow = 20;
inline constexpr std::chrono::seconds kB2BodyWindow{1};

// How far from its object a CP 256 body may start (Box2DObjThough: 50, 40)
inline constexpr int32_t kMaxB2BodyOffsetX = 100;
inline constexpr int32_t kMaxB2BodyOffsetY = 100;

// Box2DObjThough 0x878110 density, friction, restitution -> CP 256 fixture
inline constexpr uint16_t kArrowBlasterBodyDensity = 30;
inline constexpr uint16_t kArrowBlasterBodyFriction = 0;
inline constexpr uint16_t kArrowBlasterBodyRestitution = 0;

// The largest CP 256 velocity part relayed, either sign
inline constexpr int32_t kMaxB2BodyVelocity = 2000;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_FIELD_ATTACK_OBJ_CONSTANTS_H_

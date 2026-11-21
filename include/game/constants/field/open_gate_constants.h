#ifndef LONEMS_GAME_CONSTANTS_FIELD_OPEN_GATE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_FIELD_OPEN_GATE_CONSTANTS_H_

#include <cstddef>
#include <cstdint>

#include "game/constants/skill/skill_constants.h"

namespace lonems::game::constants {

// The most Open Gates one field holds, so its tick and LP 851 burst stay short
inline constexpr size_t kMaxOpenGatesPerField = 64;
// How far apart one owner's two gates may stand, the skill text's limit
inline constexpr int32_t kMaxOpenGateDistance = 1500;
// DoActiveSkill_OpenGate 0x153B1E9 passes 50 to CPortalList::FindPortal
inline constexpr int32_t kOpenGatePortalClearance = 50;
// CPortalList::FindPortal 0xBD6310 reaches 50 above and below the portal
inline constexpr int32_t kOpenGatePortalHalfHeight = 50;
// COpenGatePool::TryEnterOpenGate 0xBA1DFA gate rect half sizes
inline constexpr int32_t kOpenGateHalfWidth = 20;
inline constexpr int32_t kOpenGateHalfHeight = 50;
// How far outside a gate's rect a CP 344 requester's server position may lie
inline constexpr int32_t kOpenGateEnterSlack = kTownPortalEnterSlack;
// KMST HandleUpKeyDown 0x190D275 teleports to the gate's y less this
inline constexpr int32_t kOpenGateArrivalRise = 10;
// DoActiveSkill_OpenGate 0x153B330: a Tank mech casts this far ahead
inline constexpr int32_t kOpenGateTankForward = 47;
// DoActiveSkill_OpenGate 0x153B35A snaps the point to a foothold this near
inline constexpr int32_t kOpenGateFootholdSnap = 80;
// How far past the client's cast point rules the point may lie from the user
inline constexpr int32_t kOpenGateCastSlack = kCastPointSlack;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_FIELD_OPEN_GATE_CONSTANTS_H_

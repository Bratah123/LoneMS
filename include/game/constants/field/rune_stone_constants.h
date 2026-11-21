#ifndef LONEMS_GAME_CONSTANTS_FIELD_RUNE_STONE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_FIELD_RUNE_STONE_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// A field without a stone gets one after a random time in this range
inline constexpr std::chrono::minutes kRuneStoneSpawnDelayMin{5};
inline constexpr std::chrono::minutes kRuneStoneSpawnDelayMax{10};
// Time after a liberated rune before the same character may use another
inline constexpr std::chrono::minutes kRuneStoneCooltime{15};
// Wait after a failed or timed out arrow prompt
inline constexpr std::chrono::seconds kRuneStoneRetryDelay{3};
// How long the arrow prompt may take. The client's pose repeats for 11 s
inline constexpr std::chrono::seconds kRuneStonePromptTime{10};
// A success sooner than this after LP 636 is not four key presses
inline constexpr std::chrono::milliseconds kRuneStoneMinPromptTime{400};
// How long after LP 702 the rune attack is accepted
inline constexpr std::chrono::seconds kRuneStoneAttackWindow{5};
// How far below the field's lowest mob level a character may be
inline constexpr int32_t kRuneStoneLevelGap = 10;
// Reach around the stone, past the client's rect grown by 60 / 30 / 50 px
inline constexpr int32_t kRuneStoneUseRangeX = 150;
inline constexpr int32_t kRuneStoneUseRangeY = 150;
// How far the screen center a rune attack sends may be from the user
inline constexpr int32_t kRuneStoneCenterReachX = 1024;
inline constexpr int32_t kRuneStoneCenterReachY = 768;
// How far a stone stays from the ends of the floor it stands on
inline constexpr int32_t kRuneStoneEdgeMargin = 40;
// Steepest floor a stone stands on, its rise per 100 px of run
inline constexpr int32_t kRuneStoneMaxSlopePercent = 100;
// Stones per field. OnRuneStoneAppear 0xC3B730 m_aRST has no empty slot
inline constexpr size_t kRuneStoneSlots = 1;
// How far from a ladder or rope's x a user without a foothold is on it
inline constexpr int32_t kRuneStoneLadderSlackX = 10;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_FIELD_RUNE_STONE_CONSTANTS_H_

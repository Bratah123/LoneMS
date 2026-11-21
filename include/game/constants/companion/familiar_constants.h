#ifndef LONEMS_GAME_CONSTANTS_COMPANION_FAMILIAR_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_COMPANION_FAMILIAR_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// CFamiliar::MoveAction2RawAction 0x7381B0: stand is action >> 1 == 2
inline constexpr uint8_t kFamiliarStandAction = 4;
// Fatigue one accepted CP 525 / 526 adds
inline constexpr uint32_t kFamiliarFatiguePerAttack = 1;
// LP 519 goes out at most this often while fatigue rises
inline constexpr std::chrono::milliseconds kFamiliarFatigueSendInterval{5000};
// How long a registered familiar stays, 0 never expires
inline constexpr std::chrono::milliseconds kFamiliarFriendshipDuration{0};

// A familiar path may end this far from its owner's server position
inline constexpr int32_t kFamiliarMaxOwnerDistanceX = 600;
inline constexpr int32_t kFamiliarMaxOwnerDistanceY = 300;
// The server position trails a moving familiar and a moving mob
inline constexpr int32_t kFamiliarAttackReachSlackX = 200;
inline constexpr int32_t kFamiliarAttackReachSlackY = 100;

// CP 525 arrives at most this often
inline constexpr std::chrono::milliseconds kMinFamiliarSingleAttackInterval{
    300};
// A CP 526 or 527 may come this much before its interval
inline constexpr std::chrono::milliseconds kFamiliarSkillIntervalSlack{500};
inline constexpr std::chrono::milliseconds kFamiliarPassiveSlack{1000};
// CP 241 is taken at most this often
inline constexpr std::chrono::milliseconds kFamiliarRenameInterval{2000};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_COMPANION_FAMILIAR_CONSTANTS_H_

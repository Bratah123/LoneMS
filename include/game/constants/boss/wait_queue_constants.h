#ifndef LONEMS_GAME_CONSTANTS_BOSS_WAIT_QUEUE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_WAIT_QUEUE_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>

#include "game/constants/boss/giant_boss_constants.h"

namespace lonems::game::constants {

inline constexpr std::chrono::seconds kWaitQueueMatchTime{5};
inline constexpr std::chrono::seconds kWaitQueueReadyTime{30};
inline constexpr std::chrono::seconds kWaitQueueTickInterval{1};

inline constexpr uint8_t kWaitQueueSpawnPortal = 0;
inline constexpr uint8_t kDoorToZakumGatePortal = 1;
inline constexpr int32_t kBottomOfTheTempleField = 105100100;
inline constexpr int32_t kDoorToZakumField = 211042300;
inline constexpr int32_t kRootAbyssField = 105200000;
inline constexpr int32_t kRanmaruNormalLobby = 807300100;
inline constexpr int32_t kRanmaruHardLobby = 807300200;
inline constexpr int32_t kHieizanTemplePlazaField = 811000999;

struct WaitQueueDestination {
  uint32_t waiting_queue_id = 0;
  int32_t field_id = 0;
  uint8_t portal = kWaitQueueSpawnPortal;
};

inline constexpr std::array kWaitQueueDestinations{
    WaitQueueDestination{.waiting_queue_id = 1,
                         .field_id = kBottomOfTheTempleField},
    WaitQueueDestination{.waiting_queue_id = 2,
                         .field_id = kDoorToZakumField,
                         .portal = kDoorToZakumGatePortal},
    WaitQueueDestination{.waiting_queue_id = 3,
                         .field_id = kDoorToZakumField,
                         .portal = kDoorToZakumGatePortal},
    WaitQueueDestination{.waiting_queue_id = 4,
                         .field_id = kDoorToZakumField,
                         .portal = kDoorToZakumGatePortal},
    WaitQueueDestination{.waiting_queue_id = 5, .field_id = 240050400},
    WaitQueueDestination{.waiting_queue_id = 6, .field_id = 240050400},
    WaitQueueDestination{.waiting_queue_id = 7, .field_id = 262030000},
    WaitQueueDestination{.waiting_queue_id = 8, .field_id = 262030000},
    WaitQueueDestination{.waiting_queue_id = 9, .field_id = kRootAbyssField},
    WaitQueueDestination{.waiting_queue_id = 10, .field_id = kRootAbyssField},
    WaitQueueDestination{.waiting_queue_id = 11, .field_id = kRootAbyssField},
    WaitQueueDestination{.waiting_queue_id = 12, .field_id = kRootAbyssField},
    WaitQueueDestination{.waiting_queue_id = 13, .field_id = kRootAbyssField},
    WaitQueueDestination{.waiting_queue_id = 14, .field_id = kRootAbyssField},
    WaitQueueDestination{.waiting_queue_id = 15, .field_id = kRootAbyssField},
    WaitQueueDestination{.waiting_queue_id = 16, .field_id = kRootAbyssField},
    WaitQueueDestination{.waiting_queue_id = 17, .field_id = 211070000},
    WaitQueueDestination{.waiting_queue_id = 18, .field_id = 211070000},
    WaitQueueDestination{.waiting_queue_id = 19, .field_id = 272020110},
    WaitQueueDestination{.waiting_queue_id = 20, .field_id = 272020110},
    WaitQueueDestination{.waiting_queue_id = 21, .field_id = 401060399},
    WaitQueueDestination{.waiting_queue_id = 22, .field_id = 401060000},
    WaitQueueDestination{.waiting_queue_id = 23, .field_id = 401060000},
    WaitQueueDestination{.waiting_queue_id = 24, .field_id = 270050000},
    WaitQueueDestination{.waiting_queue_id = 25, .field_id = 270050000},
    WaitQueueDestination{.waiting_queue_id = 26, .field_id = 271040000},
    WaitQueueDestination{.waiting_queue_id = 27, .field_id = 240050400},
    WaitQueueDestination{.waiting_queue_id = 28, .field_id = 350060300},
    WaitQueueDestination{.waiting_queue_id = 103,
                         .field_id = kGiantBossMemories},
    WaitQueueDestination{.waiting_queue_id = 104,
                         .field_id = kRanmaruNormalLobby},
    WaitQueueDestination{.waiting_queue_id = 105,
                         .field_id = kHieizanTemplePlazaField},
    WaitQueueDestination{.waiting_queue_id = 109,
                         .field_id = kRanmaruHardLobby},
};

}  // namespace lonems::game::constants

#endif

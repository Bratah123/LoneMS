#ifndef LONEMS_GAME_CONSTANTS_BOSS_WAIT_QUEUE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_WAIT_QUEUE_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// How long the oldest waiter waits for others before its group goes alone
inline constexpr std::chrono::seconds kWaitQueueMatchTime{20};
// How long a matched group has to answer the SP 11164 YesNo
inline constexpr std::chrono::seconds kWaitQueueReadyTime{30};
inline constexpr std::chrono::seconds kWaitQueueTickInterval{1};

// The spawn point sp every destination field has
inline constexpr uint8_t kWaitQueueSpawnPortal = 0;
// 211042300 portal 1 ps00, the Zakum gate next to Adobis
inline constexpr uint8_t kDoorToZakumGatePortal = 1;
inline constexpr int32_t kDoorToZakumField = 211042300;

// Where a BossParty.img waitingQueueID sends its group
struct WaitQueueDestination {
  uint32_t waiting_queue_id = 0;
  int32_t field_id = 0;
  uint8_t portal = kWaitQueueSpawnPortal;
};

// Each field's mapMark matches the boss. A line without one is refused
inline constexpr std::array kWaitQueueDestinations{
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
};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_BOSS_WAIT_QUEUE_CONSTANTS_H_

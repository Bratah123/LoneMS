#ifndef LONEMS_GAME_CONSTANTS_JOB_HAYATO_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_HAYATO_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// Map.wz 807100000 Honnou-ji Eastern Wall, the first field of the prologue
inline constexpr uint32_t kHayatoStartFieldId = 807100000;
// Npc.wz conditions show the Sengoku NPCs to a Hayato by its state 2
inline constexpr uint16_t kHayatoMarkerQuest = 57101;
// 41001001's String.wz text: its MP cost is paid every second it holds
inline constexpr std::chrono::milliseconds kStanceDrainInterval{1000};
// How long a Counterattack CP 105 and its countered CP 111 may lie apart
inline constexpr std::chrono::milliseconds kCounterattackTicketWindow{1000};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_HAYATO_CONSTANTS_H_

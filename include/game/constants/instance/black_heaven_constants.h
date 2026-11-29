#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_BLACK_HEAVEN_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_BLACK_HEAVEN_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

inline constexpr uint8_t kBlockbusterBlackHeavenStream = 0;
inline constexpr uint8_t kBlockbusterActCount = 6;
inline constexpr uint16_t kBlockbusterActQuestBase = 33120;
inline constexpr int32_t kBlockbusterActNpc = 1540447;
inline constexpr int32_t kBlockbusterHubField = 913050010;
inline constexpr std::chrono::seconds kBlockbusterRequestGap{2};
inline constexpr uint16_t kBlackHeavenStoryQuest = 33130;
inline constexpr uint16_t kBlackHeavenStoryStartQuest = 33127;
inline constexpr int32_t kStoryLotusEntryField = 350060160;
inline constexpr int32_t kStoryLotusEasyEntryField = 350060220;

}

#endif

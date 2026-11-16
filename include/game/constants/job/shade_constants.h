#ifndef LONEMS_GAME_CONSTANTS_JOB_SHADE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_SHADE_CONSTANTS_H_

#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// Temple of Time 927030050, the tutorial hub (eunwol_tuto_illust)
inline constexpr int32_t kShadeStartFieldId = 927030050;
// 38000 Curse Your Human Legs, the first quest of the Shade line
inline constexpr uint16_t kShadeLineFirstQuest = 38000;
// 38004 Blessings of the Fox God teaches Fox Trot and Spirit Bond 1
inline constexpr uint16_t kShadeFoxGodQuest = 38004;
// 38997 Spiritual Power 2 asks the player to cast Fox Trot
inline constexpr uint16_t kShadeFoxTrotLessonQuest = 38997;
// 38997's end demand reads this record, which no client request writes
inline constexpr uint16_t kShadeFoxTrotUsedRecord = 38999;
inline constexpr std::string_view kShadeFoxTrotUsedValue = "1";

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_SHADE_CONSTANTS_H_

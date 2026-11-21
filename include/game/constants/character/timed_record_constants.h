#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_TIMED_RECORD_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_TIMED_RECORD_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

inline constexpr size_t kMaxTimedRecordKeyLength = 48;
inline constexpr size_t kMaxTimedRecords = 256;
inline constexpr int32_t kDaysPerTimedRecordWeek = 7;
inline constexpr std::chrono::weekday kEpochWeekday = std::chrono::Thursday;
inline constexpr int32_t kMaxTimedRecordResetHour = 23;

}  // namespace lonems::game::constants

#endif

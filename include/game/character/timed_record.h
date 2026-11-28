#ifndef LONEMS_GAME_CHARACTER_TIMED_RECORD_H_
#define LONEMS_GAME_CHARACTER_TIMED_RECORD_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/character/character_records.h"

namespace lonems::game::character {

enum class TimedRecordPeriod : uint8_t {
  kDay = 0,
  kWeek = 1,
  kLifetime = 2,
  kWindow = 3,
};

struct TimedRecordReset {
  int32_t daily_hour = 0;
  std::chrono::weekday weekly_day = std::chrono::Thursday;
  int32_t weekly_hour = 0;
};

void SetTimedRecordReset(const TimedRecordReset& reset);
[[nodiscard]] const TimedRecordReset& GetTimedRecordReset();

[[nodiscard]] bool IsValidTimedRecordKey(std::string_view key);
[[nodiscard]] bool IsValidTimedRecordPeriod(uint8_t period_kind);

[[nodiscard]] int32_t TimedRecordPeriodIndex(
    TimedRecordPeriod kind, std::chrono::system_clock::time_point now);
[[nodiscard]] std::chrono::system_clock::time_point NextTimedRecordReset(
    TimedRecordPeriod kind, std::chrono::system_clock::time_point now);
[[nodiscard]] bool TimedRecordPeriodResets(TimedRecordPeriod kind);

[[nodiscard]] int32_t OpenTimedRecordWindow(
    std::chrono::system_clock::time_point now, std::chrono::minutes window);
[[nodiscard]] std::chrono::system_clock::time_point TimedRecordWindowEnd(
    const TimedRecord& record);

[[nodiscard]] bool IsLiveTimedRecord(const TimedRecord& record,
                                     std::chrono::system_clock::time_point now);
[[nodiscard]] const TimedRecord* FindLiveTimedRecord(
    const CharacterRecords& records, std::string_view key,
    TimedRecordPeriod kind, std::chrono::system_clock::time_point now);
[[nodiscard]] std::optional<std::chrono::system_clock::time_point>
FindTimedRecordWindowEnd(const CharacterRecords& records, std::string_view key,
                         std::chrono::system_clock::time_point now);
[[nodiscard]] int64_t GetTimedRecord(const CharacterRecords& records,
                                     std::string_view key,
                                     TimedRecordPeriod kind,
                                     std::chrono::system_clock::time_point now);

}  // namespace lonems::game::character

#endif

#include "game/character/timed_record.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string_view>
#include <utility>

#include "game/character/character_records.h"
#include "game/constants/character/timed_record_constants.h"

namespace lonems::game::character {

namespace {

TimedRecordReset& MutableTimedRecordReset() {
  static TimedRecordReset reset;
  return reset;
}

bool IsTimedRecordKeyChar(const char letter) {
  return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') ||
         letter == '_' || letter == '.';
}

std::chrono::days TimedRecordDaysSinceEpoch(
    const std::chrono::system_clock::time_point now, const int32_t reset_hour) {
  return std::chrono::floor<std::chrono::days>(now -
                                               std::chrono::hours(reset_hour))
      .time_since_epoch();
}

std::chrono::days TimedRecordWeeklyOffset() {
  return GetTimedRecordReset().weekly_day - constants::kEpochWeekday;
}

}  // namespace

void SetTimedRecordReset(const TimedRecordReset& reset) {
  MutableTimedRecordReset() = reset;
}

const TimedRecordReset& GetTimedRecordReset() {
  return MutableTimedRecordReset();
}

bool IsValidTimedRecordKey(const std::string_view key) {
  return !key.empty() && key.size() <= constants::kMaxTimedRecordKeyLength &&
         std::ranges::all_of(key, IsTimedRecordKeyChar);
}

bool IsValidTimedRecordPeriod(const uint8_t period_kind) {
  return period_kind == std::to_underlying(TimedRecordPeriod::kDay) ||
         period_kind == std::to_underlying(TimedRecordPeriod::kWeek);
}

int32_t TimedRecordPeriodIndex(
    const TimedRecordPeriod kind,
    const std::chrono::system_clock::time_point now) {
  const TimedRecordReset& reset = GetTimedRecordReset();
  if (kind == TimedRecordPeriod::kWeek) {
    const std::chrono::days shifted =
        TimedRecordDaysSinceEpoch(now, reset.weekly_hour) -
        TimedRecordWeeklyOffset();
    return static_cast<int32_t>(
        std::chrono::floor<std::chrono::weeks>(shifted).count());
  }
  return static_cast<int32_t>(
      TimedRecordDaysSinceEpoch(now, reset.daily_hour).count());
}

std::chrono::system_clock::time_point NextTimedRecordReset(
    const TimedRecordPeriod kind,
    const std::chrono::system_clock::time_point now) {
  const TimedRecordReset& reset = GetTimedRecordReset();
  const int64_t next_index = int64_t{TimedRecordPeriodIndex(kind, now)} + 1;
  if (kind == TimedRecordPeriod::kWeek) {
    return std::chrono::sys_days(
               std::chrono::days(next_index *
                                 constants::kDaysPerTimedRecordWeek) +
               TimedRecordWeeklyOffset()) +
           std::chrono::hours(reset.weekly_hour);
  }
  return std::chrono::sys_days(std::chrono::days(next_index)) +
         std::chrono::hours(reset.daily_hour);
}

bool IsLiveTimedRecord(const TimedRecord& record,
                       const std::chrono::system_clock::time_point now) {
  return IsValidTimedRecordPeriod(record.period_kind) &&
         record.period ==
             TimedRecordPeriodIndex(
                 static_cast<TimedRecordPeriod>(record.period_kind), now);
}

int64_t GetTimedRecord(const CharacterRecords& records,
                       const std::string_view key, const TimedRecordPeriod kind,
                       const std::chrono::system_clock::time_point now) {
  const auto found = std::ranges::find_if(
      records.timed_records, [key](const TimedRecord& record) {
        return record.record_key.view() == key;
      });
  if (found == records.timed_records.end() ||
      found->period_kind != std::to_underlying(kind) ||
      !IsLiveTimedRecord(*found, now)) {
    return 0;
  }
  return found->value;
}

}  // namespace lonems::game::character

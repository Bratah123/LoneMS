#ifndef LONEMS_SERVER_FIELD_CONFIG_H_
#define LONEMS_SERVER_FIELD_CONFIG_H_

#include <chrono>
#include <cstdint>

namespace lonems::server {

// A field's foothold area counts as at least this wide and high for capacity
inline constexpr int64_t kMinMobCapacityWidth = 800;
inline constexpr int64_t kMinMobCapacityHeight = 600;
// Square pixels per mob a field holds with one user, at mobRate 1
inline constexpr int64_t kMobCapacityArea = 128'000;
// A full field holds this many times the mobs of a field with one user
inline constexpr int32_t kMobCapacityMaxFactor = 2;
// Users as a percent of the minimum capacity, past which the capacity rises
inline constexpr int64_t kMobCapacityRiseStartPercent = 50;
// Users as a percent of the minimum capacity, where it reaches the maximum
inline constexpr int64_t kMobCapacityFullPercent = 200;
// How often a field refills its mobTime 0 lives when Map.wz sets no interval
inline constexpr std::chrono::milliseconds kDefaultCreateMobInterval{7000};
// UTC hours that start the day and the night for Map.wz useDay / useNight
inline constexpr int32_t kDayStartHour = 6;
inline constexpr int32_t kNightStartHour = 18;

static_assert(kMobCapacityMaxFactor >= 1);
static_assert(kMobCapacityRiseStartPercent >= 0 &&
              kMobCapacityRiseStartPercent < kMobCapacityFullPercent);
static_assert(kDefaultCreateMobInterval.count() > 0);
static_assert(0 <= kDayStartHour && kDayStartHour < kNightStartHour &&
              kNightStartHour <= 24);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_FIELD_CONFIG_H_

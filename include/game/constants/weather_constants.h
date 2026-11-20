#ifndef LONEMS_GAME_CONSTANTS_WEATHER_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_WEATHER_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// 0x16B4700 case 16 refuses a weather item on this CField+860 bit (318)
inline constexpr int32_t kFieldOptCashWeatherConsumeLimit = 0x4000;
// 0x16B4700 case 16 refuses a weather item in this CField+856 field type
inline constexpr int32_t kNoCashWeatherFieldType = 60;
// String.wz Cash.img 5120000 desc: a weather item blows for 30 seconds
inline constexpr std::chrono::seconds kCashWeatherDuration{30};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_WEATHER_CONSTANTS_H_

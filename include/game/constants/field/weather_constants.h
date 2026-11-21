#ifndef LONEMS_GAME_CONSTANTS_FIELD_WEATHER_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_FIELD_WEATHER_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// SendConsumeCashItemUseRequest 0x16B4700 refuses weather on CField+860
inline constexpr int32_t kFieldOptCashWeatherConsumeLimit = 0x4000;
// SendConsumeCashItemUseRequest 0x16B4700 refuses weather in CField+856
inline constexpr int32_t kNoCashWeatherFieldType = 60;
// String.wz Cash.img 5120000 desc: a weather item blows for 30 seconds
inline constexpr std::chrono::seconds kCashWeatherDuration{30};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_FIELD_WEATHER_CONSTANTS_H_

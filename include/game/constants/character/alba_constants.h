#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_ALBA_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_ALBA_CONSTANTS_H_

#include <cstddef>
#include <cstdint>

#include "util/time.h"

namespace lonems::game::constants {

// FindValidAlbaAvatarIndex 0x15C0530 requires level 30 or more
inline constexpr uint8_t kAlbaMinLevel = 30;
// CUIAlba::InitAlbaSlot 0xDBF1B0 draws 3 working slots per world
inline constexpr int32_t kAlbaMaxWorkingPerWorld = 3;
// AlbaSlot::DrawTimeText 0xDBD790 caps the timer at 360 minutes
inline constexpr int32_t kAlbaMaxHours = 6;
inline constexpr int64_t kAlbaHourMillis = util::kMillisPerHour;
inline constexpr int32_t kAlbaSpecialChanceDenom = 1'000'000;
inline constexpr size_t kAlbaMaxSpecialEntries = 64;
inline constexpr size_t kAlbaActivityCount = 5;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_CHARACTER_ALBA_CONSTANTS_H_

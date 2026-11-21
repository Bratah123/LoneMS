#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_ANTI_MACRO_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_ANTI_MACRO_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// CWvsContext::OnAntiMacroResult 0x16F8144 -> CWvsContext+28704 60000
inline constexpr std::chrono::milliseconds kAntiMacroTime{60000};
// Latency allowance before an unanswered test times out
inline constexpr std::chrono::milliseconds kAntiMacroGrace{5000};
// CUIAntiMacro::Draw 0xE64100 shows first ? 2 : 1 chances
inline constexpr uint8_t kAntiMacroChances = 2;
// CUIAntiMacro::Draw 0xE64142 disables refresh at exactly 3
inline constexpr uint8_t kAntiMacroMaxRefresh = 3;
inline constexpr size_t kAntiMacroMinAnswerLength = 4;
inline constexpr size_t kAntiMacroMaxAnswerLength = 6;
// No look-alikes: 0 O, 1 I L, 2 Z, 5 S, 8 B and G 6 never share a picture
inline constexpr std::string_view kAntiMacroAlphabet =
    "ACDEFHJKMNPRTUVWXY34679";
// Between the end of a test and the next automatic or field-wide one
inline constexpr std::chrono::minutes kAntiMacroCooldown{15};
inline constexpr uint16_t kAntiMacroImageWidth = 196;
inline constexpr uint16_t kAntiMacroImageHeight = 44;
inline constexpr int kAntiMacroJpegQuality = 60;
// _CreateCanvasFromJpegPacket 0x16D03C0 trusts the u32 size it is sent
inline constexpr size_t kAntiMacroMaxJpegBytes = size_t{16} * 1024;
inline constexpr bool kAntiMacroDisconnectOnTimeout = true;
// Field changes that re-send an admin dialog with a fresh countdown
inline constexpr uint8_t kAntiMacroMaxAdminResend = 3;
// KMST FIELDOPT_ANTIMACROLIMIT in Map.wz fieldLimit
inline constexpr int32_t kFieldOptAntiMacroLimit = 0x10000;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_CHARACTER_ANTI_MACRO_CONSTANTS_H_

#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_ANTI_MACRO_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_ANTI_MACRO_PACKET_H_

#include <cstdint>
#include <span>

#include "game/anti_macro/anti_macro.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnAntiMacroResult 0x16F80C0 switch at 0x16F827C, KMST names
enum class AntiMacroResultType : uint8_t {
  kReqFailInvalidCharacterName = 0,
  kReqFailNotAttack = 1,
  kReqFailNotAvailableTime = 2,
  kReqFailSolvingQuestion = 3,
  kReqFailCreateImageError = 4,
  kReqPended = 5,
  kReqSuccess = 6,
  kRes = 7,
  kResFail = 8,
  kResTargetFail = 9,
  kResSuccess = 10,
  kResTargetSuccess = 11,
  kResReward = 12,
};

// CWvsContext::OnAntiMacroBombResult 0x16F7EB0 chat lines SP 5375 and 5377
enum class AntiMacroBombResultType : uint8_t {
  kSended = 1,
  kFailed = 2,
};

// LP 62 mode 7: the question, opening or rebuilding the dialog
[[nodiscard]] OutPacket AntiMacroQuestion(
    const game::anti_macro::AntiMacroQuestion& question,
    std::span<const uint8_t> jpeg);
// LP 62 mode 8 or 10: closes the dialog and shows the result notice
[[nodiscard]] OutPacket AntiMacroEnd(AntiMacroResultType mode,
                                     game::anti_macro::AntiMacroType type);
// LP 63: a chat line for the admin who tested a whole field
[[nodiscard]] OutPacket AntiMacroBombResult(AntiMacroBombResultType mode,
                                            uint32_t field_id,
                                            uint32_t channel);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_ANTI_MACRO_PACKET_H_

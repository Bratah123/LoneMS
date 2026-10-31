#ifndef LONEMS_SCRIPT_SCRIPT_MESSAGE_TYPE_H_
#define LONEMS_SCRIPT_SCRIPT_MESSAGE_TYPE_H_

#include <cstdint>
#include <utility>

namespace lonems::script {

// CScriptMan::OnScriptMessage 0xC4B230 switch. v162.4 values, not KMST SM_*
enum class ScriptMessageType : uint8_t {
  kSay = 0,
  kAskYesNo = 2,
  kAskText = 3,
  kAskNumber = 4,
  kAskMenu = 5,
  kAskAccept = 16,
};

// Param bits of v176 servers. v162.4 OnSay 0xC44010 reads 0x4 and 0x20 only
enum class DialogParam : uint8_t {
  kNone = 0,
  kNoEsc = 0x01,
  kPlayerAsSpeaker = 0x02,
  kFlipSpeaker = 0x08,
  kBoxChat = 0x20,
};

[[nodiscard]] constexpr DialogParam operator|(const DialogParam left,
                                              const DialogParam right) {
  return static_cast<DialogParam>(std::to_underlying(left) |
                                  std::to_underlying(right));
}

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_MESSAGE_TYPE_H_

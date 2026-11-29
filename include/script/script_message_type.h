#ifndef LONEMS_SCRIPT_SCRIPT_MESSAGE_TYPE_H_
#define LONEMS_SCRIPT_SCRIPT_MESSAGE_TYPE_H_

#include <cstdint>
#include <utility>

namespace lonems::script {

// CScriptMan::OnScriptMessage 0xC4B230 switch. v162.4 values, not KMST SM_*
enum class ScriptMessageType : uint8_t {
  kSay = 0,
  kSayImage = 1,
  kAskYesNo = 2,
  kAskText = 3,
  kAskNumber = 4,
  kAskMenu = 5,
  kAskQuiz = 6,
  kAskSpeedQuiz = 7,
  kAskIcQuiz = 8,
  kAskAvatarEx = 9,
  kAskAndroid = 10,
  // OnAskAvatarRecolor 0xC470B0, a GMS insert with no KMST SM_ name
  kAskAvatarRecolor = 11,
  kAskPet = 12,
  kAskPetAll = 13,
  kAskActionPetEvolution = 14,
  kAskAccept = 16,
  kAskBoxText = 17,
  kAskSlideMenu = 18,
  // OnAskAvatar 0xC49310 a5 1, a GMS insert answered without the echoes
  kAskAvatarExNoEcho = 22,
  kAskSelectMenu = 23,
  kAskAngelicBuster = 24,
  kSayIllustration = 25,
  kSayDualIllustration = 26,
  kAskYesNoIllustration = 27,
  kAskAcceptIllustration = 28,
  kAskMenuIllustration = 29,
  kAskYesNoDualIllustration = 30,
  kAskAcceptDualIllustration = 31,
  kAskMenuDualIllustration = 32,
  kAskAvatarExZero = 34,
  // OnUnknownAskAvatar35 0xC46640, a GMS insert with the type 9 body
  kUnknownAskAvatar35 = 35,
  // OnUnknownAskAvatar36 0xC46900, a GMS insert with the type 34 body
  kUnknownAskAvatar36 = 36,
  kAskWeaponBox = 38,
  kAskBoxTextBgImg = 39,
  kAskUserSurvey = 40,
  kAskMixHair = 42,
  kAskMixHairExZero = 43,
  kAskCustomMixHair = 44,
  kAskCustomMixHairAndProb = 45,
  kAskScreenShinningStarMsg = 47,
  kAskNumberKeypad = 49,
};

// CP 136 first bytes the direction system sends instead of a message type
enum class DirectionAnswerType : uint8_t {
  // CInGameDirectionEvent::SendAskAnswer 0x8F78D0
  kInGameDirection = 0x13,
  // CUserLocal::SendRetOnVideoByScript 0x149C5F0, the end of an LP 644 video
  kVideoByScript = 0x14,
  // The monologue windows, 0xE5AC30 and 0xE5ACB0
  kMonologue = 0x25,
  kDirectionInputSuccess = 0x30,
};

// CInGameDirectionEvent::SendAskAnswer 0x8F78D0 second byte
enum class DirectionAskKind : uint8_t {
  kDelay = 1,
  kPatternInput = 2,
  kCamera = 3,
};

enum class DialogParam : uint8_t {
  kNone = 0,
  // CUtilDlgEx::OnKey 0x15C178D -> Esc returns before closing
  kNoEsc = 0x01,
  // CUtilDlgEx::SetNPC 0x15DCFD6 -> local user supplies the portrait
  kNpcReplacedByUser = 0x02,
  // CScriptMan::OnSay 0xC44042 -> replacement NPC ID precedes the text
  kNpcReplacedByNpc = 0x04,
  // CUtilDlgEx::SetNPC 0x15DD350 -> portrait layer flip
  kFlipImage = 0x08,
  // CUtilDlgEx::SetNPCIllu 0x15CC8A9 -> local user at the left
  kNpcReplacedByUserLeft = 0x10,
  // CScriptMan::OnAskMenu 0xC455F7 -> UDLGEX_SCENARIO
  kScenarioIlluChat = 0x20,
  // CUtilDlgEx::OnKey 0x15C17A9 -> dialog param blocks Enter
  kNoEnter = 0x40,
  // CScriptMan::OnAskMenu 0xC45602 -> UDLGEX_SCENARIOXL
  kScenarioIlluChatXl = 0x80,
};

[[nodiscard]] constexpr DialogParam operator|(const DialogParam left,
                                              const DialogParam right) {
  return static_cast<DialogParam>(std::to_underlying(left) |
                                  std::to_underlying(right));
}

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_MESSAGE_TYPE_H_

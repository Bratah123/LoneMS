#ifndef LONEMS_SCRIPT_SCRIPT_MESSAGE_H_
#define LONEMS_SCRIPT_SCRIPT_MESSAGE_H_

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "net/packet.h"
#include "script/script_message_type.h"

namespace lonems::script {

struct ScriptSpeaker {
  int32_t template_id = 0;
  DialogParam param = DialogParam::kNone;
  uint8_t color = 0;
};

struct EndChat {};
struct SayPrev {};
struct SayNext {};

using ScriptAnswer = std::variant<EndChat, SayPrev, SayNext, bool, int32_t,
                                  std::string, std::vector<int32_t>>;

enum class AnswerReject : uint8_t {
  kWrongType,
  kMalformed,
  kButtonNotShown,
  kOutOfRange,
  kTextLength,
  kTextEncoding,
  kSelectionNotOffered,
};

[[nodiscard]] std::string_view AnswerRejectName(AnswerReject reject);

// CScriptMan::OnSay 0xC44010
struct Say {
  std::string text;
  bool prev = false;
  bool next = false;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnSayImage 0xC44280: u8 count, then each image path
struct SayImage {
  std::vector<std::string> images;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// CScriptMan::OnAskYesNo 0xC44830, also SM 16 with the accept buttons
struct AskYesNo {
  std::string text;
  bool accept = false;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// CScriptMan::OnAskText 0xC44A70
struct AskText {
  std::string text;
  std::string default_text;
  int16_t min_length = 0;
  int16_t max_length = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskNumber 0xC45340
struct AskNumber {
  std::string text;
  int32_t default_number = 0;
  int32_t min = 0;
  int32_t max = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskMenu 0xC455A0
struct AskMenu {
  std::string text;
  std::vector<int32_t> selections;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// OnAskPet 0xC47490, OnAskPetAll 0xC479C0, OnAskActionPetEvolution 0xC47F00
struct AskPet {
  ScriptMessageType type = ScriptMessageType::kAskPet;
  std::string text;
  std::vector<int64_t> pets;
  // OnAskPetAll 0xC479C0 second u8
  bool all_flag = false;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// OnAskAvatar 0xC49310 types 9 and 22, OnUnknownAskAvatar35 0xC46640 35
struct AskAvatarEx {
  ScriptMessageType type = ScriptMessageType::kAskAvatarEx;
  std::string text;
  std::vector<int32_t> candidates;
  bool angelic_buster = false;
  bool zero_beta = false;
  int32_t current_hair = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskSelectMenu 0xC43A80, the two button card dialog
struct AskSelectMenu {
  // CSelectMenuDlg ctor 0xC4C262: only 0 luminousUI and 1 demonUI open one
  static constexpr uint32_t kMaxDlgType = 1;
  // CSelectMenuDlg ctor 0xC4C264 -> +0x1C4, the buttons 0xC4C320 adds
  static constexpr int32_t kButtonCount = 2;
  // What the script sees when the dialog closed with no button picked
  static constexpr int32_t kNoSelection = -1;

  uint32_t dlg_type = 0;
  int32_t default_selection = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// CWvsContext::OnInitialQuiz 0x16EAC80, CUIInitialQuiz::SendQuizAnswer
struct AskQuiz {
  std::string title;
  std::string problem;
  std::string hint;
  int32_t min_length = 0;
  int32_t max_length = 0;
  int32_t time_limit_seconds = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CWvsContext::OnInitialSpeedQuiz 0x16CF4F0, CUISpeedQuiz::SendQuizAnswer
struct AskSpeedQuiz {
  int32_t quiz_type = 0;
  int32_t object_id = 0;
  int32_t correct = 0;
  int32_t remaining = 0;
  int32_t time_limit_seconds = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// CWvsContext::OnICQuiz 0x16EAE60, CUIICQuiz::SendQuizAnswer 0xE775B0
struct AskIcQuiz {
  std::string question;
  std::string hint;
  int32_t time_limit_seconds = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// OnAskAndroid 0xC46CA0 type 10, OnAskAvatarRecolor 0xC470B0 type 11
struct AskAvatarList {
  ScriptMessageType type = ScriptMessageType::kAskAvatarRecolor;
  std::string text;
  std::vector<int32_t> candidates;
  int32_t current_hair = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskBoxText 0xC44D00, a multi-line text box
struct AskBoxText {
  std::string text;
  std::string default_text;
  int16_t columns = 0;
  int16_t lines = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// CScriptMan::OnAskSlideMenu 0xC4AF00
struct AskSlideMenu {
  // OnAskSlideMenu 0xC4AFCC: 1 opens CSlideMenuDlg, 0 and 2 to 6 the EX one
  static constexpr uint32_t kMaxSlideType = 6;

  uint32_t slide_type = 0;
  int32_t default_selection = 0;
  std::string buttons;
  std::vector<int32_t> selections;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskAngelicBuster 0xC43C10, true for the dress-up look
struct AskAngelicBuster {
  static void Encode(net::OutPacket& packet);
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// IllustrationUI::SetImage 0x15E36D0 id and face
struct IllustrationImage {
  uint32_t illustration_id = 0;
  int32_t face = 0;
};

// One SetImage or, with a second image, SetDualImage 0x15E3CE0
struct IllustrationLayout {
  IllustrationImage first;
  std::optional<IllustrationImage> second;
  // SetImage 0x15E36D0 third arg: 0 and nonzero open different windows
  uint8_t side = 0;

  [[nodiscard]] bool dual() const { return second.has_value(); }
  void Encode(net::OutPacket& packet) const;
};

// CScriptMan::OnSayIllustration 0xC44570, true for Next and false for Prev
struct SayIllustration {
  std::string text;
  bool prev = false;
  bool next = false;
  IllustrationLayout layout;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskYesNoIllustration 0xC48400
struct AskYesNoIllustration {
  std::string text;
  bool accept = false;
  IllustrationLayout layout;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// CScriptMan::OnAskMenuIllustration 0xC486C0
struct AskMenuIllustration {
  std::string text;
  std::vector<int32_t> selections;
  IllustrationLayout layout;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// OnAskAvatarExZero 0xC457F0 type 34, OnUnknownAskAvatar36 0xC46900 36
struct AskAvatarExZero {
  ScriptMessageType type = ScriptMessageType::kAskAvatarExZero;
  std::string text;
  uint32_t first_slot = 0;
  std::vector<int32_t> first;
  uint32_t second_slot = 1;
  std::vector<int32_t> second;
  int32_t current_hair = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskWeaponBox 0xC48970, answered with the chosen item
struct AskWeaponBox {
  std::string text;
  // OnAskWeaponBox 0xC489B8 echoes it after the selection
  int32_t unknown_echo = 0;
  std::vector<int32_t> items;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskBoxText_BgImg 0xC44F80
struct AskBoxTextBgImg {
  // OnAskBoxText_BgImg 0xC4518A: 1 strips line breaks from the answer
  int16_t bg_type = 0;
  std::string text;
  std::string default_text;
  int16_t columns = 0;
  int16_t lines = 0;
  // SetUtilDlgEx_INPUT_MLSTR_BGIMG 0x15C4DB0 -> CUtilDlgEx+376
  int16_t unknown_bg_param376 = 0;
  // SetUtilDlgEx_INPUT_MLSTR_BGIMG 0x15C4DB0 -> CUtilDlgEx+380
  int16_t unknown_bg_param380 = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskUserSurvey 0xC48CA0, answered with the result string
struct AskUserSurvey {
  int32_t survey_type = 0;
  bool show_end_button = false;
  std::string text;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskMixHair 0xC45DB0, one mix set of 3 or two of 6
struct AskMixHair {
  bool angelic_buster = false;
  bool zero_beta = false;
  std::string text;
  std::vector<int32_t> mix_colors;
  int32_t hair = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// CScriptMan::OnAskMixHairExZero 0xC46210, the alpha and beta mix sets
struct AskMixHairExZero {
  std::string text;
  std::vector<int32_t> mix_colors;
  int32_t alpha_hair = 0;
  int32_t beta_hair = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// OnAskCustomMixHair 0xC49A60 44, OnAskCustomMixHairAndProb 0xC4A420 45
struct AskCustomMixHair {
  ScriptMessageType type = ScriptMessageType::kAskCustomMixHair;
  bool angelic_buster = false;
  // OnAskCustomMixHair 0xC49AB0: on a Zero 1 previews alpha and 2 the beta
  int32_t zero_mode = 0;
  int32_t mix_ratio = 0;
  std::string text;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// CScriptMan::OnAskScreenShinningStarMsg 0xC48F90, no body
struct AskScreenShinningStarMsg {
  static void Encode(net::OutPacket& packet);
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// CScriptMan::OnAskNumberUseKeyPad 0xC491F0, answered with the digits
struct AskNumberKeypad {
  // CUIKeyPadDlg::SetResult 0xE587B0 -> CUIKeyPadDlg+452
  int32_t result = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

using ScriptMessage =
    std::variant<Say, SayImage, AskYesNo, AskText, AskNumber, AskMenu, AskPet,
                 AskAvatarEx, AskSelectMenu, AskQuiz, AskSpeedQuiz, AskIcQuiz,
                 AskAvatarList, AskBoxText, AskSlideMenu, AskAngelicBuster,
                 SayIllustration, AskYesNoIllustration, AskMenuIllustration,
                 AskAvatarExZero, AskWeaponBox, AskBoxTextBgImg, AskUserSurvey,
                 AskMixHair, AskMixHairExZero, AskCustomMixHair,
                 AskScreenShinningStarMsg, AskNumberKeypad>;

[[nodiscard]] ScriptMessageType MessageType(const ScriptMessage& message);

[[nodiscard]] std::expected<ScriptAnswer, AnswerReject> ValidateAnswer(
    const ScriptMessage& message, net::InPacket& packet);

// An LP 640 delay, key pattern or camera move, answered on CP 136 type 19
struct DirectionAsk {
  DirectionAskKind kind = DirectionAskKind::kDelay;

  [[nodiscard]] std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet) const;
};

// An LP 640 monologue, answered on CP 136 type 37 once clicked
struct MonologueAsk {
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

// An LP 644 video, answered on CP 136 type 20 when it ends or fails
struct VideoAsk {
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

struct DirectionInputAsk {
  [[nodiscard]] static std::expected<ScriptAnswer, AnswerReject> Validate(
      net::InPacket& packet);
};

using DirectionMessage =
    std::variant<DirectionAsk, MonologueAsk, VideoAsk, DirectionInputAsk>;

// A video ask gives up after its own wait and resumes its script with false
[[nodiscard]] bool ResumesOnExpiry(const DirectionMessage& message);

// True for a CP 136 first byte only the direction system sends
[[nodiscard]] bool IsDirectionAnswer(uint8_t type);

[[nodiscard]] std::expected<ScriptAnswer, AnswerReject> ValidateDirectionAnswer(
    const DirectionMessage& message, net::InPacket& packet);

[[nodiscard]] std::vector<int32_t> FindMenuSelections(std::string_view text);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_MESSAGE_H_

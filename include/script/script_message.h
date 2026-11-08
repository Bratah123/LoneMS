#ifndef LONEMS_SCRIPT_SCRIPT_MESSAGE_H_
#define LONEMS_SCRIPT_SCRIPT_MESSAGE_H_

#include <cstdint>
#include <expected>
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

using ScriptAnswer =
    std::variant<EndChat, SayPrev, SayNext, bool, int32_t, std::string>;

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

// CScriptMan::OnAskAvatar 0xC49310 SM_ASKAVATAREX, answered with the shown id
struct AskAvatarEx {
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

using ScriptMessage = std::variant<Say, SayImage, AskYesNo, AskText, AskNumber,
                                   AskMenu, AskPet, AskAvatarEx, AskSelectMenu>;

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

using DirectionMessage = std::variant<DirectionAsk, MonologueAsk, VideoAsk>;

// A video ask gives up after its own wait and resumes its script with false
[[nodiscard]] bool ResumesOnExpiry(const DirectionMessage& message);

// True for a CP 136 first byte only the direction system sends
[[nodiscard]] bool IsDirectionAnswer(uint8_t type);

[[nodiscard]] std::expected<ScriptAnswer, AnswerReject> ValidateDirectionAnswer(
    const DirectionMessage& message, net::InPacket& packet);

[[nodiscard]] std::vector<int32_t> FindMenuSelections(std::string_view text);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_MESSAGE_H_

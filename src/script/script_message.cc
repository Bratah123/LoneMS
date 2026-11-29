#include "script/script_message.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/cosmetic/cosmetic.h"
#include "net/packet.h"
#include "script/script_message_type.h"

namespace lonems::script {

namespace {

// OnSay 0xC441F9: DoModal 0x2001 is Next, 0x2000 Prev, anything else End Chat
enum class SayAction : int8_t { kEndChat = -1, kPrev = 0, kNext = 1 };

// OnAskYesNo 0xC449E9: IDYES sends 1, IDNO 0, anything else End Chat
enum class YesNoAction : int8_t { kEndChat = -1, kNo = 0, kYes = 1 };

// OnAskText 0xC44C42, OnAskNumber 0xC45506, OnAskMenu 0xC45746
enum class InputAction : uint8_t { kEndChat = 0, kAnswered = 1 };

// OnSayImage 0xC444C3: DoModal 1 sends 1, anything else End Chat
enum class SayImageAction : int8_t { kEndChat = -1, kNext = 1 };

// OnAskSelectMenu 0xC43B98: 1 and the selection after a click, else 0
enum class SelectMenuAction : uint8_t { kNone = 0, kSelected = 1 };

// CSelectMenuDlg ctor 0xC4C222 decodes this string and drops it
constexpr std::string_view kUnusedSelectMenuText;

// SendAskAnswer 0x8F78D0 result: 0 refused or failed, 1 done
enum class DirectionAskResult : uint8_t { kRefused = 0, kDone = 1 };

// A refused camera move or zoom took no time
constexpr int32_t kRefusedCameraTime = 0;

// CUserLocal::UpdateVideo 0x14A3A60 sends 1 at the end, 0 when it failed
enum class VideoResult : uint8_t { kFailed = 0, kEnded = 1 };

// OnSay 0xC44098: CUtilDlgEx ctor 0x15D8BA0 keeps it at +5488 as a delay
constexpr uint32_t kSayNoDelay = 0;

constexpr char kFirstPrintable = 0x20;

// OnAskPet 0xC47490 reads this u8 per entry and drops it
constexpr uint8_t kUnknownAskPetEntry = 0;
// OnAskPet 0xC47490: u8 1 then the SN, any other value leaves the dialog
constexpr uint8_t kAskPetChosen = 1;

// CWvsContext::OnInitialQuiz 0x16EACAF: 0 opens the quiz window, 1 closes it
enum class QuizMode : uint8_t { kOpen = 0, kClose = 1 };

// OnAskAngelicBuster 0xC43D17: DoModal 6 sends 0, 7 sends 1, else -1
enum class AngelicBusterAction : int8_t {
  kEndChat = -1,
  kBase = 0,
  kDressUp = 1
};

// OnAskMixHair 0xC45E0A, OnAskMixHairExZero 0xC4624A drop this u8
constexpr uint8_t kUnusedMixHairByte = 0;

// OnAskMixHair 0xC45E7A: one set of 3 mix values, or the alpha and beta sets
constexpr size_t kMixColorSet = 3;
constexpr size_t kDualMixColorSet = 6;

// OnAskCustomMixHair 0xC4A111: base colour, mix colour and ratio per look
constexpr size_t kCustomMixValues = 6;

// OnAskBoxText_BgImg 0xC4518A: this type strips line breaks from the answer
constexpr int16_t kSingleLineBgType = 1;

// CUIKeyPadDlg::GetNumberStr 0xC43E50 holds only decimal digits
constexpr char kFirstDigit = '0';
constexpr char kLastDigit = '9';

bool IsLineBreak(const char byte) { return byte == '\r' || byte == '\n'; }

bool HasControlCharacters(const std::string_view text,
                          const bool allow_line_breaks) {
  return std::ranges::any_of(text, [&](const char byte) {
    return static_cast<unsigned char>(byte) <
               static_cast<unsigned char>(kFirstPrintable) &&
           !(allow_line_breaks && IsLineBreak(byte));
  });
}

void EncodeAvatarCandidates(net::OutPacket& packet,
                            const std::vector<int32_t>& candidates) {
  packet.Encode1(static_cast<uint8_t>(candidates.size()));
  for (const int32_t candidate : candidates) {
    packet.Encode4(static_cast<uint32_t>(candidate));
  }
}

std::expected<ScriptAnswer, AnswerReject> Finish(const net::InPacket& packet,
                                                 ScriptAnswer answer) {
  if (packet.failed() || packet.remaining() != 0) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  return answer;
}

ScriptMessageType TypeOf(const Say&) { return ScriptMessageType::kSay; }

ScriptMessageType TypeOf(const SayImage&) {
  return ScriptMessageType::kSayImage;
}

ScriptMessageType TypeOf(const AskYesNo& message) {
  return message.accept ? ScriptMessageType::kAskAccept
                        : ScriptMessageType::kAskYesNo;
}

ScriptMessageType TypeOf(const AskText&) { return ScriptMessageType::kAskText; }

ScriptMessageType TypeOf(const AskNumber&) {
  return ScriptMessageType::kAskNumber;
}

ScriptMessageType TypeOf(const AskMenu&) { return ScriptMessageType::kAskMenu; }

ScriptMessageType TypeOf(const AskPet& message) { return message.type; }

ScriptMessageType TypeOf(const AskAvatarEx& message) { return message.type; }

ScriptMessageType TypeOf(const AskSelectMenu&) {
  return ScriptMessageType::kAskSelectMenu;
}

ScriptMessageType TypeOf(const AskQuiz&) { return ScriptMessageType::kAskQuiz; }

ScriptMessageType TypeOf(const AskSpeedQuiz&) {
  return ScriptMessageType::kAskSpeedQuiz;
}

ScriptMessageType TypeOf(const AskIcQuiz&) {
  return ScriptMessageType::kAskIcQuiz;
}

ScriptMessageType TypeOf(const AskAvatarList& message) { return message.type; }

ScriptMessageType TypeOf(const AskBoxText&) {
  return ScriptMessageType::kAskBoxText;
}

ScriptMessageType TypeOf(const AskSlideMenu&) {
  return ScriptMessageType::kAskSlideMenu;
}

ScriptMessageType TypeOf(const AskAngelicBuster&) {
  return ScriptMessageType::kAskAngelicBuster;
}

ScriptMessageType TypeOf(const SayIllustration& message) {
  return message.layout.dual() ? ScriptMessageType::kSayDualIllustration
                               : ScriptMessageType::kSayIllustration;
}

ScriptMessageType TypeOf(const AskYesNoIllustration& message) {
  if (message.layout.dual()) {
    return message.accept ? ScriptMessageType::kAskAcceptDualIllustration
                          : ScriptMessageType::kAskYesNoDualIllustration;
  }
  return message.accept ? ScriptMessageType::kAskAcceptIllustration
                        : ScriptMessageType::kAskYesNoIllustration;
}

ScriptMessageType TypeOf(const AskMenuIllustration& message) {
  return message.layout.dual() ? ScriptMessageType::kAskMenuDualIllustration
                               : ScriptMessageType::kAskMenuIllustration;
}

ScriptMessageType TypeOf(const AskAvatarExZero& message) {
  return message.type;
}

ScriptMessageType TypeOf(const AskWeaponBox&) {
  return ScriptMessageType::kAskWeaponBox;
}

ScriptMessageType TypeOf(const AskBoxTextBgImg&) {
  return ScriptMessageType::kAskBoxTextBgImg;
}

ScriptMessageType TypeOf(const AskUserSurvey&) {
  return ScriptMessageType::kAskUserSurvey;
}

ScriptMessageType TypeOf(const AskMixHair&) {
  return ScriptMessageType::kAskMixHair;
}

ScriptMessageType TypeOf(const AskMixHairExZero&) {
  return ScriptMessageType::kAskMixHairExZero;
}

ScriptMessageType TypeOf(const AskCustomMixHair& message) {
  return message.type;
}

ScriptMessageType TypeOf(const AskScreenShinningStarMsg&) {
  return ScriptMessageType::kAskScreenShinningStarMsg;
}

ScriptMessageType TypeOf(const AskNumberKeypad&) {
  return ScriptMessageType::kAskNumberKeypad;
}

std::expected<InputAction, AnswerReject> DecodeInputAction(
    net::InPacket& packet) {
  const auto action = static_cast<InputAction>(packet.Decode1());
  if (action != InputAction::kEndChat && action != InputAction::kAnswered) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  return action;
}

std::expected<ScriptAnswer, AnswerReject> FinishText(
    const net::InPacket& packet, const std::string_view text,
    const bool allow_line_breaks) {
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (HasControlCharacters(text, allow_line_breaks)) {
    return std::unexpected(AnswerReject::kTextEncoding);
  }
  return Finish(packet, std::string(text));
}

std::expected<ScriptAnswer, AnswerReject> DecodeOfferedSelection(
    net::InPacket& packet, const std::vector<int32_t>& selections) {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const auto selection = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (!std::ranges::contains(selections, selection)) {
    return std::unexpected(AnswerReject::kSelectionNotOffered);
  }
  return Finish(packet, selection);
}

std::expected<ScriptAnswer, AnswerReject> DecodeAnsweredText(
    net::InPacket& packet, const bool allow_line_breaks) {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const std::string_view text = packet.DecodeStr();
  return FinishText(packet, text, allow_line_breaks);
}

std::expected<ScriptAnswer, AnswerReject> DecodeYesNo(net::InPacket& packet) {
  switch (static_cast<YesNoAction>(packet.Decode1())) {
    case YesNoAction::kEndChat:
      return Finish(packet, EndChat{});
    case YesNoAction::kNo:
      return Finish(packet, false);
    case YesNoAction::kYes:
      return Finish(packet, true);
  }
  return std::unexpected(AnswerReject::kMalformed);
}

}  // namespace

std::string_view AnswerRejectName(const AnswerReject reject) {
  switch (reject) {
    case AnswerReject::kWrongType:
      return "wrong message type";
    case AnswerReject::kMalformed:
      return "malformed answer";
    case AnswerReject::kButtonNotShown:
      return "button not shown";
    case AnswerReject::kOutOfRange:
      return "number out of range";
    case AnswerReject::kTextLength:
      return "text length out of range";
    case AnswerReject::kTextEncoding:
      return "text has control characters";
    case AnswerReject::kSelectionNotOffered:
      return "selection not offered";
  }
  return "unknown";
}

void Say::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  packet.Encode1(prev ? 1 : 0);
  packet.Encode1(next ? 1 : 0);
  packet.Encode4(kSayNoDelay);
}

std::expected<ScriptAnswer, AnswerReject> Say::Validate(
    net::InPacket& packet) const {
  switch (static_cast<SayAction>(packet.Decode1())) {
    case SayAction::kEndChat:
      return Finish(packet, EndChat{});
    case SayAction::kPrev:
      if (!prev) {
        return std::unexpected(AnswerReject::kButtonNotShown);
      }
      return Finish(packet, SayPrev{});
    case SayAction::kNext:
      return Finish(packet, SayNext{});
  }
  return std::unexpected(AnswerReject::kMalformed);
}

void SayImage::Encode(net::OutPacket& packet) const {
  packet.Encode1(static_cast<uint8_t>(images.size()));
  for (const std::string& image : images) {
    packet.EncodeStr(image);
  }
}

std::expected<ScriptAnswer, AnswerReject> SayImage::Validate(
    net::InPacket& packet) {
  switch (static_cast<SayImageAction>(packet.Decode1())) {
    case SayImageAction::kEndChat:
      return Finish(packet, EndChat{});
    case SayImageAction::kNext:
      return Finish(packet, SayNext{});
  }
  return std::unexpected(AnswerReject::kMalformed);
}

void AskYesNo::Encode(net::OutPacket& packet) const { packet.EncodeStr(text); }

std::expected<ScriptAnswer, AnswerReject> AskYesNo::Validate(
    net::InPacket& packet) {
  return DecodeYesNo(packet);
}

void AskText::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  packet.EncodeStr(default_text);
  packet.Encode2(static_cast<uint16_t>(min_length));
  packet.Encode2(static_cast<uint16_t>(max_length));
}

std::expected<ScriptAnswer, AnswerReject> AskText::Validate(
    net::InPacket& packet) const {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const std::string_view answer = packet.DecodeStr();
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (std::cmp_less(answer.size(), min_length) ||
      std::cmp_greater(answer.size(), max_length)) {
    return std::unexpected(AnswerReject::kTextLength);
  }
  if (std::ranges::any_of(answer, [](const char byte) {
        return static_cast<unsigned char>(byte) <
               static_cast<unsigned char>(kFirstPrintable);
      })) {
    return std::unexpected(AnswerReject::kTextEncoding);
  }
  return Finish(packet, std::string(answer));
}

void AskNumber::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  packet.Encode4(static_cast<uint32_t>(default_number));
  packet.Encode4(static_cast<uint32_t>(min));
  packet.Encode4(static_cast<uint32_t>(max));
}

std::expected<ScriptAnswer, AnswerReject> AskNumber::Validate(
    net::InPacket& packet) const {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const auto number = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (number < min || number > max) {
    return std::unexpected(AnswerReject::kOutOfRange);
  }
  return Finish(packet, number);
}

void AskMenu::Encode(net::OutPacket& packet) const { packet.EncodeStr(text); }

std::expected<ScriptAnswer, AnswerReject> AskMenu::Validate(
    net::InPacket& packet) const {
  return DecodeOfferedSelection(packet, selections);
}

void AskPet::Encode(net::OutPacket& packet) const {
  if (type == ScriptMessageType::kAskActionPetEvolution) {
    packet.EncodeStr(std::string_view{});
  } else {
    packet.EncodeStr(text);
  }
  packet.Encode1(static_cast<uint8_t>(pets.size()));
  if (type == ScriptMessageType::kAskPetAll) {
    packet.Encode1(all_flag ? 1 : 0);
  }
  for (const int64_t pet : pets) {
    packet.Encode8(static_cast<uint64_t>(pet));
    packet.Encode1(kUnknownAskPetEntry);
  }
}

std::expected<ScriptAnswer, AnswerReject> AskPet::Validate(
    net::InPacket& packet) const {
  const uint8_t action = packet.Decode1();
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (action != kAskPetChosen) {
    return Finish(packet, EndChat{});
  }
  const auto pet = static_cast<int64_t>(packet.Decode8());
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (!std::ranges::contains(pets, pet)) {
    return std::unexpected(AnswerReject::kSelectionNotOffered);
  }
  return Finish(packet, std::to_string(pet));
}

void AskAvatarEx::Encode(net::OutPacket& packet) const {
  packet.Encode1(angelic_buster ? 1 : 0);
  packet.Encode1(zero_beta ? 1 : 0);
  packet.EncodeStr(text);
  EncodeAvatarCandidates(packet, candidates);
}

std::expected<ScriptAnswer, AnswerReject> AskAvatarEx::Validate(
    net::InPacket& packet) const {
  if (type == ScriptMessageType::kUnknownAskAvatar35) {
    return Finish(packet, true);
  }
  if (type == ScriptMessageType::kAskAvatarEx) {
    const bool angelic_buster_echo = packet.Decode1() != 0;
    const bool zero_beta_echo = packet.Decode1() != 0;
    if (packet.failed() || angelic_buster_echo != angelic_buster ||
        zero_beta_echo != zero_beta) {
      return std::unexpected(AnswerReject::kMalformed);
    }
  }
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const uint8_t index = packet.Decode1();
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (index >= candidates.size()) {
    return std::unexpected(AnswerReject::kSelectionNotOffered);
  }
  return Finish(packet, game::character::ShownAvatarCandidate(candidates, index,
                                                              current_hair));
}

void AskSelectMenu::Encode(net::OutPacket& packet) const {
  packet.Encode4(dlg_type);
  packet.Encode4(static_cast<uint32_t>(default_selection));
  packet.EncodeStr(kUnusedSelectMenuText);
}

std::expected<ScriptAnswer, AnswerReject> AskSelectMenu::Validate(
    net::InPacket& packet) {
  const auto action = static_cast<SelectMenuAction>(packet.Decode1());
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (action == SelectMenuAction::kNone) {
    return Finish(packet, kNoSelection);
  }
  if (action != SelectMenuAction::kSelected) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  const auto selection = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (selection < 0 || selection >= kButtonCount) {
    return std::unexpected(AnswerReject::kSelectionNotOffered);
  }
  return Finish(packet, selection);
}

void AskQuiz::Encode(net::OutPacket& packet) const {
  packet.Encode1(std::to_underlying(QuizMode::kOpen));
  packet.EncodeStr(title);
  packet.EncodeStr(problem);
  packet.EncodeStr(hint);
  packet.Encode4(static_cast<uint32_t>(min_length));
  packet.Encode4(static_cast<uint32_t>(max_length));
  packet.Encode4(static_cast<uint32_t>(time_limit_seconds));
}

std::expected<ScriptAnswer, AnswerReject> AskQuiz::Validate(
    net::InPacket& packet) const {
  const std::string_view answer = packet.DecodeStr();
  if (!packet.failed() && std::cmp_greater(answer.size(), max_length)) {
    return std::unexpected(AnswerReject::kTextLength);
  }
  return FinishText(packet, answer, false);
}

void AskSpeedQuiz::Encode(net::OutPacket& packet) const {
  packet.Encode1(std::to_underlying(QuizMode::kOpen));
  packet.Encode4(static_cast<uint32_t>(quiz_type));
  packet.Encode4(static_cast<uint32_t>(object_id));
  packet.Encode4(static_cast<uint32_t>(correct));
  packet.Encode4(static_cast<uint32_t>(remaining));
  packet.Encode4(static_cast<uint32_t>(time_limit_seconds));
}

std::expected<ScriptAnswer, AnswerReject> AskSpeedQuiz::Validate(
    net::InPacket& packet) {
  const std::string_view answer = packet.DecodeStr();
  return FinishText(packet, answer, false);
}

void AskIcQuiz::Encode(net::OutPacket& packet) const {
  packet.Encode1(std::to_underlying(QuizMode::kOpen));
  packet.EncodeStr(question);
  packet.EncodeStr(hint);
  packet.Encode4(static_cast<uint32_t>(time_limit_seconds));
}

std::expected<ScriptAnswer, AnswerReject> AskIcQuiz::Validate(
    net::InPacket& packet) {
  const std::string_view answer = packet.DecodeStr();
  return FinishText(packet, answer, false);
}

void AskAvatarList::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  EncodeAvatarCandidates(packet, candidates);
}

std::expected<ScriptAnswer, AnswerReject> AskAvatarList::Validate(
    net::InPacket& packet) const {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const uint8_t index = packet.Decode1();
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (index >= candidates.size()) {
    return std::unexpected(AnswerReject::kSelectionNotOffered);
  }
  if (type == ScriptMessageType::kAskAndroid) {
    return Finish(packet, candidates[index]);
  }
  return Finish(packet, game::character::ShownRecoloredCandidate(
                            candidates, index, current_hair));
}

void AskBoxText::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  packet.EncodeStr(default_text);
  packet.Encode2(static_cast<uint16_t>(columns));
  packet.Encode2(static_cast<uint16_t>(lines));
}

std::expected<ScriptAnswer, AnswerReject> AskBoxText::Validate(
    net::InPacket& packet) {
  return DecodeAnsweredText(packet, true);
}

void AskSlideMenu::Encode(net::OutPacket& packet) const {
  packet.Encode4(slide_type);
  packet.Encode4(static_cast<uint32_t>(default_selection));
  packet.EncodeStr(buttons);
}

std::expected<ScriptAnswer, AnswerReject> AskSlideMenu::Validate(
    net::InPacket& packet) const {
  return DecodeOfferedSelection(packet, selections);
}

void AskAngelicBuster::Encode(net::OutPacket&) {}

std::expected<ScriptAnswer, AnswerReject> AskAngelicBuster::Validate(
    net::InPacket& packet) {
  switch (static_cast<AngelicBusterAction>(packet.Decode1())) {
    case AngelicBusterAction::kEndChat:
      return Finish(packet, EndChat{});
    case AngelicBusterAction::kBase:
      return Finish(packet, false);
    case AngelicBusterAction::kDressUp:
      return Finish(packet, true);
  }
  return std::unexpected(AnswerReject::kMalformed);
}

void IllustrationLayout::Encode(net::OutPacket& packet) const {
  packet.Encode4(first.illustration_id);
  packet.Encode4(static_cast<uint32_t>(first.face));
  if (second) {
    packet.Encode4(second->illustration_id);
    packet.Encode4(static_cast<uint32_t>(second->face));
  } else {
    packet.Encode1(side);
  }
}

void SayIllustration::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  packet.Encode1(prev ? 1 : 0);
  packet.Encode1(next ? 1 : 0);
  layout.Encode(packet);
}

std::expected<ScriptAnswer, AnswerReject> SayIllustration::Validate(
    net::InPacket& packet) const {
  switch (static_cast<SayAction>(packet.Decode1())) {
    case SayAction::kEndChat:
      return Finish(packet, EndChat{});
    case SayAction::kPrev:
      if (!prev) {
        return std::unexpected(AnswerReject::kButtonNotShown);
      }
      return Finish(packet, false);
    case SayAction::kNext:
      return Finish(packet, true);
  }
  return std::unexpected(AnswerReject::kMalformed);
}

void AskYesNoIllustration::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  layout.Encode(packet);
}

std::expected<ScriptAnswer, AnswerReject> AskYesNoIllustration::Validate(
    net::InPacket& packet) {
  return DecodeYesNo(packet);
}

void AskMenuIllustration::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  layout.Encode(packet);
}

std::expected<ScriptAnswer, AnswerReject> AskMenuIllustration::Validate(
    net::InPacket& packet) const {
  return DecodeOfferedSelection(packet, selections);
}

void AskAvatarExZero::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  packet.Encode4(first_slot);
  EncodeAvatarCandidates(packet, first);
  packet.Encode4(second_slot);
  EncodeAvatarCandidates(packet, second);
}

std::expected<ScriptAnswer, AnswerReject> AskAvatarExZero::Validate(
    net::InPacket& packet) const {
  if (type == ScriptMessageType::kUnknownAskAvatar36) {
    return Finish(packet, true);
  }
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const uint8_t first_index = packet.Decode1();
  const uint8_t second_index = packet.Decode1();
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (first_index >= first.size() || second_index >= second.size()) {
    return std::unexpected(AnswerReject::kSelectionNotOffered);
  }
  return Finish(packet,
                std::vector<int32_t>{game::character::ShownAvatarCandidate(
                                         first, first_index, current_hair),
                                     second[second_index]});
}

void AskWeaponBox::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(text);
  packet.Encode4(static_cast<uint32_t>(unknown_echo));
  packet.Encode4(static_cast<uint32_t>(items.size()));
  for (const int32_t item : items) {
    packet.Encode4(static_cast<uint32_t>(item));
  }
}

std::expected<ScriptAnswer, AnswerReject> AskWeaponBox::Validate(
    net::InPacket& packet) const {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const auto selection = static_cast<int32_t>(packet.Decode4());
  const auto echo = static_cast<int32_t>(packet.Decode4());
  const auto item = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || echo != unknown_echo) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (selection < 0 || std::cmp_greater_equal(selection, items.size()) ||
      items[static_cast<size_t>(selection)] != item) {
    return std::unexpected(AnswerReject::kSelectionNotOffered);
  }
  return Finish(packet, item);
}

void AskBoxTextBgImg::Encode(net::OutPacket& packet) const {
  packet.Encode2(static_cast<uint16_t>(bg_type));
  packet.EncodeStr(text);
  packet.EncodeStr(default_text);
  packet.Encode2(static_cast<uint16_t>(columns));
  packet.Encode2(static_cast<uint16_t>(lines));
  packet.Encode2(static_cast<uint16_t>(unknown_bg_param376));
  packet.Encode2(static_cast<uint16_t>(unknown_bg_param380));
}

std::expected<ScriptAnswer, AnswerReject> AskBoxTextBgImg::Validate(
    net::InPacket& packet) const {
  return DecodeAnsweredText(packet, bg_type != kSingleLineBgType);
}

void AskUserSurvey::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(survey_type));
  packet.Encode1(show_end_button ? 1 : 0);
  packet.EncodeStr(text);
}

std::expected<ScriptAnswer, AnswerReject> AskUserSurvey::Validate(
    net::InPacket& packet) const {
  const auto echo = static_cast<int32_t>(packet.Decode4());
  const std::string_view result = packet.DecodeStr();
  if (!packet.failed() && echo != survey_type) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  return FinishText(packet, result, false);
}

void AskMixHair::Encode(net::OutPacket& packet) const {
  packet.Encode1(angelic_buster ? 1 : 0);
  packet.Encode1(zero_beta ? 1 : 0);
  packet.Encode1(kUnusedMixHairByte);
  packet.EncodeStr(text);
  EncodeAvatarCandidates(packet, mix_colors);
  if (mix_colors.size() == kMixColorSet ||
      mix_colors.size() == kDualMixColorSet) {
    packet.Encode4(static_cast<uint32_t>(hair));
  }
}

std::expected<ScriptAnswer, AnswerReject> AskMixHair::Validate(
    net::InPacket& packet) {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  return Finish(packet, *action == InputAction::kAnswered);
}

void AskMixHairExZero::Encode(net::OutPacket& packet) const {
  packet.Encode1(kUnusedMixHairByte);
  packet.EncodeStr(text);
  EncodeAvatarCandidates(packet, mix_colors);
  packet.Encode4(static_cast<uint32_t>(alpha_hair));
  packet.Encode4(static_cast<uint32_t>(beta_hair));
}

std::expected<ScriptAnswer, AnswerReject> AskMixHairExZero::Validate(
    net::InPacket& packet) {
  return AskMixHair::Validate(packet);
}

void AskCustomMixHair::Encode(net::OutPacket& packet) const {
  packet.Encode1(angelic_buster ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(zero_mode));
  packet.Encode4(static_cast<uint32_t>(mix_ratio));
  packet.EncodeStr(text);
}

std::expected<ScriptAnswer, AnswerReject> AskCustomMixHair::Validate(
    net::InPacket& packet) const {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  const bool angelic_buster_echo = packet.Decode1() != 0;
  std::vector<int32_t> values;
  values.reserve(kCustomMixValues);
  for (size_t look = 0; look < kCustomMixValues / kMixColorSet; ++look) {
    packet.Decode1();
    for (size_t value = 0; value < kMixColorSet; ++value) {
      values.push_back(static_cast<int32_t>(packet.Decode4()));
    }
  }
  if (packet.failed() || angelic_buster_echo != angelic_buster) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  return Finish(packet, std::move(values));
}

void AskScreenShinningStarMsg::Encode(net::OutPacket&) {}

std::expected<ScriptAnswer, AnswerReject> AskScreenShinningStarMsg::Validate(
    net::InPacket& packet) {
  const std::string_view result = packet.DecodeStr();
  return FinishText(packet, result, false);
}

void AskNumberKeypad::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(result));
}

std::expected<ScriptAnswer, AnswerReject> AskNumberKeypad::Validate(
    net::InPacket& packet) {
  const std::expected<InputAction, AnswerReject> action =
      DecodeInputAction(packet);
  if (!action) {
    return std::unexpected(action.error());
  }
  if (*action == InputAction::kEndChat) {
    return Finish(packet, EndChat{});
  }
  const std::string_view digits = packet.DecodeStr();
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (!std::ranges::all_of(digits, [](const char byte) {
        return byte >= kFirstDigit && byte <= kLastDigit;
      })) {
    return std::unexpected(AnswerReject::kTextEncoding);
  }
  return Finish(packet, std::string(digits));
}

ScriptMessageType MessageType(const ScriptMessage& message) {
  return std::visit([](const auto& value) { return TypeOf(value); }, message);
}

std::expected<ScriptAnswer, AnswerReject> ValidateAnswer(
    const ScriptMessage& message, net::InPacket& packet) {
  const auto type = static_cast<ScriptMessageType>(packet.Decode1());
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (type != MessageType(message)) {
    return std::unexpected(AnswerReject::kWrongType);
  }
  return std::visit([&](const auto& value) { return value.Validate(packet); },
                    message);
}

std::expected<ScriptAnswer, AnswerReject> DirectionAsk::Validate(
    net::InPacket& packet) const {
  const auto answered = static_cast<DirectionAskKind>(packet.Decode1());
  const auto result = static_cast<DirectionAskResult>(packet.Decode1());
  if (packet.failed() || (result != DirectionAskResult::kRefused &&
                          result != DirectionAskResult::kDone)) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  if (answered != kind) {
    return std::unexpected(AnswerReject::kWrongType);
  }
  if (kind != DirectionAskKind::kCamera) {
    return Finish(packet, result == DirectionAskResult::kDone);
  }
  if (result == DirectionAskResult::kRefused) {
    return Finish(packet, kRefusedCameraTime);
  }
  const auto time = static_cast<int32_t>(packet.Decode4());
  return Finish(packet, time);
}

std::expected<ScriptAnswer, AnswerReject> MonologueAsk::Validate(
    net::InPacket& packet) {
  return Finish(packet, SayNext{});
}

std::expected<ScriptAnswer, AnswerReject> VideoAsk::Validate(
    net::InPacket& packet) {
  const auto result = static_cast<VideoResult>(packet.Decode1());
  if (packet.failed() ||
      (result != VideoResult::kFailed && result != VideoResult::kEnded)) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  return Finish(packet, result == VideoResult::kEnded);
}

std::expected<ScriptAnswer, AnswerReject> DirectionInputAsk::Validate(
    net::InPacket& packet) {
  return Finish(packet, true);
}

bool ResumesOnExpiry(const DirectionMessage& message) {
  return std::holds_alternative<VideoAsk>(message) ||
         std::holds_alternative<DirectionInputAsk>(message);
}

bool IsDirectionAnswer(const uint8_t type) {
  return type == std::to_underlying(DirectionAnswerType::kInGameDirection) ||
         type == std::to_underlying(DirectionAnswerType::kMonologue) ||
         type == std::to_underlying(DirectionAnswerType::kVideoByScript) ||
         type ==
             std::to_underlying(DirectionAnswerType::kDirectionInputSuccess);
}

namespace {

DirectionAnswerType ExpectedAnswerType(const DirectionAsk&) {
  return DirectionAnswerType::kInGameDirection;
}

DirectionAnswerType ExpectedAnswerType(const MonologueAsk&) {
  return DirectionAnswerType::kMonologue;
}

DirectionAnswerType ExpectedAnswerType(const VideoAsk&) {
  return DirectionAnswerType::kVideoByScript;
}

DirectionAnswerType ExpectedAnswerType(const DirectionInputAsk&) {
  return DirectionAnswerType::kDirectionInputSuccess;
}

}  // namespace

std::expected<ScriptAnswer, AnswerReject> ValidateDirectionAnswer(
    const DirectionMessage& message, net::InPacket& packet) {
  const auto type = static_cast<DirectionAnswerType>(packet.Decode1());
  if (packet.failed()) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  const DirectionAnswerType expected = std::visit(
      [](const auto& value) { return ExpectedAnswerType(value); }, message);
  if (type != expected) {
    return std::unexpected(AnswerReject::kWrongType);
  }
  return std::visit([&](const auto& value) { return value.Validate(packet); },
                    message);
}

// The client turns each #L<n># in the text into a menu line answering n
std::vector<int32_t> FindMenuSelections(const std::string_view text) {
  constexpr std::string_view kOpen = "#L";
  std::vector<int32_t> selections;
  size_t position = 0;
  while ((position = text.find(kOpen, position)) != std::string_view::npos) {
    position += kOpen.size();
    const char* first = text.data() + position;
    const char* last = text.data() + text.size();
    int32_t selection = 0;
    const auto [end, error] = std::from_chars(first, last, selection);
    if (error == std::errc() && end != first && end != last && *end == '#' &&
        !std::ranges::contains(selections, selection)) {
      selections.push_back(selection);
    }
  }
  return selections;
}

}  // namespace lonems::script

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

ScriptMessageType TypeOf(const AskAvatarEx&) {
  return ScriptMessageType::kAskAvatarEx;
}

ScriptMessageType TypeOf(const AskSelectMenu&) {
  return ScriptMessageType::kAskSelectMenu;
}

std::expected<InputAction, AnswerReject> DecodeInputAction(
    net::InPacket& packet) {
  const auto action = static_cast<InputAction>(packet.Decode1());
  if (action != InputAction::kEndChat && action != InputAction::kAnswered) {
    return std::unexpected(AnswerReject::kMalformed);
  }
  return action;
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
  packet.Encode1(static_cast<uint8_t>(candidates.size()));
  for (const int32_t candidate : candidates) {
    packet.Encode4(static_cast<uint32_t>(candidate));
  }
}

std::expected<ScriptAnswer, AnswerReject> AskAvatarEx::Validate(
    net::InPacket& packet) const {
  const bool angelic_buster_echo = packet.Decode1() != 0;
  const bool zero_beta_echo = packet.Decode1() != 0;
  if (packet.failed() || angelic_buster_echo != angelic_buster ||
      zero_beta_echo != zero_beta) {
    return std::unexpected(AnswerReject::kMalformed);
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

bool ResumesOnExpiry(const DirectionMessage& message) {
  return std::holds_alternative<VideoAsk>(message);
}

bool IsDirectionAnswer(const uint8_t type) {
  return type == std::to_underlying(DirectionAnswerType::kInGameDirection) ||
         type == std::to_underlying(DirectionAnswerType::kMonologue) ||
         type == std::to_underlying(DirectionAnswerType::kVideoByScript);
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

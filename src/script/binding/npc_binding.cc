#include <lua.h>
#include <lualib.h>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/constants/script/script_constants.h"
#include "game/field/field.h"
#include "game/field/pool/npc_pool.h"
#include "game/gachapon/gachapon.h"
#include "game/npc/npc.h"
#include "net/packet.h"
#include "script/binding/binding.h"
#include "script/binding/npc.h"
#include "script/binding/user.h"
#include "script/script_engine.h"
#include "script/script_message.h"
#include "script/script_message_type.h"
#include "user/script/user_conversation.h"
#include "user/user.h"

namespace lonems::script {

namespace {

constexpr int kOptionsAfterText = 2;
// OnAskPet 0xC47490 reads the entry count as a u8
constexpr size_t kMaxPetDialogEntries = 255;
// CUtilDlgEx::SetUtilDlgEx_AVATAR 0x15C4EE0: 0 is the base look, not dress-up
constexpr bool kPreviewDressUpLook = false;
// CUtilDlgEx::SetUtilDlgEx_AVATAR 0x15C4EE0: 0 is Zero's alpha, not the beta
constexpr bool kPreviewZeroBetaLook = false;

ScriptSpeaker SpeakerWithOptions(const Npc& npc, const ScriptArgs& args,
                                 const int options_index) {
  ScriptSpeaker speaker = npc.speaker;
  const auto apply = [&](const char* field, const DialogParam flag) {
    if (args.OptTableBool(options_index, field).value_or(false)) {
      speaker.param = speaker.param | flag;
    }
  };
  apply("noEsc", DialogParam::kNoEsc);
  apply("noEnter", DialogParam::kNoEnter);
  apply("playerSpeaks", DialogParam::kNpcReplacedByUser);
  apply("flip", DialogParam::kFlipImage);
  apply("boxChat", DialogParam::kScenarioIlluChat);
  if (const std::optional<int32_t> color =
          args.OptTableInt(options_index, "color")) {
    if (!std::in_range<uint8_t>(*color)) {
      luaL_argerror(args.state(), options_index + 1, "color");
    }
    speaker.color = static_cast<uint8_t>(*color);
  }
  return speaker;
}

int AskSay(const Npc& npc, const ScriptArgs& args, const bool prev,
           const bool next) {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), SpeakerWithOptions(npc, args, kOptionsAfterText),
           Say{.text = std::string(args.CheckString(1)),
               .prev = prev,
               .next = next});
}

int AskYesNoOrAccept(const Npc& npc, const ScriptArgs& args,
                     const bool accept) {
  return ScriptEngine::From(args.state())
      .Ask(
          args.state(), SpeakerWithOptions(npc, args, kOptionsAfterText),
          AskYesNo{.text = std::string(args.CheckString(1)), .accept = accept});
}

int16_t CheckLength(const ScriptArgs& args, const int index) {
  const int32_t length = args.CheckInt(index);
  if (length < 0 || length > std::numeric_limits<int16_t>::max()) {
    luaL_argerror(args.state(), index + 1, "length out of range");
  }
  return static_cast<int16_t>(length);
}

std::string MenuText(const std::string_view text,
                     const std::vector<std::string_view>& choices) {
  std::string menu(text);
  for (size_t i = 0; i < choices.size(); ++i) {
    menu += "\r\n#L";
    menu += std::to_string(i);
    menu += '#';
    menu += choices[i];
    menu += "#l";
  }
  return menu;
}

}  // namespace

LONEMS_SCRIPT_PROPERTY(Npc, id, "number") {
  return args.Return(self.speaker.template_id);
}

LONEMS_SCRIPT_METHOD(
    Npc, withinRange,
    "(self, horizontal: number, vertical: number) -> boolean") {
  const int32_t horizontal = args.CheckInt(1);
  const int32_t vertical = args.CheckInt(2);
  const user::User& user = ConversationUser(args.state());
  const game::field::Field* field = user.field();
  const game::npc::Npc* npc =
      field == nullptr ? nullptr
                       : field->npc_pool().Find(
                             user.conversation().selected_npc_object_id());
  return args.Return(npc != nullptr &&
                     npc->template_id() == self.speaker.template_id &&
                     std::abs(user.position().x - npc->x()) <= horizontal &&
                     std::abs(user.position().y - npc->y()) <= vertical);
}

LONEMS_SCRIPT_METHOD(Npc, speaker, "(self, templateId: number) -> Npc") {
  Npc speaker = self;
  speaker.speaker.template_id = args.CheckInt(1);
  return args.ReturnObject(speaker);
}

LONEMS_SCRIPT_METHOD(Npc, sayNext,
                     "(self, text: string, options: DialogOptions?) -> ()") {
  return AskSay(self, args, false, true);
}

LONEMS_SCRIPT_METHOD(Npc, sayNextPrev,
                     "(self, text: string, options: DialogOptions?) -> ()") {
  return AskSay(self, args, true, true);
}

LONEMS_SCRIPT_METHOD(Npc, sayPrev,
                     "(self, text: string, options: DialogOptions?) -> ()") {
  return AskSay(self, args, true, false);
}

LONEMS_SCRIPT_METHOD(Npc, sayOk,
                     "(self, text: string, options: DialogOptions?) -> ()") {
  return AskSay(self, args, false, false);
}

LONEMS_SCRIPT_METHOD(Npc, sayImage, "(self, path: string | {string}) -> ()") {
  SayImage message;
  if (args.IsString(1)) {
    message.images.emplace_back(args.CheckString(1));
  } else {
    for (const std::string_view image : args.CheckStringList(1)) {
      message.images.emplace_back(image);
    }
  }
  if (message.images.empty() ||
      message.images.size() > game::constants::kMaxSayImages) {
    luaL_argerror(args.state(), 2, "1 to 16 images");
  }
  for (const std::string& image : message.images) {
    if (image.empty() || image.size() > game::constants::kMaxScriptPathLength) {
      luaL_argerror(args.state(), 2, "image paths hold 1 to 256 characters");
    }
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker, std::move(message));
}

LONEMS_SCRIPT_METHOD(
    Npc, askYesNo, "(self, text: string, options: DialogOptions?) -> boolean") {
  return AskYesNoOrAccept(self, args, false);
}

LONEMS_SCRIPT_METHOD(
    Npc, askAccept,
    "(self, text: string, options: DialogOptions?) -> boolean") {
  return AskYesNoOrAccept(self, args, true);
}

LONEMS_SCRIPT_METHOD(Npc, askText,
                     "(self, text: string, defaultText: string, minLength: "
                     "number, maxLength: number) -> string") {
  const int16_t min_length = CheckLength(args, 3);
  const int16_t max_length = CheckLength(args, 4);
  if (min_length > max_length) {
    luaL_argerror(args.state(), 5, "maxLength below minLength");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskText{.text = std::string(args.CheckString(1)),
                   .default_text = std::string(args.CheckString(2)),
                   .min_length = min_length,
                   .max_length = max_length});
}

LONEMS_SCRIPT_METHOD(Npc, askNumber,
                     "(self, text: string, default: number, min: number, max: "
                     "number) -> number") {
  const int32_t min = args.CheckInt(3);
  const int32_t max = args.CheckInt(4);
  if (min > max) {
    luaL_argerror(args.state(), 5, "max below min");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskNumber{.text = std::string(args.CheckString(1)),
                     .default_number = args.CheckInt(2),
                     .min = min,
                     .max = max});
}

namespace {

// Each pet is an SN as a string, since a Luau number loses 64 bit values
int AskPetDialog(const Npc& self, const ScriptArgs& args,
                 const ScriptMessageType type, const std::string_view text,
                 const int list_arg, const bool all_flag) {
  const std::vector<std::string_view> list = args.CheckStringList(list_arg);
  if (list.empty() || list.size() > kMaxPetDialogEntries) {
    luaL_argerror(args.state(), list_arg + 1, "bad pet list");
  }
  std::vector<int64_t> pets;
  pets.reserve(list.size());
  for (const std::string_view entry : list) {
    int64_t pet = 0;
    const auto [end, error] =
        std::from_chars(entry.data(), entry.data() + entry.size(), pet);
    if (error != std::errc{} || end != entry.data() + entry.size()) {
      luaL_argerror(args.state(), list_arg + 1, "pet is not an SN");
    }
    pets.push_back(pet);
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskPet{.type = type,
                  .text = std::string(text),
                  .pets = std::move(pets),
                  .all_flag = all_flag});
}

}  // namespace

LONEMS_SCRIPT_METHOD(Npc, askPet,
                     "(self, text: string, pets: {string}) -> string") {
  return AskPetDialog(self, args, ScriptMessageType::kAskPet,
                      args.CheckString(1), 2, false);
}

LONEMS_SCRIPT_METHOD(Npc, askPetAll,
                     "(self, text: string, pets: {string}, flag: boolean?) -> "
                     "string") {
  return AskPetDialog(self, args, ScriptMessageType::kAskPetAll,
                      args.CheckString(1), 2, args.OptBool(3, false));
}

LONEMS_SCRIPT_METHOD(Npc, askActionPetEvolution,
                     "(self, pets: {string}) -> string") {
  return AskPetDialog(self, args, ScriptMessageType::kAskActionPetEvolution,
                      std::string_view{}, 1, false);
}

namespace {

std::vector<int32_t> CheckAvatarCandidates(const ScriptArgs& args,
                                           const int index) {
  std::vector<int32_t> candidates =
      args.CheckIntList(index, game::character::kMaxAvatarCandidates + 1);
  if (candidates.empty() ||
      candidates.size() > game::character::kMaxAvatarCandidates) {
    luaL_argerror(args.state(), index + 1, "1 to 255 candidates");
  }
  const game::character::LookKind kind =
      game::character::LookKindOf(candidates.front());
  for (const int32_t candidate : candidates) {
    if (game::character::LookKindOf(candidate) != kind ||
        !game::character::IsValidLook(kind, candidate)) {
      luaL_argerror(args.state(), index + 1,
                    "candidates must be one kind of look");
    }
  }
  return candidates;
}

int32_t CurrentHair(const ScriptArgs& args) {
  return ConversationUser(args.state()).character_data().character_stat().hair;
}

int AskAvatarExDialog(const Npc& self, const ScriptArgs& args,
                      const ScriptMessageType type) {
  const std::string_view text = args.CheckString(1);
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskAvatarEx{.type = type,
                       .text = std::string(text),
                       .candidates = CheckAvatarCandidates(args, 2),
                       .angelic_buster = kPreviewDressUpLook,
                       .zero_beta = kPreviewZeroBetaLook,
                       .current_hair = CurrentHair(args)});
}

int AskAvatarListDialog(const Npc& self, const ScriptArgs& args,
                        const ScriptMessageType type) {
  const std::string_view text = args.CheckString(1);
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskAvatarList{.type = type,
                         .text = std::string(text),
                         .candidates = CheckAvatarCandidates(args, 2),
                         .current_hair = CurrentHair(args)});
}

uint32_t CheckUnsigned(const ScriptArgs& args, const int index) {
  const int32_t value = args.CheckInt(index);
  if (value < 0) {
    luaL_argerror(args.state(), index + 1, "must not be negative");
  }
  return static_cast<uint32_t>(value);
}

int32_t CheckNonNegative(const ScriptArgs& args, const int index) {
  return static_cast<int32_t>(CheckUnsigned(args, index));
}

std::pair<std::string, std::vector<int32_t>> CheckMenuText(
    const ScriptArgs& args, const int index) {
  std::string text(args.CheckString(index));
  if (text.size() > net::kMaxPacketSize) {
    luaL_argerror(args.state(), index + 1, "text is longer than a packet");
  }
  std::vector<int32_t> selections = FindMenuSelections(text);
  if (selections.empty()) {
    luaL_argerror(args.state(), index + 1, "text has no #L<n># choices");
  }
  return {std::move(text), std::move(selections)};
}

IllustrationImage CheckIllustrationImage(const ScriptArgs& args,
                                         const int index) {
  return IllustrationImage{.illustration_id = CheckUnsigned(args, index),
                           .face = args.CheckInt(index + 1)};
}

IllustrationLayout CheckSingleIllustration(const ScriptArgs& args,
                                           const int index) {
  const int32_t side = args.OptInt(index + 2, 0);
  if (!std::in_range<uint8_t>(side)) {
    luaL_argerror(args.state(), index + 3, "side 0 to 255");
  }
  return IllustrationLayout{.first = CheckIllustrationImage(args, index),
                            .second = std::nullopt,
                            .side = static_cast<uint8_t>(side)};
}

IllustrationLayout CheckDualIllustration(const ScriptArgs& args,
                                         const int index) {
  return IllustrationLayout{.first = CheckIllustrationImage(args, index),
                            .second = CheckIllustrationImage(args, index + 2),
                            .side = 0};
}

int SayIllustrationDialog(const Npc& self, const ScriptArgs& args,
                          const IllustrationLayout& layout,
                          const int buttons_index) {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           SayIllustration{.text = std::string(args.CheckString(1)),
                           .prev = args.OptBool(buttons_index, false),
                           .next = args.OptBool(buttons_index + 1, true),
                           .layout = layout});
}

int AskYesNoIllustrationDialog(const Npc& self, const ScriptArgs& args,
                               const IllustrationLayout& layout,
                               const bool accept) {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskYesNoIllustration{.text = std::string(args.CheckString(1)),
                                .accept = accept,
                                .layout = layout});
}

int AskMenuIllustrationDialog(const Npc& self, const ScriptArgs& args,
                              const IllustrationLayout& layout) {
  auto [text, selections] = CheckMenuText(args, 1);
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskMenuIllustration{.text = std::move(text),
                               .selections = std::move(selections),
                               .layout = layout});
}

int AskCustomMixHairDialog(const Npc& self, const ScriptArgs& args,
                           const ScriptMessageType type) {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskCustomMixHair{.type = type,
                            .angelic_buster = kPreviewDressUpLook,
                            .zero_mode = CheckNonNegative(args, 2),
                            .mix_ratio = CheckNonNegative(args, 3),
                            .text = std::string(args.CheckString(1))});
}

}  // namespace

LONEMS_SCRIPT_METHOD(Npc, askAvatar,
                     "(self, text: string, candidates: {number}) -> number") {
  return AskAvatarExDialog(self, args, ScriptMessageType::kAskAvatarEx);
}

LONEMS_SCRIPT_METHOD(Npc, askAvatarNoEcho,
                     "(self, text: string, candidates: {number}) -> number") {
  return AskAvatarExDialog(self, args, ScriptMessageType::kAskAvatarExNoEcho);
}

LONEMS_SCRIPT_METHOD(Npc, askUnknownAvatar35,
                     "(self, text: string, candidates: {number}) -> boolean") {
  return AskAvatarExDialog(self, args, ScriptMessageType::kUnknownAskAvatar35);
}

LONEMS_SCRIPT_METHOD(Npc, askAndroid,
                     "(self, text: string, candidates: {number}) -> number") {
  return AskAvatarListDialog(self, args, ScriptMessageType::kAskAndroid);
}

LONEMS_SCRIPT_METHOD(Npc, askAvatarRecolor,
                     "(self, text: string, candidates: {number}) -> number") {
  return AskAvatarListDialog(self, args, ScriptMessageType::kAskAvatarRecolor);
}

LONEMS_SCRIPT_METHOD(Npc, askAvatarZero,
                     "(self, text: string, alpha: {number}, beta: {number}) "
                     "-> {number}") {
  const std::string_view text = args.CheckString(1);
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskAvatarExZero{.type = ScriptMessageType::kAskAvatarExZero,
                           .text = std::string(text),
                           .first_slot = 0,
                           .first = CheckAvatarCandidates(args, 2),
                           .second_slot = 1,
                           .second = CheckAvatarCandidates(args, 3),
                           .current_hair = CurrentHair(args)});
}

LONEMS_SCRIPT_METHOD(Npc, askUnknownAvatar36,
                     "(self, text: string, firstSlot: number, first: "
                     "{number}, secondSlot: number, second: {number}) -> "
                     "boolean") {
  const std::string_view text = args.CheckString(1);
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskAvatarExZero{.type = ScriptMessageType::kUnknownAskAvatar36,
                           .text = std::string(text),
                           .first_slot = CheckUnsigned(args, 2),
                           .first = CheckAvatarCandidates(args, 3),
                           .second_slot = CheckUnsigned(args, 4),
                           .second = CheckAvatarCandidates(args, 5),
                           .current_hair = CurrentHair(args)});
}

LONEMS_SCRIPT_METHOD(Npc, askQuiz,
                     "(self, title: string, problem: string, hint: string, "
                     "minLength: number, maxLength: number, timeLimit: "
                     "number) -> string") {
  const int32_t min_length = CheckNonNegative(args, 4);
  const int32_t max_length = CheckNonNegative(args, 5);
  if (min_length > max_length) {
    luaL_argerror(args.state(), 6, "maxLength below minLength");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskQuiz{.title = std::string(args.CheckString(1)),
                   .problem = std::string(args.CheckString(2)),
                   .hint = std::string(args.CheckString(3)),
                   .min_length = min_length,
                   .max_length = max_length,
                   .time_limit_seconds = CheckNonNegative(args, 6)});
}

LONEMS_SCRIPT_METHOD(Npc, askSpeedQuiz,
                     "(self, quizType: number, objectId: number, correct: "
                     "number, remaining: number, timeLimit: number) -> "
                     "string") {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskSpeedQuiz{.quiz_type = args.CheckInt(1),
                        .object_id = args.CheckInt(2),
                        .correct = CheckNonNegative(args, 3),
                        .remaining = CheckNonNegative(args, 4),
                        .time_limit_seconds = CheckNonNegative(args, 5)});
}

LONEMS_SCRIPT_METHOD(Npc, askIcQuiz,
                     "(self, question: string, hint: string, timeLimit: "
                     "number) -> string") {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskIcQuiz{.question = std::string(args.CheckString(1)),
                     .hint = std::string(args.CheckString(2)),
                     .time_limit_seconds = CheckNonNegative(args, 3)});
}

LONEMS_SCRIPT_METHOD(Npc, askBoxText,
                     "(self, text: string, defaultText: string, columns: "
                     "number, lines: number) -> string") {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskBoxText{.text = std::string(args.CheckString(1)),
                      .default_text = std::string(args.CheckString(2)),
                      .columns = CheckLength(args, 3),
                      .lines = CheckLength(args, 4)});
}

LONEMS_SCRIPT_METHOD(Npc, askBoxTextBgImg,
                     "(self, bgType: number, text: string, defaultText: "
                     "string, columns: number, lines: number, param376: "
                     "number, param380: number) -> string") {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskBoxTextBgImg{.bg_type = CheckLength(args, 1),
                           .text = std::string(args.CheckString(2)),
                           .default_text = std::string(args.CheckString(3)),
                           .columns = CheckLength(args, 4),
                           .lines = CheckLength(args, 5),
                           .unknown_bg_param376 = CheckLength(args, 6),
                           .unknown_bg_param380 = CheckLength(args, 7)});
}

LONEMS_SCRIPT_METHOD(Npc, askSlideMenu,
                     "(self, slideType: number, default: number, buttons: "
                     "string, selections: {number}) -> number") {
  const uint32_t slide_type = CheckUnsigned(args, 1);
  if (slide_type > AskSlideMenu::kMaxSlideType) {
    luaL_argerror(args.state(), 2, "slideType 0 to 6");
  }
  std::vector<int32_t> selections =
      args.CheckIntList(4, game::character::kMaxAvatarCandidates + 1);
  if (selections.empty() ||
      selections.size() > game::character::kMaxAvatarCandidates) {
    luaL_argerror(args.state(), 5, "1 to 255 selections");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskSlideMenu{.slide_type = slide_type,
                        .default_selection = args.CheckInt(2),
                        .buttons = std::string(args.CheckString(3)),
                        .selections = std::move(selections)});
}

LONEMS_SCRIPT_METHOD(Npc, askAngelicBuster, "(self) -> boolean") {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker, AskAngelicBuster{});
}

LONEMS_SCRIPT_METHOD(Npc, sayIllustration,
                     "(self, text: string, illustrationId: number, face: "
                     "number, side: number?, prev: boolean?, next: boolean?) "
                     "-> boolean") {
  return SayIllustrationDialog(self, args, CheckSingleIllustration(args, 2), 5);
}

LONEMS_SCRIPT_METHOD(Npc, sayDualIllustration,
                     "(self, text: string, firstId: number, firstFace: "
                     "number, secondId: number, secondFace: number, prev: "
                     "boolean?, next: boolean?) -> boolean") {
  return SayIllustrationDialog(self, args, CheckDualIllustration(args, 2), 6);
}

LONEMS_SCRIPT_METHOD(Npc, askYesNoIllustration,
                     "(self, text: string, illustrationId: number, face: "
                     "number, side: number?) -> boolean") {
  return AskYesNoIllustrationDialog(self, args,
                                    CheckSingleIllustration(args, 2), false);
}

LONEMS_SCRIPT_METHOD(Npc, askAcceptIllustration,
                     "(self, text: string, illustrationId: number, face: "
                     "number, side: number?) -> boolean") {
  return AskYesNoIllustrationDialog(self, args,
                                    CheckSingleIllustration(args, 2), true);
}

LONEMS_SCRIPT_METHOD(Npc, askYesNoDualIllustration,
                     "(self, text: string, firstId: number, firstFace: "
                     "number, secondId: number, secondFace: number) -> "
                     "boolean") {
  return AskYesNoIllustrationDialog(self, args, CheckDualIllustration(args, 2),
                                    false);
}

LONEMS_SCRIPT_METHOD(Npc, askAcceptDualIllustration,
                     "(self, text: string, firstId: number, firstFace: "
                     "number, secondId: number, secondFace: number) -> "
                     "boolean") {
  return AskYesNoIllustrationDialog(self, args, CheckDualIllustration(args, 2),
                                    true);
}

LONEMS_SCRIPT_METHOD(Npc, askMenuIllustration,
                     "(self, text: string, illustrationId: number, face: "
                     "number, side: number?) -> number") {
  return AskMenuIllustrationDialog(self, args,
                                   CheckSingleIllustration(args, 2));
}

LONEMS_SCRIPT_METHOD(Npc, askMenuDualIllustration,
                     "(self, text: string, firstId: number, firstFace: "
                     "number, secondId: number, secondFace: number) -> "
                     "number") {
  return AskMenuIllustrationDialog(self, args, CheckDualIllustration(args, 2));
}

LONEMS_SCRIPT_METHOD(Npc, askWeaponBox,
                     "(self, text: string, echo: number, items: {number}) -> "
                     "number") {
  std::vector<int32_t> items =
      args.CheckIntList(3, game::character::kMaxAvatarCandidates + 1);
  if (items.empty() || items.size() > game::character::kMaxAvatarCandidates) {
    luaL_argerror(args.state(), 4, "1 to 255 items");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskWeaponBox{.text = std::string(args.CheckString(1)),
                        .unknown_echo = args.CheckInt(2),
                        .items = std::move(items)});
}

LONEMS_SCRIPT_METHOD(Npc, askUserSurvey,
                     "(self, surveyType: number, showEndButton: boolean, "
                     "text: string) -> string") {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskUserSurvey{.survey_type = args.CheckInt(1),
                         .show_end_button = args.OptBool(2, false),
                         .text = std::string(args.CheckString(3))});
}

LONEMS_SCRIPT_METHOD(Npc, askMixHair,
                     "(self, text: string, mixColors: {number}, hair: number) "
                     "-> boolean") {
  constexpr size_t kMaxMixValues = 6;
  std::vector<int32_t> mix_colors = args.CheckIntList(2, kMaxMixValues + 1);
  if (mix_colors.size() != kMaxMixValues / 2 &&
      mix_colors.size() != kMaxMixValues) {
    luaL_argerror(args.state(), 3, "3 or 6 mix values");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskMixHair{.angelic_buster = kPreviewDressUpLook,
                      .zero_beta = kPreviewZeroBetaLook,
                      .text = std::string(args.CheckString(1)),
                      .mix_colors = std::move(mix_colors),
                      .hair = args.CheckInt(3)});
}

LONEMS_SCRIPT_METHOD(Npc, askMixHairExZero,
                     "(self, text: string, mixColors: {number}, alphaHair: "
                     "number, betaHair: number) -> boolean") {
  constexpr size_t kMixValues = 6;
  std::vector<int32_t> mix_colors = args.CheckIntList(2, kMixValues + 1);
  if (mix_colors.size() != kMixValues) {
    luaL_argerror(args.state(), 3, "6 mix values");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskMixHairExZero{.text = std::string(args.CheckString(1)),
                            .mix_colors = std::move(mix_colors),
                            .alpha_hair = args.CheckInt(3),
                            .beta_hair = args.CheckInt(4)});
}

LONEMS_SCRIPT_METHOD(Npc, askCustomMixHair,
                     "(self, text: string, zeroMode: number, mixRatio: "
                     "number) -> {number}") {
  return AskCustomMixHairDialog(self, args,
                                ScriptMessageType::kAskCustomMixHair);
}

LONEMS_SCRIPT_METHOD(Npc, askCustomMixHairAndProb,
                     "(self, text: string, zeroMode: number, mixRatio: "
                     "number) -> {number}") {
  return AskCustomMixHairDialog(self, args,
                                ScriptMessageType::kAskCustomMixHairAndProb);
}

LONEMS_SCRIPT_METHOD(Npc, askScreenShinningStarMsg, "(self) -> string") {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker, AskScreenShinningStarMsg{});
}

LONEMS_SCRIPT_METHOD(Npc, askNumberKeypad, "(self, result: number) -> string") {
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskNumberKeypad{.result = args.CheckInt(1)});
}

LONEMS_SCRIPT_METHOD(Npc, askMenu,
                     "(self, text: string, choices: {string}, options: "
                     "DialogOptions?) -> number") {
  const std::vector<std::string_view> choices = args.CheckStringList(2);
  if (choices.empty()) {
    luaL_argerror(args.state(), 3, "no choices");
  }
  std::vector<int32_t> selections(choices.size());
  for (size_t i = 0; i < selections.size(); ++i) {
    selections[i] = static_cast<int32_t>(i);
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), SpeakerWithOptions(self, args, 3),
           AskMenu{.text = MenuText(args.CheckString(1), choices),
                   .selections = std::move(selections)});
}

LONEMS_SCRIPT_METHOD(
    Npc, askMenuText,
    "(self, text: string, options: DialogOptions?) -> number") {
  std::string text(args.CheckString(1));
  if (text.size() > net::kMaxPacketSize) {
    luaL_argerror(args.state(), 2, "text is longer than a packet");
  }
  std::vector<int32_t> selections = FindMenuSelections(text);
  if (selections.empty()) {
    luaL_argerror(args.state(), 2, "text has no #L<n># choices");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), SpeakerWithOptions(self, args, kOptionsAfterText),
           AskMenu{.text = std::move(text),
                   .selections = std::move(selections)});
}

LONEMS_SCRIPT_METHOD(Npc, askSelectMenu,
                     "(self, dlgType: number, default: number) -> number") {
  const int32_t dlg_type = args.CheckInt(1);
  if (dlg_type < 0 || std::cmp_greater(dlg_type, AskSelectMenu::kMaxDlgType)) {
    luaL_argerror(args.state(), 2, "dlgType 0 or 1");
  }
  const int32_t default_selection = args.CheckInt(2);
  if (default_selection < 0 ||
      default_selection >= AskSelectMenu::kButtonCount) {
    luaL_argerror(args.state(), 3, "default 0 or 1");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskSelectMenu{.dlg_type = static_cast<uint32_t>(dlg_type),
                         .default_selection = default_selection});
}

LONEMS_SCRIPT_METHOD(Npc, openShop, "(self, shopId: number?) -> ()") {
  OpenShopAction action{.npc_template_id = self.speaker.template_id,
                        .shop_id = std::nullopt};
  if (const int32_t shop_id = args.OptInt(1, 0); shop_id != 0) {
    if (shop_id < 0) {
      luaL_argerror(args.state(), 2, "shop id must be positive");
    }
    action.shop_id = shop_id;
  }
  return ScriptEngine::From(args.state()).End(args.state(), action);
}

LONEMS_SCRIPT_METHOD(Npc, openGachapon, "(self, tab: number?) -> ()") {
  OpenGachaponAction action;
  if (!args.IsNone(1)) {
    action.tab = game::gachapon::GachaponTabFromIndex(args.CheckInt(1));
    if (!action.tab) {
      luaL_argerror(args.state(), 2, "tab must be 0 to 6");
    }
  }
  return ScriptEngine::From(args.state()).End(args.state(), action);
}

LONEMS_SCRIPT_METHOD(Npc, openTrunk, "(self) -> ()") {
  return ScriptEngine::From(args.state())
      .End(args.state(),
           OpenTrunkAction{.npc_template_id = self.speaker.template_id});
}

LONEMS_SCRIPT_METHOD(Npc, openStoreBank, "(self) -> ()") {
  return ScriptEngine::From(args.state())
      .End(args.state(),
           OpenStoreBankAction{.npc_template_id = self.speaker.template_id});
}

}  // namespace lonems::script

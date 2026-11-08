#include <lua.h>
#include <lualib.h>

#include <charconv>
#include <cstddef>
#include <cstdint>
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
#include "game/constants/script_constants.h"
#include "net/packet.h"
#include "script/binding/binding.h"
#include "script/binding/npc.h"
#include "script/binding/user.h"
#include "script/script_engine.h"
#include "script/script_message.h"
#include "script/script_message_type.h"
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
  apply("playerSpeaks", DialogParam::kPlayerAsSpeaker);
  apply("flip", DialogParam::kFlipSpeaker);
  apply("boxChat", DialogParam::kBoxChat);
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

LONEMS_SCRIPT_METHOD(Npc, askAvatar,
                     "(self, text: string, candidates: {number}) -> number") {
  const std::string_view text = args.CheckString(1);
  std::vector<int32_t> candidates =
      args.CheckIntList(2, game::character::kMaxAvatarCandidates + 1);
  if (candidates.empty() ||
      candidates.size() > game::character::kMaxAvatarCandidates) {
    luaL_argerror(args.state(), 3, "1 to 255 candidates");
  }
  const game::character::LookKind kind =
      game::character::LookKindOf(candidates.front());
  for (const int32_t candidate : candidates) {
    if (game::character::LookKindOf(candidate) != kind ||
        !game::character::IsValidLook(kind, candidate)) {
      luaL_argerror(args.state(), 3, "candidates must be one kind of look");
    }
  }
  const int32_t current_hair =
      ConversationUser(args.state()).character_data().character_stat().hair;
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskAvatarEx{.text = std::string(text),
                       .candidates = std::move(candidates),
                       .angelic_buster = kPreviewDressUpLook,
                       .zero_beta = kPreviewZeroBetaLook,
                       .current_hair = current_hair});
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

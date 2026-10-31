#include <lua.h>
#include <lualib.h>

#include <array>
#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/packet.h"
#include "script/binding/binding.h"
#include "script/binding/npc.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "script/script_message.h"
#include "script/script_message_type.h"

namespace lonems::script {

namespace {

constexpr int kOptionsAfterText = 2;
constexpr int kMaxMenuChoices = 1024;

ScriptSpeaker SpeakerWithOptions(const Npc& npc, const ScriptArgs& args,
                                 const int options_index) {
  ScriptSpeaker speaker = npc.speaker;
  if (!args.IsTable(options_index)) {
    return speaker;
  }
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

std::string TakeDialogScratch(lua_State* state) {
  if (Conversation* conversation = RunningConversation(state)) {
    std::string scratch = std::move(conversation->dialog_scratch);
    scratch.clear();
    return scratch;
  }
  return {};
}

std::string ScratchCopy(lua_State* state, const std::string_view text) {
  std::string out = TakeDialogScratch(state);
  out.assign(text);
  return out;
}

int AskSay(const Npc& npc, const ScriptArgs& args, const bool prev,
           const bool next) {
  const std::string_view text = args.CheckString(1);
  const ScriptSpeaker speaker =
      SpeakerWithOptions(npc, args, kOptionsAfterText);
  return ScriptEngine::From(args.state())
      .Ask(args.state(), speaker,
           Say{.text = ScratchCopy(args.state(), text),
               .prev = prev,
               .next = next});
}

int AskYesNoOrAccept(const Npc& npc, const ScriptArgs& args,
                     const bool accept) {
  const std::string_view text = args.CheckString(1);
  const ScriptSpeaker speaker =
      SpeakerWithOptions(npc, args, kOptionsAfterText);
  return ScriptEngine::From(args.state())
      .Ask(args.state(), speaker,
           AskYesNo{.text = ScratchCopy(args.state(), text), .accept = accept});
}

int16_t CheckLength(const ScriptArgs& args, const int index) {
  const int32_t length = args.CheckInt(index);
  if (length < 0 || length > std::numeric_limits<int16_t>::max()) {
    luaL_argerror(args.state(), index + 1, "length out of range");
  }
  return static_cast<int16_t>(length);
}

std::string BuildMenuTextFromTable(lua_State* state,
                                   const std::string_view header,
                                   const int stack_index, const int count) {
  size_t total_len = header.size();
  for (int i = 1; i <= count; ++i) {
    lua_rawgeti(state, stack_index, i);
    size_t length = 0;
    const char* item = lua_tolstring(state, -1, &length);
    if (item == nullptr || lua_type(state, -1) != LUA_TSTRING) {
      luaL_argerror(state, stack_index, "list of strings expected");
    }
    total_len += 8 + length;
    lua_pop(state, 1);
  }
  std::string menu = TakeDialogScratch(state);
  if (menu.capacity() < total_len) {
    menu.reserve(total_len);
  }
  menu.assign(header);
  std::array<char, 16> digits{};
  for (int i = 0; i < count; ++i) {
    lua_rawgeti(state, stack_index, i + 1);
    size_t length = 0;
    const char* item = lua_tolstring(state, -1, &length);
    menu.append("\r\n#L", 4);
    const auto [end, _] =
        std::to_chars(digits.data(), digits.data() + digits.size(), i);
    menu.append(digits.data(), static_cast<size_t>(end - digits.data()));
    menu.push_back('#');
    menu.append(item, length);
    menu.append("#l", 2);
    lua_pop(state, 1);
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
  const std::string_view text = args.CheckString(1);
  const int32_t default_number = args.CheckInt(2);
  const int32_t min = args.CheckInt(3);
  const int32_t max = args.CheckInt(4);
  if (min > max) {
    luaL_argerror(args.state(), 5, "max below min");
  }
  return ScriptEngine::From(args.state())
      .Ask(args.state(), self.speaker,
           AskNumber{.text = ScratchCopy(args.state(), text),
                     .default_number = default_number,
                     .min = min,
                     .max = max});
}

LONEMS_SCRIPT_METHOD(Npc, askMenu,
                     "(self, text: string, choices: {string}, options: "
                     "DialogOptions?) -> number") {
  lua_State* state = args.state();
  const std::string_view header = args.CheckString(1);
  const int choices_stack = args.stack_index(2);
  luaL_checktype(state, choices_stack, LUA_TTABLE);
  const int count = lua_objlen(state, choices_stack);
  if (count > kMaxMenuChoices) {
    luaL_argerror(state, choices_stack, "list is too long");
  }
  if (count <= 0) {
    luaL_argerror(state, 3, "no choices");
  }
  const ScriptSpeaker speaker = SpeakerWithOptions(self, args, 3);
  std::string menu =
      BuildMenuTextFromTable(state, header, choices_stack, count);
  return ScriptEngine::From(state).Ask(
      state, speaker,
      AskMenu{.text = std::move(menu),
              .selections = {},
              .sequential_count = static_cast<int32_t>(count)});
}

LONEMS_SCRIPT_METHOD(
    Npc, askMenuText,
    "(self, text: string, options: DialogOptions?) -> number") {
  const std::string_view raw = args.CheckString(1);
  if (raw.size() > net::kMaxPacketSize) {
    luaL_argerror(args.state(), 2, "text is longer than a packet");
  }
  std::vector<int32_t> selections = FindMenuSelections(raw);
  if (selections.empty()) {
    luaL_argerror(args.state(), 2, "text has no #L<n># choices");
  }
  const ScriptSpeaker speaker = SpeakerWithOptions(self, args, kOptionsAfterText);
  return ScriptEngine::From(args.state())
      .Ask(args.state(), speaker,
           AskMenu{.text = ScratchCopy(args.state(), raw),
                   .selections = std::move(selections)});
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

}  // namespace lonems::script

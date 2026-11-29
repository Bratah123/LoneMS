#include <lua.h>
#include <lualib.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/script/script_constants.h"
#include "game/field/field.h"
#include "game/field/pool/npc_pool.h"
#include "game/npc/npc.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/npc_pool_packet.h"
#include "net/packets/user/in_game_direction_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "script/binding/binding.h"
#include "script/binding/npc.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "script/script_message.h"
#include "user/direction_mode.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "user/key_mapped/key_mapped_data.h"
#include "user/script/user_conversation.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::script {

namespace {

namespace packets = net::packets::user;
using game::constants::kDirectionAnswerSlack;
using game::constants::kMaxDirectionWaitMs;
using user::InGameForcedFlip;
using user::InGameForcedInput;
using user::InGameForcedMove;

// OnInGameDirectionEvent 0x8F80A8 plays case 0 only up to this action
constexpr int32_t kMaxOneTimeAction = 0x461;

template <typename T>
struct NamedValue {
  std::string_view name;
  T value;
};

constexpr std::array kForcedInputs = {
    NamedValue<InGameForcedInput>{.name = "none",
                                  .value = InGameForcedInput::kNone},
    NamedValue<InGameForcedInput>{.name = "left",
                                  .value = InGameForcedInput::kLeft},
    NamedValue<InGameForcedInput>{.name = "right",
                                  .value = InGameForcedInput::kRight},
    NamedValue<InGameForcedInput>{.name = "up",
                                  .value = InGameForcedInput::kUp},
    NamedValue<InGameForcedInput>{.name = "down",
                                  .value = InGameForcedInput::kDown},
    NamedValue<InGameForcedInput>{.name = "jumpLeft",
                                  .value = InGameForcedInput::kJumpLeft},
    NamedValue<InGameForcedInput>{.name = "jumpRight",
                                  .value = InGameForcedInput::kJumpRight},
    NamedValue<InGameForcedInput>{.name = "jumpUp",
                                  .value = InGameForcedInput::kJumpUp},
    NamedValue<InGameForcedInput>{.name = "downJump",
                                  .value = InGameForcedInput::kDownJump},
};

constexpr std::array kForcedMoves = {
    NamedValue<InGameForcedMove>{.name = "left",
                                 .value = InGameForcedMove::kLeft},
    NamedValue<InGameForcedMove>{.name = "right",
                                 .value = InGameForcedMove::kRight},
    NamedValue<InGameForcedMove>{.name = "up", .value = InGameForcedMove::kUp},
    NamedValue<InGameForcedMove>{.name = "down",
                                 .value = InGameForcedMove::kDown},
};

constexpr std::array kMessageKinds = {
    NamedValue<packets::ChatLogType>{.name = "system",
                                     .value = packets::ChatLogType::kSystem},
    NamedValue<packets::ChatLogType>{.name = "notice",
                                     .value = packets::ChatLogType::kNotice},
    NamedValue<packets::ChatLogType>{.name = "gameDesc",
                                     .value = packets::ChatLogType::kGameDesc},
};

template <typename T, size_t N>
T CheckName(const ScriptArgs& args, const int index,
            const std::array<NamedValue<T>, N>& names, const char* expected) {
  const std::string_view name = args.CheckString(index);
  for (const NamedValue<T>& entry : names) {
    if (entry.name == name) {
      return entry.value;
    }
  }
  luaL_argerror(args.state(), args.stack_index(index), expected);
}

std::string_view CheckPath(const ScriptArgs& args, const int index) {
  const std::string_view path = args.CheckString(index);
  if (path.empty() || path.size() > game::constants::kMaxScriptPathLength) {
    luaL_argerror(args.state(), args.stack_index(index),
                  "path must hold 1 to 256 characters");
  }
  return path;
}

int32_t CheckAtLeast(const ScriptArgs& args, const int index,
                     const int32_t min) {
  const int32_t value = args.CheckInt(index);
  if (value < min) {
    luaL_argerror(args.state(), args.stack_index(index), "value too small");
  }
  return value;
}

int32_t CheckSkill(const ScriptArgs& args, const int index) {
  const int32_t skill_id = args.CheckInt(index);
  if (wz::SkillInfo::Get().GetSkill(skill_id) == nullptr) {
    luaL_argerror(args.state(), args.stack_index(index), "no Skill.wz skill");
  }
  return skill_id;
}

int32_t CheckWaitMs(const ScriptArgs& args, const int index) {
  const int32_t value = args.CheckInt(index);
  if (value < 0 || value > kMaxDirectionWaitMs) {
    luaL_argerror(args.state(), args.stack_index(index), "0 ms to 10 minutes");
  }
  return value;
}

template <typename T>
T CheckRange(const ScriptArgs& args, const int index) {
  const int32_t value = args.CheckInt(index);
  if (!std::in_range<T>(value)) {
    luaL_argerror(args.state(), args.stack_index(index), "value out of range");
  }
  return static_cast<T>(value);
}

// Closing this conversation early then releases the user's direction modes
void MarkScene(lua_State* state) {
  if (Conversation* conversation = RunningConversation(state)) {
    conversation->direction_scene = true;
  }
}

// The user of this conversation, standing in a field so LP 380 / 640 land
user::User& SceneUser(const User& self, const ScriptArgs& args) {
  user::User& user = ResolveUser(self, args.state());
  if (user.field() == nullptr) {
    luaL_error(args.state(), "the user is not in a field");
  }
  return user;
}

void CheckPacketSize(const ScriptArgs& args, const net::OutPacket& packet) {
  if (packet.size() > net::kMaxPacketSize) {
    luaL_error(args.state(), "the event is %d bytes, a packet holds %d",
               static_cast<int>(packet.size()),
               static_cast<int>(net::kMaxPacketSize));
  }
}

int SendEvent(const User& self, const ScriptArgs& args,
              const net::OutPacket& packet) {
  CheckPacketSize(args, packet);
  MarkScene(args.state());
  return args.Return(
      SceneUser(self, args).conversation().SendInGameDirectionEvent(packet));
}

void SendToUser(const User& self, const ScriptArgs& args,
                const net::OutPacket& packet) {
  CheckPacketSize(args, packet);
  SceneUser(self, args).socket().SendPacket(packet);
}

// A yielding ask is never answered while the in-game direction mode is off
user::User& AskUser(const User& self, const ScriptArgs& args) {
  user::User& user = SceneUser(self, args);
  if (!user.conversation().in_game_direction_mode()) {
    luaL_error(args.state(), "needs user:setInGameDirectionMode(true) first");
  }
  MarkScene(args.state());
  return user;
}

int AskExclusive(const User& self, const ScriptArgs& args,
                 const DirectionAskKind kind, const net::OutPacket& packet,
                 const int32_t wait_ms) {
  user::User& user = AskUser(self, args);
  const std::chrono::milliseconds wait(wait_ms);
  user.conversation().direction_state().set_exclusive_until(
      std::chrono::steady_clock::now() + wait + kDirectionAnswerSlack);
  return ScriptEngine::From(args.state())
      .AskDirection(args.state(), DirectionAsk{.kind = kind}, packet, wait);
}

int AskCamera(const User& self, const ScriptArgs& args,
              const net::OutPacket& packet) {
  AskUser(self, args).conversation().direction_state().set_camera_moved(true);
  return ScriptEngine::From(args.state())
      .AskDirection(args.state(),
                    DirectionAsk{.kind = DirectionAskKind::kCamera}, packet,
                    std::chrono::milliseconds::zero());
}

int AskMonologue(const User& self, const ScriptArgs& args,
                 const net::OutPacket& packet) {
  static_cast<void>(AskUser(self, args));
  return ScriptEngine::From(args.state())
      .AskDirection(args.state(), MonologueAsk{}, packet,
                    std::chrono::milliseconds::zero());
}

}  // namespace

LONEMS_SCRIPT_PROPERTY(User, morph, "number") {
  return args.Return(ResolveUser(self, args.state())
                         .buffs()
                         .temporary_stats()
                         .GetValue(game::stat::CharacterTemporaryStat::kMorph));
}

LONEMS_SCRIPT_METHOD(User, setDirectionMode,
                     "(self, set: boolean, delay: number?) -> ()") {
  const bool set = args.OptBool(1, true);
  const int32_t delay_ms = args.OptInt(2, 0);
  if (delay_ms < 0) {
    luaL_error(args.state(), "setDirectionMode delay must not be negative");
  }
  if (set) {
    MarkScene(args.state());
  }
  ResolveUser(self, args.state())
      .conversation()
      .SetDirectionMode(set, delay_ms);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, setInGameDirectionMode,
                     "(self, set: boolean?, options: { blackFrame: boolean?, "
                     "frameArg: number? }?) -> ()") {
  user::InGameDirectionFrame frame;
  frame.black_frame = args.OptTableBool(2, "blackFrame").value_or(false);
  if (const std::optional<int32_t> frame_arg =
          args.OptTableInt(2, "frameArg")) {
    if (!std::in_range<uint8_t>(*frame_arg)) {
      luaL_argerror(args.state(), args.stack_index(2), "frameArg");
    }
    frame.frame_arg = static_cast<uint8_t>(*frame_arg);
  }
  const bool set = args.OptBool(1, true);
  if (set) {
    MarkScene(args.state());
  }
  ResolveUser(self, args.state())
      .conversation()
      .SetInGameDirectionMode(set, frame);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, setStandAlone, "(self, on: boolean) -> ()") {
  const bool on = args.OptBool(1, true);
  if (on) {
    MarkScene(args.state());
  }
  SceneUser(self, args).conversation().SetStandAloneMode(on);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, forceFlip, "(self, facing: string) -> boolean") {
  const std::string_view facing = args.CheckString(1);
  auto flip = InGameForcedFlip::kNone;
  if (facing == "left") {
    flip = InGameForcedFlip::kLeft;
  } else if (facing == "right") {
    flip = InGameForcedFlip::kRight;
  } else if (facing != "none") {
    luaL_error(args.state(), "forceFlip facing must be left, right or none");
  }
  return args.Return(
      ResolveUser(self, args.state()).conversation().SetForcedFlip(flip));
}

LONEMS_SCRIPT_METHOD(User, oneTimeAction,
                     "(self, action: number, repeatMs: number?) -> boolean") {
  const int32_t action = args.CheckInt(1);
  if (action < 0 || action > kMaxOneTimeAction) {
    luaL_argerror(args.state(), args.stack_index(1), "action is 0 to 1121");
  }
  const int32_t repeat_ms = args.OptInt(2, 0);
  return SendEvent(self, args,
                   packets::InGameDirectionOneTimeAction(action, repeat_ms));
}

LONEMS_SCRIPT_METHOD(User, delay, "(self, ms: number) -> boolean") {
  const int32_t delay_ms = args.CheckInt(1);
  if (delay_ms <= 0 || delay_ms > kMaxDirectionWaitMs) {
    luaL_argerror(args.state(), args.stack_index(1), "1 ms to 10 minutes");
  }
  return AskExclusive(self, args, DirectionAskKind::kDelay,
                      packets::InGameDirectionDelay(delay_ms), delay_ms);
}

LONEMS_SCRIPT_METHOD(User, showDirectionEffect,
                     "(self, path: string, durationMs: number, x: number, y: "
                     "number, options: { z: number?, npc: number?, "
                     "screenLayer: boolean?, faceLayer: boolean? }?) -> "
                     "boolean") {
  packets::DirectionEffect effect{.path = CheckPath(args, 1),
                                  .duration_ms = args.CheckInt(2),
                                  .x = args.CheckInt(3),
                                  .y = args.CheckInt(4),
                                  .z = args.OptTableInt(5, "z"),
                                  .npc = std::nullopt};
  if (const std::optional<int32_t> npc = args.OptTableInt(5, "npc")) {
    effect.npc = packets::DirectionEffectNpc{
        .object_id = static_cast<uint32_t>(*npc),
        .screen_layer = static_cast<uint8_t>(
            args.OptTableBool(5, "screenLayer").value_or(false) ? 1 : 0),
        .face_layer = static_cast<uint8_t>(
            args.OptTableBool(5, "faceLayer").value_or(false) ? 1 : 0)};
  }
  return SendEvent(self, args, packets::InGameDirectionEffect(effect));
}

LONEMS_SCRIPT_METHOD(User, forcedInput, "(self, input: string) -> boolean") {
  const InGameForcedInput input =
      CheckName(args, 1, kForcedInputs,
                "expected none, left, right, up, down, jumpLeft, jumpRight, "
                "jumpUp or downJump");
  return SendEvent(self, args, packets::InGameDirectionForcedInput(input));
}

LONEMS_SCRIPT_METHOD(User, patternInput,
                     "(self, pattern: string, act: number, count: number, "
                     "timeMs: number) -> boolean") {
  const std::string_view pattern = CheckPath(args, 1);
  const int32_t act = args.CheckInt(2);
  const int32_t count = CheckAtLeast(args, 3, 1);
  const int32_t time_ms = args.CheckInt(4);
  if (time_ms <= 0 || time_ms > kMaxDirectionWaitMs) {
    luaL_argerror(args.state(), args.stack_index(4), "1 ms to 10 minutes");
  }
  return AskExclusive(
      self, args, DirectionAskKind::kPatternInput,
      packets::InGameDirectionPatternInput(pattern, act, count, time_ms),
      time_ms);
}

LONEMS_SCRIPT_METHOD(User, cameraMove,
                     "(self, x: number, y: number, speed: number) -> number") {
  const int32_t x = args.CheckInt(1);
  const int32_t y = args.CheckInt(2);
  const int32_t speed = CheckAtLeast(args, 3, 1);
  return AskCamera(self, args,
                   packets::InGameDirectionCameraMove(speed, std::pair(x, y)));
}

LONEMS_SCRIPT_METHOD(User, cameraBack, "(self, speed: number) -> number") {
  const int32_t speed = CheckAtLeast(args, 1, 1);
  return AskCamera(self, args,
                   packets::InGameDirectionCameraMove(speed, std::nullopt));
}

LONEMS_SCRIPT_METHOD(User, cameraOnNpc,
                     "(self, templateId: number) -> boolean") {
  ResolveUser(self, args.state())
      .conversation()
      .direction_state()
      .set_camera_moved(true);
  return SendEvent(self, args,
                   packets::InGameDirectionCameraOnCharacter(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, cameraZoom,
                     "(self, timeMs: number, scale: number, timePos: number, "
                     "x: number, y: number) -> number") {
  const int32_t time_ms = CheckAtLeast(args, 1, 0);
  const int32_t scale = args.CheckInt(2);
  const int32_t time_pos = args.CheckInt(3);
  const int32_t x = args.CheckInt(4);
  const int32_t y = args.CheckInt(5);
  return AskCamera(
      self, args,
      packets::InGameDirectionCameraZoom(time_ms, scale, time_pos, x, y));
}

LONEMS_SCRIPT_METHOD(User, releaseCamera, "(self) -> boolean") {
  const int sent = SendEvent(
      self, args, packets::InGameDirectionCameraReleaseFromUserPoint());
  ResolveUser(self, args.state())
      .conversation()
      .direction_state()
      .set_camera_moved(true);
  return sent;
}

LONEMS_SCRIPT_METHOD(User, cameraOnUser, "(self) -> boolean") {
  const int sent =
      SendEvent(self, args, packets::InGameDirectionCameraOnUser());
  ResolveUser(self, args.state())
      .conversation()
      .direction_state()
      .set_camera_moved(false);
  return sent;
}

LONEMS_SCRIPT_METHOD(User, setVanish, "(self, on: boolean) -> boolean") {
  return SendEvent(self, args,
                   packets::InGameDirectionVansheeMode(args.OptBool(1, true)));
}

LONEMS_SCRIPT_METHOD(User, setFaceOff, "(self, itemId: number) -> boolean") {
  return SendEvent(self, args,
                   packets::InGameDirectionFaceOff(CheckAtLeast(args, 1, 0)));
}

LONEMS_SCRIPT_METHOD(User, monologue,
                     "(self, text: string, last: boolean?) -> ()") {
  return AskMonologue(self, args,
                      packets::InGameDirectionMonologue(
                          args.CheckString(1), args.OptBool(2, false)));
}

LONEMS_SCRIPT_METHOD(User, scrollMonologue,
                     "(self, text: string, align: number, speed: number, "
                     "decTic: number, stayModal: boolean?) -> ()") {
  const std::string_view text = args.CheckString(1);
  const auto align = CheckRange<uint16_t>(args, 2);
  const int32_t speed = args.CheckInt(3);
  const int32_t dec_tic = args.CheckInt(4);
  return AskMonologue(self, args,
                      packets::InGameDirectionMonologueScroll(
                          text, args.OptBool(5, true), align, speed, dec_tic));
}

LONEMS_SCRIPT_METHOD(User, forcedLook, "(self, items: {number}) -> boolean") {
  const std::vector<int32_t> items =
      args.CheckIntList(1, game::constants::kMaxForcedLookItems + 1);
  if (items.size() > game::constants::kMaxForcedLookItems) {
    luaL_argerror(args.state(), args.stack_index(1), "at most 16 items");
  }
  for (const int32_t item : items) {
    if (item <= 0) {
      luaL_argerror(args.state(), args.stack_index(1),
                    "item ids must be above 0, an empty list clears");
    }
  }
  return SendEvent(self, args, packets::InGameDirectionAvatarLookSet(items));
}

LONEMS_SCRIPT_METHOD(User, showAdditionalEffect, "(self) -> boolean") {
  return SendEvent(self, args,
                   packets::InGameDirectionRemoveAdditionalEffect());
}

LONEMS_SCRIPT_METHOD(User, forcedMove,
                     "(self, direction: string, distance: number) -> boolean") {
  const InGameForcedMove move =
      CheckName(args, 1, kForcedMoves, "expected left, right, up or down");
  return SendEvent(
      self, args,
      packets::InGameDirectionForcedMove(move, CheckAtLeast(args, 2, 1)));
}

LONEMS_SCRIPT_METHOD(User, directionInput, "(self, index: number) -> boolean") {
  return SendEvent(
      self, args,
      packets::InGameDirectionInputUI(CheckRange<uint8_t>(args, 1)));
}

LONEMS_SCRIPT_METHOD(User, askDirectionInput,
                     "(self, index: number, timeoutSeconds: number) -> "
                     "boolean") {
  const auto index = CheckRange<uint8_t>(args, 1);
  const int32_t timeout_seconds = args.CheckInt(2);
  if (timeout_seconds < game::constants::kMinDirectionInputWait.count() ||
      timeout_seconds > game::constants::kMaxDirectionInputWait.count()) {
    luaL_argerror(args.state(), args.stack_index(2), "5 to 300 seconds");
  }
  static_cast<void>(AskUser(self, args));
  const net::OutPacket packet = packets::InGameDirectionInputUI(index);
  CheckPacketSize(args, packet);
  return ScriptEngine::From(args.state())
      .AskDirection(args.state(), DirectionInputAsk{}, packet,
                    std::chrono::seconds(timeout_seconds));
}

LONEMS_SCRIPT_METHOD(User, screenEffect, "(self, path: string) -> ()") {
  SendToUser(self, args,
             net::packets::field::FieldEffectScreen(CheckPath(args, 1)));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, screenAutoLetterBox,
                     "(self, path: string, z: number?) -> ()") {
  SendToUser(self, args,
             net::packets::field::FieldEffectScreenAutoLetterBox(
                 CheckPath(args, 1),
                 args.OptInt(2, net::packets::field::kScreenEffectZOffset)));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, fieldSound, "(self, path: string) -> ()") {
  SendToUser(self, args,
             net::packets::field::FieldEffectSound(CheckPath(args, 1)));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, tremble,
                     "(self, heavy: boolean, delayMs: number, force: number) "
                     "-> ()") {
  const bool heavy = args.OptBool(1, false);
  const int32_t delay_ms = CheckAtLeast(args, 2, 0);
  SendToUser(self, args,
             net::packets::field::FieldEffectTremble(
                 heavy, delay_ms, CheckRange<uint16_t>(args, 3)));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, blind,
                     "(self, on: boolean, alpha: number, r: number, g: number, "
                     "b: number, ms: number) -> ()") {
  const net::packets::field::FieldBlind blind{
      .on = args.OptBool(1, true),
      .alpha = CheckRange<uint16_t>(args, 2),
      .red = CheckRange<uint16_t>(args, 3),
      .green = CheckRange<uint16_t>(args, 4),
      .blue = CheckRange<uint16_t>(args, 5),
      .ms = CheckAtLeast(args, 6, 0)};
  SendToUser(self, args, net::packets::field::FieldEffectBlind(blind));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, changeBgm,
                     "(self, path: string, startMs: number?) -> ()") {
  const std::string_view path = CheckPath(args, 1);
  const int32_t start_ms = args.OptInt(2, 0);
  if (start_ms < 0) {
    luaL_argerror(args.state(), args.stack_index(2), "startMs below 0");
  }
  SendToUser(self, args,
             net::packets::field::FieldEffectChangeBgm(path, start_ms));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, moveParticle,
                     "(self, type: string, startX: number, startY: number, "
                     "endX: number, endY: number, moveMs: number, total: "
                     "number, sprayMin: number, sprayMax: number) -> ()") {
  const packets::MoveParticle particle{
      .type = CheckPath(args, 1),
      .start_x = CheckRange<int16_t>(args, 2),
      .start_y = CheckRange<int16_t>(args, 3),
      .end_x = CheckRange<int16_t>(args, 4),
      .end_y = CheckRange<int16_t>(args, 5),
      .move_ms = CheckRange<uint16_t>(args, 6),
      .total_count = CheckRange<uint16_t>(args, 7),
      .spray_min = CheckRange<uint16_t>(args, 8),
      .spray_max = CheckRange<uint16_t>(args, 9)};
  if (particle.spray_min > particle.spray_max) {
    luaL_argerror(args.state(), args.stack_index(8), "sprayMin > sprayMax");
  }
  SendToUser(self, args, packets::MoveParticleEff(particle));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, showAvatarOriented, "(self, path: string) -> ()") {
  SendToUser(self, args,
             packets::UserEffectLocalAvatarOriented(CheckPath(args, 1)));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(
    User, showReservedEffect,
    "(self, scene: string, screenCoord: boolean?) -> boolean") {
  const std::string_view scene = args.CheckString(1);
  return args.Return(ResolveUser(self, args.state())
                         .conversation()
                         .ShowReservedEffect(scene,
                                             std::chrono::steady_clock::now(),
                                             args.OptBool(2, false)));
}

// A speaker for dialogs in scripts with no npc global (field, portal, reactor)
LONEMS_SCRIPT_METHOD(User, speaker, "(self, templateId: number) -> Npc") {
  static_cast<void>(ResolveUser(self, args.state()));
  return args.ReturnObject(
      Npc{.speaker = ScriptSpeaker{.template_id = args.CheckInt(1)}});
}

// One line in the user's chat log, light pink by default
LONEMS_SCRIPT_METHOD(User, message,
                     "(self, text: string, kind: (\"system\" | \"notice\" | "
                     "\"gameDesc\")?) -> ()") {
  const std::string_view text = args.CheckString(1);
  if (text.size() > game::constants::kMaxScriptMessageLength) {
    luaL_argerror(args.state(), args.stack_index(1), "at most 1024 bytes");
  }
  const packets::ChatLogType kind =
      args.IsNone(2) ? packets::ChatLogType::kSystem
                     : CheckName(args, 2, kMessageKinds,
                                 "expected system, notice or gameDesc");
  SendToUser(self, args, packets::UserChatMsg(kind, text));
  return ScriptArgs::Return();
}

// The quest progress notice at the top of the screen
LONEMS_SCRIPT_METHOD(User, progressMessage, "(self, text: string) -> ()") {
  const std::string_view text = args.CheckString(1);
  if (text.empty() || text.size() > game::constants::kMaxScriptMessageLength) {
    luaL_argerror(args.state(), args.stack_index(1), "1 to 1024 bytes");
  }
  SendToUser(self, args,
             net::packets::wvs_context::ScriptProgressMessage(text));
  return ScriptArgs::Return();
}

// A top line that replaces the last one and fades out
LONEMS_SCRIPT_METHOD(User, staticScreenMessage, "(self, text: string) -> ()") {
  const std::string_view text = args.CheckString(1);
  if (text.empty() || text.size() > game::constants::kMaxScriptMessageLength) {
    luaL_argerror(args.state(), args.stack_index(1), "1 to 1024 bytes");
  }
  SendToUser(self, args,
             net::packets::wvs_context::ReplacingScreenMessage(text));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, fadeInOut,
                     "(self, fadeInMs: number, holdMs: number, fadeOutMs: "
                     "number, alpha: number) -> ()") {
  const packets::FadeInOut fade{.fade_in_ms = CheckWaitMs(args, 1),
                                .hold_ms = CheckWaitMs(args, 2),
                                .fade_out_ms = CheckWaitMs(args, 3),
                                .alpha = CheckRange<uint8_t>(args, 4)};
  SendToUser(self, args, packets::UserEffectLocalFadeInOut(fade));
  return ScriptArgs::Return();
}

// Waits for the video's end, false when the client could not play it
LONEMS_SCRIPT_METHOD(User, playVideo,
                     "(self, path: string, muteSound: boolean?) -> boolean") {
  const std::string_view path = CheckPath(args, 1);
  const bool mute_sound = args.OptBool(2, false);
  static_cast<void>(SceneUser(self, args));
  const net::OutPacket packet = packets::VideoByScript(path, mute_sound);
  CheckPacketSize(args, packet);
  return ScriptEngine::From(args.state())
      .AskDirection(args.state(), VideoAsk{}, packet,
                    game::constants::kVideoAnswerTimeout);
}

// FunckeySetByScriptOnSkill 0x16D6970 binds a learned skill and sends CP 346
LONEMS_SCRIPT_METHOD(User, setFuncKeySkill,
                     "(self, skill: number, key: number) -> ()") {
  const int32_t skill_id = CheckSkill(args, 1);
  const int32_t key = args.CheckInt(2);
  if (key < 0 || std::cmp_greater_equal(key, user::kShortcutNo)) {
    luaL_argerror(args.state(), args.stack_index(2), "key is 0 to 88");
  }
  SendToUser(self, args,
             net::packets::wvs_context::FunckeySetByScript(
                 skill_id, static_cast<uint32_t>(key)));
  return ScriptArgs::Return();
}

// FunckeyResetByScriptOnSkill 0x16CD240 sends nothing, so the server clears too
LONEMS_SCRIPT_METHOD(User, resetFuncKey, "(self, skill: number) -> ()") {
  const int32_t skill_id = CheckSkill(args, 1);
  user::User& user = SceneUser(self, args);
  user::FuncKeyMappedMan& man = user.mutable_key_mapped().func_key_mapped_man;
  const user::FuncKeyMapped bound{.type = user::FuncKeyType::kSkill,
                                  .id = skill_id};
  bool cleared = false;
  for (size_t key = 0; key < user::kShortcutNo; ++key) {
    if (man.func_key_mapped[key] == bound) {
      man.SetFuncKeyMapped(key, user::FuncKeyMapped{}, std::nullopt);
      cleared = true;
    }
  }
  if (cleared) {
    user.MarkDirty();
  }
  SendToUser(self, args,
             net::packets::wvs_context::FunckeyResetByScript(skill_id));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, funcKeyFree, "(self, key: number) -> boolean") {
  const int32_t key = args.CheckInt(1);
  if (key < 0 || std::cmp_greater_equal(key, user::kShortcutNo)) {
    luaL_argerror(args.state(), args.stack_index(1), "key is 0 to 88");
  }
  const user::FuncKeyMappedMan& man =
      ResolveUser(self, args.state()).key_mapped().func_key_mapped_man;
  return args.Return(man.func_key_mapped[static_cast<size_t>(key)].type ==
                     user::FuncKeyType::kNone);
}

// LP 828 to this user only: an Npc.wz hide NPC shown in a shared field
LONEMS_SCRIPT_METHOD(User, showNpc,
                     "(self, templateId: number, view: boolean, nameTag: "
                     "boolean?) -> boolean") {
  user::User& user = SceneUser(self, args);
  const int32_t template_id = args.CheckInt(1);
  const game::npc::NpcView view{.view = args.OptBool(2, true),
                                .name_tag = args.OptBool(3, true)};
  const game::npc::Npc* npc =
      user.field()->npc_pool().FindByTemplate(template_id);
  if (npc == nullptr) {
    return args.Return(false);
  }
  user.socket().SendPacket(
      net::packets::npc_pool::NpcViewOrHide(npc->object_id(), view));
  return args.Return(true);
}

}  // namespace lonems::script

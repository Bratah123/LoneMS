#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/constants/instance/party_quest_constants.h"
#include "game/constants/instance/the_seed_constants.h"
#include "game/constants/item/reward_constants.h"
#include "game/constants/mob/changeable_mob_constants.h"
#include "game/constants/script/script_constants.h"
#include "game/field/cook/cook.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/fps_mode/fps_mode.h"
#include "game/field/multi_stage/multi_stage.h"
#include "game/field/object_slots.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/npc_pool.h"
#include "game/field/pool/reactor_pool.h"
#include "game/field/pool/tagged_object_pool.h"
#include "game/mob/escort.h"
#include "game/mob/mob.h"
#include "game/npc/npc.h"
#include "game/reward/reward.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/field/npc_pool_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "script/binding/binding.h"
#include "script/binding/field.h"
#include "script/binding/reactor.h"
#include "script/binding/spawn.h"
#include "script/conversation.h"
#include "server/server_settings.h"
#include "user/direction_mode.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/npc_info.h"
#include "wz/string_info.h"

namespace lonems::script {

namespace {

const wz::FieldTemplate& Resolve(const Field& self, const ScriptArgs& args) {
  const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(self.field_id);
  if (field == nullptr) {
    luaL_error(args.state(), "field %d has no data", self.field_id);
  }
  return *field;
}

// The conversation user's live field, else an event hook's instance copy
game::field::Field& ResolveLive(const Field& self, const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  game::field::Field* field =
      conversation != nullptr && conversation->user != nullptr
          ? conversation->user->field()
          : nullptr;
  if ((field == nullptr || field->field_id() != self.field_id) &&
      conversation != nullptr && conversation->instance != nullptr) {
    field = conversation->instance->FindField(self.field_id);
  }
  if (field == nullptr || field->field_id() != self.field_id) {
    luaL_error(args.state(), "the user is not in field %d", self.field_id);
  }
  return *field;
}

// An instance removes its NPCs itself, a shared field when the user leaves
uint32_t ScriptNpcOwner(const game::field::Field& field,
                        const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  return field.instance() == nullptr && conversation != nullptr &&
                 conversation->user != nullptr
             ? conversation->user->character_id()
             : 0;
}

// LP 131 reaches only NPCs already in the pool, so a spawn sends it again
void SendImitatedLook(const game::field::Field& field,
                      const int32_t template_id) {
  const game::field::FieldData* data = field.field_data();
  if (data == nullptr) {
    return;
  }
  const auto found =
      std::ranges::find(data->imitated_npcs, template_id,
                        &game::field::FieldImitatedNpc::template_id);
  if (found != data->imitated_npcs.end()) {
    field.user_pool().Broadcast(
        net::packets::npc_pool::ImitatedNpcData(std::span(&*found, 1)));
  }
}

}  // namespace

// Mobs that never respawn, gone with the field. Returns their object ids
LONEMS_SCRIPT_METHOD(Field, spawnMobs,
                     "(self, mobId: number, x: number, y: number, count: "
                     "number?) -> { number }") {
  return PushSpawnedMobs(args, ResolveLive(self, args), args.CheckInt(1),
                         args.CheckInt(2), args.CheckInt(3), args.OptInt(4, 1),
                         5);
}

LONEMS_SCRIPT_METHOD(Field, spawnBlackMob,
                     "(self, mobId: number, x: number, y: number) -> number?") {
  const auto id =
      ResolveLive(self, args)
          .SpawnMob(args.CheckInt(1), args.CheckInt(2), args.CheckInt(3),
                    game::mob::MobAppearType::kBlackMob);
  if (!id) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.Return(static_cast<int64_t>(*id));
}

// The reactor's object id, 0 when the field holds the most script reactors
LONEMS_SCRIPT_METHOD(Field, spawnReactor,
                     "(self, templateId: number, x: number, y: number, flip: "
                     "boolean?) -> number") {
  return PushSpawnedReactor(args, ResolveLive(self, args), 1);
}

LONEMS_SCRIPT_METHOD(
    Field, createObstacleAtoms,
    "(self, atoms: { { type: number, x: number, y: number, speed: number, "
    "speedFactor: number, radius: number, damagePercent: number, delay: "
    "number, distance: number, angle: number } }) -> ()") {
  CreateObstacleAtoms(args, ResolveLive(self, args), 1);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Field, clearObstacleAtoms, "(self) -> ()") {
  ResolveLive(self, args).ClearObstacleAtoms();
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Field, debuffObjOn,
                     "(self, objects: { { tag: string, effect: string, kind: "
                     "number, seconds: number } }) -> ()") {
  CreateDebuffObjs(args, ResolveLive(self, args), 1);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Field, debuffObjOff, "(self) -> ()") {
  ResolveLive(self, args).DebuffObjOff();
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Field, mobCount, "(self, mobId: number?) -> number") {
  return args.Return(static_cast<int64_t>(
      ResolveLive(self, args).CountMobs(args.OptInt(1, 0))));
}

// Only one template, as the field may be shared. Returns how many left
LONEMS_SCRIPT_METHOD(Field, removeMobs, "(self, mobId: number) -> number") {
  const int32_t template_id = args.CheckInt(1);
  if (template_id <= 0) {
    luaL_argerror(args.state(), 2, "mobId must be above 0");
  }
  return args.Return(static_cast<int64_t>(
      ResolveLive(self, args)
          .RemoveMobs(template_id, game::mob::MobLeaveType::kRemove,
                      game::field::FieldClock::now())));
}

LONEMS_SCRIPT_METHOD(Field, startEncounter, "(self) -> boolean") {
  game::field::FieldInstance* instance = ResolveLive(self, args).instance();
  if (instance == nullptr) {
    return args.Return(false);
  }
  return args.Return(instance->StartEncounter(game::field::FieldClock::now()) ==
                     game::field::EncounterStartResult::kStarted);
}

LONEMS_SCRIPT_METHOD(Field, signalEncounter,
                     "(self, signal: number, value: number?) -> boolean") {
  const game::field::Field& field = ResolveLive(self, args);
  const int32_t signal = args.CheckInt(1);
  const int64_t value = args.IsNone(2) ? 0 : args.CheckInt64(2);
  game::field::FieldInstance* instance = field.instance();
  if (instance == nullptr) {
    return args.Return(false);
  }
  return args.Return(instance->SignalEncounter(field.field_id(), signal, value,
                                               game::field::FieldClock::now()));
}

LONEMS_SCRIPT_PROPERTY(Field, encounterRunning, "boolean") {
  const game::field::FieldInstance* instance =
      ResolveLive(self, args).instance();
  return args.Return(instance != nullptr &&
                     instance->running_encounter() != nullptr);
}

LONEMS_SCRIPT_PROPERTY(Field, encounterCleared, "boolean") {
  const game::field::FieldInstance* instance =
      ResolveLive(self, args).instance();
  return args.Return(instance != nullptr && instance->encounter_cleared());
}

namespace {

namespace npc_packets = net::packets::npc_pool;

// A script NPC or a placed one, by the object id spawnNpc or findNpc gave
game::npc::Npc* FindNpc(game::field::Field& field, const ScriptArgs& args,
                        const int index) {
  const int32_t object_id = args.CheckInt(index);
  return object_id > 0 ? field.npc_pool().Find(static_cast<uint32_t>(object_id))
                       : nullptr;
}

std::string_view NpcAddErrorName(const game::field::NpcAddError error) {
  switch (error) {
    case game::field::NpcAddError::kNoTemplate:
      return "no Npc.wz template";
    case game::field::NpcAddError::kFieldFull:
      return "the field holds the most script NPCs";
  }
  return "unknown";
}

}  // namespace

// The new NPC's object id, 0 when it was refused
LONEMS_SCRIPT_METHOD(Field, spawnNpc,
                     "(self, templateId: number, x: number, y: number, "
                     "options: { flip: boolean?, hide: boolean?, exact: "
                     "boolean? }?) -> number") {
  game::field::Field& field = ResolveLive(self, args);
  const game::field::ScriptNpcSpawn spawn{
      .template_id = args.CheckInt(1),
      .x = args.CheckInt(2),
      .y = args.CheckInt(3),
      .flip = args.OptTableBool(4, "flip").value_or(false),
      .hide = args.OptTableBool(4, "hide").value_or(false),
      .at_exact_point_without_floor =
          args.OptTableBool(4, "exact").value_or(false),
      .owner_id = ScriptNpcOwner(field, args)};
  if (!std::in_range<int16_t>(spawn.x) || !std::in_range<int16_t>(spawn.y)) {
    luaL_argerror(args.state(), 3, "x and y must fit 16 bits");
  }
  if (spawn.at_exact_point_without_floor) {
    const wz::NpcTemplate* npc_template =
        wz::NpcInfo::Get().GetNpcTemplate(spawn.template_id);
    if (npc_template != nullptr && npc_template->move()) {
      luaL_argerror(args.state(), args.stack_index(4),
                    "exact needs an Npc.wz template without move, a walking "
                    "NPC with no foothold falls");
    }
  }
  const std::expected<game::field::ObjectId, game::field::NpcAddError> added =
      field.npc_pool().Add(field.field_template(), spawn, field.user_pool());
  if (!added) {
    util::LogWarn("[Script] field {} refused npc {}: {}", field.field_id(),
                  spawn.template_id, NpcAddErrorName(added.error()));
    return args.Return(int64_t{0});
  }
  SendImitatedLook(field, spawn.template_id);
  return args.Return(static_cast<int64_t>(*added));
}

LONEMS_SCRIPT_METHOD(Field, removeNpc, "(self, objectId: number) -> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  const int32_t object_id = args.CheckInt(1);
  return args.Return(object_id > 0 &&
                     field.npc_pool().Remove(static_cast<uint32_t>(object_id),
                                             field.user_pool()));
}

// The object id of the first NPC of that template, 0 when none stands here
LONEMS_SCRIPT_METHOD(Field, findNpc, "(self, templateId: number) -> number") {
  const game::npc::Npc* npc =
      ResolveLive(self, args).npc_pool().FindByTemplate(args.CheckInt(1));
  return args.Return(
      static_cast<int64_t>(npc != nullptr ? npc->object_id() : 0));
}

LONEMS_SCRIPT_METHOD(Field, npcMove,
                     "(self, objectId: number, direction: string, distance: "
                     "number, speed: number) -> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  const game::npc::Npc* npc = FindNpc(field, args, 1);
  const std::string_view direction = args.CheckString(2);
  const int32_t distance = args.CheckInt(3);
  const int32_t speed = args.CheckInt(4);
  if (direction != "left" && direction != "right") {
    luaL_argerror(args.state(), 3, "expected left or right");
  }
  if (distance < 0 || speed <= 0) {
    luaL_argerror(args.state(), 4, "distance below 0 or speed not above 0");
  }
  const wz::NpcTemplate* npc_template =
      npc != nullptr ? wz::NpcInfo::Get().GetNpcTemplate(npc->template_id())
                     : nullptr;
  if (npc_template == nullptr || npc_template->force_move() == 0) {
    return args.Return(false);
  }
  field.user_pool().Broadcast(npc_packets::NpcSetForceMove(
      npc->object_id(),
      direction == "left" ? npc_packets::NpcForceMoveDirection::kLeft
                          : npc_packets::NpcForceMoveDirection::kRight,
      distance, speed));
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Field, npcFlip,
                     "(self, objectId: number, facing: string) -> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  game::npc::Npc* npc = FindNpc(field, args, 1);
  const std::string_view facing = args.CheckString(2);
  auto flip = user::InGameForcedFlip::kNone;
  if (facing == "left") {
    flip = user::InGameForcedFlip::kLeft;
  } else if (facing == "right") {
    flip = user::InGameForcedFlip::kRight;
  } else if (facing != "none") {
    luaL_argerror(args.state(), 3, "expected left, right or none");
  }
  if (npc == nullptr) {
    return args.Return(false);
  }
  npc->set_forced_flip(std::to_underlying(flip));
  field.user_pool().Broadcast(npc_packets::ForceFlipByScript(
      npc->object_id(), std::to_underlying(flip)));
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Field, npcAction,
                     "(self, objectId: number, action: string, repeatMs: "
                     "number?) -> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  const game::npc::Npc* npc = FindNpc(field, args, 1);
  const std::string_view action = args.CheckString(2);
  const int32_t repeat_ms = args.OptInt(3, 0);
  if (action.empty() || action.size() > game::constants::kMaxScriptPathLength) {
    luaL_argerror(args.state(), 3, "action names hold 1 to 256 characters");
  }
  if (npc == nullptr) {
    return args.Return(false);
  }
  field.user_pool().Broadcast(
      npc_packets::NpcSpecialAction(npc->object_id(), action, repeat_ms));
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Field, npcResetAction,
                     "(self, objectId: number) -> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  const game::npc::Npc* npc = FindNpc(field, args, 1);
  if (npc == nullptr) {
    return args.Return(false);
  }
  field.user_pool().Broadcast(
      npc_packets::NpcSpecialActionReset(npc->object_id()));
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Field, npcEmotion,
                     "(self, objectId: number, emotion: number, durationMs: "
                     "number) -> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  const game::npc::Npc* npc = FindNpc(field, args, 1);
  const int32_t emotion = args.CheckInt(2);
  const int32_t duration_ms = args.CheckInt(3);
  if (emotion < 0 || emotion > game::constants::kMaxScriptEmotion) {
    luaL_argerror(args.state(), args.stack_index(2), "emotion is 0 to 63");
  }
  if (duration_ms < 0 || duration_ms > game::constants::kMaxScriptEmotionMs) {
    luaL_argerror(args.state(), args.stack_index(3), "0 to 60000 ms");
  }
  if (npc == nullptr) {
    return args.Return(false);
  }
  field.user_pool().Broadcast(
      npc_packets::NpcEmotion(npc->object_id(), emotion, duration_ms));
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Field, setTaggedObjectVisible,
                     "(self, tag: string, visible: boolean, smooth: boolean?) "
                     "-> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  const std::string_view tag = args.CheckString(1);
  if (tag.empty() || tag.size() > game::constants::kMaxScriptPathLength) {
    luaL_argerror(args.state(), args.stack_index(1), "1 to 256 bytes");
  }
  const bool visible = args.OptBool(2, true);
  const bool smooth = args.OptBool(3, false);
  return args.Return(field.SetTaggedObjectVisible(tag, visible, smooth));
}

LONEMS_SCRIPT_METHOD(Field, setFootholdOff,
                     "(self, footholdId: number, off: boolean) -> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  const int32_t foothold = args.CheckInt(1);
  const bool off = args.OptBool(2, true);
  return args.Return(field.SetFootholdOff(foothold, off));
}

LONEMS_SCRIPT_METHOD(Field, spawnMobWith,
                     "(self, mobId: number, x: number, y: number, options: { "
                     "maxHp: number?, level: number? }?) -> number?") {
  game::field::Field& field = ResolveLive(self, args);
  const int32_t mob_id = args.CheckInt(1);
  const int32_t x = args.CheckInt(2);
  const int32_t y = args.CheckInt(3);
  if (wz::MobInfo::Get().GetMobTemplate(mob_id) == nullptr) {
    luaL_argerror(args.state(), args.stack_index(1), "not a Mob.wz template");
  }
  int64_t max_hp = 0;
  int32_t level = 0;
  if (args.IsTable(4)) {
    lua_State* state = args.state();
    lua_getfield(state, args.stack_index(4), "maxHp");
    if (!lua_isnil(state, -1)) {
      const double value = lua_tonumber(state, -1);
      if (lua_type(state, -1) != LUA_TNUMBER || value != std::trunc(value) ||
          value < 1 ||
          value > static_cast<double>(game::constants::kMaxScriptMobMaxHp)) {
        luaL_argerror(state, args.stack_index(4),
                      "maxHp is an integer from 1 to 2^53");
      }
      max_hp = static_cast<int64_t>(value);
    }
    lua_pop(state, 1);
    if (const std::optional<int32_t> pinned = args.OptTableInt(4, "level")) {
      if (*pinned < 1 || *pinned > game::constants::kMaxChangeableMobLevel) {
        luaL_argerror(state, args.stack_index(4), "level is 1 to 250");
      }
      level = *pinned;
    }
  } else if (!args.IsNone(4)) {
    luaL_argerror(args.state(), args.stack_index(4), "options is a table");
  }
  const std::optional<game::field::ObjectId> id =
      level > 0 ? field.SpawnMobAtLevel(mob_id, x, y,
                                        game::mob::MobAppearType::kNormal,
                                        max_hp, level)
                : field.SpawnMobWithMaxHp(mob_id, x, y,
                                          game::mob::MobAppearType::kNormal,
                                          max_hp);
  if (!id) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.Return(static_cast<int64_t>(*id));
}

LONEMS_SCRIPT_METHOD(Field, npcShow,
                     "(self, objectId: number, view: boolean, nameTag: "
                     "boolean?) -> boolean") {
  game::field::Field& field = ResolveLive(self, args);
  game::npc::Npc* npc = FindNpc(field, args, 1);
  const game::npc::NpcView view{.view = args.OptBool(2, true),
                                .name_tag = args.OptBool(3, true)};
  if (npc == nullptr) {
    return args.Return(false);
  }
  npc->set_view(view);
  field.user_pool().Broadcast(
      npc_packets::NpcViewOrHide(npc->object_id(), view));
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Field, npcEnable,
                     "(self, templateId: number, enabled: boolean) -> "
                     "boolean") {
  game::field::Field& field = ResolveLive(self, args);
  const int32_t template_id = args.CheckInt(1);
  luaL_checktype(args.state(), args.stack_index(2), LUA_TBOOLEAN);
  const bool enabled = args.OptBool(2, true);
  if (template_id <= 0) {
    return args.Return(false);
  }
  return args.Return(field.SetNpcEnabled(template_id, enabled));
}

LONEMS_SCRIPT_METHOD(Field, blowWeather,
                     "(self, itemId: number, text: string) -> ()") {
  const int32_t item_id = args.CheckInt(1);
  const std::string_view text = args.CheckString(2);
  if (item_id != 0 && !game::field::IsBlowWeatherItem(item_id)) {
    luaL_argerror(args.state(), 2,
                  "itemId must be 0 or a 512 weather item with a path");
  }
  if (text.size() > game::constants::kMaxScriptMessageLength) {
    luaL_argerror(args.state(), 3, "text is too long");
  }
  ResolveLive(self, args).BlowWeather(item_id, text);
  return ScriptArgs::Return();
}

// LP 186 to everyone in the field: a FloatNotice portrait and a line
LONEMS_SCRIPT_METHOD(Field, weatherNotice,
                     "(self, text: string, type: number, ms: number) -> ()") {
  const std::string_view text = args.CheckString(1);
  const int32_t type = args.CheckInt(2);
  const int64_t ms = args.CheckInt64(3);
  if (text.size() > game::constants::kMaxScriptMessageLength) {
    luaL_argerror(args.state(), 2, "text is too long");
  }
  if (type < 0 || ms < 0) {
    luaL_argerror(args.state(), 3, "type and ms must not be negative");
  }
  ResolveLive(self, args)
      .user_pool()
      .Broadcast(net::packets::wvs_context::WeatherEffectNotice(
          text, type, std::chrono::milliseconds(ms),
          game::constants::kTheSeedNoticeForceStatusBar));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_PROPERTY(Field, id, "number") {
  return args.Return(self.field_id);
}

LONEMS_SCRIPT_PROPERTY(Field, name, "string") {
  return args.Return(wz::StringInfo::Get().GetMapName(self.field_id));
}

LONEMS_SCRIPT_FUNCTION(fieldName, "(fieldId: number) -> string") {
  return args.Return(wz::StringInfo::Get().GetMapName(args.CheckInt(1)));
}

LONEMS_SCRIPT_FUNCTION(fieldLevelLimit, "(fieldId: number) -> number?") {
  const auto* field = wz::FieldInfo::Get().GetField(args.CheckInt(1));
  if (field == nullptr) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.Return(field->lv_limit());
}

LONEMS_SCRIPT_PROPERTY(Field, channelId, "number") {
  return args.Return(ResolveLive(self, args).channel_id());
}

LONEMS_SCRIPT_PROPERTY(Field, returnMap, "number") {
  return args.Return(Resolve(self, args).return_map());
}

LONEMS_SCRIPT_PROPERTY(Field, forcedReturn, "number") {
  return args.Return(Resolve(self, args).forced_return());
}

LONEMS_SCRIPT_PROPERTY(Field, fieldLimit, "number") {
  return args.Return(Resolve(self, args).field_limit());
}

LONEMS_SCRIPT_PROPERTY(Field, town, "boolean") {
  return args.Return(Resolve(self, args).town() != 0);
}

// The first Map.wz reactor with the name, nil when none stands
LONEMS_SCRIPT_METHOD(Field, reactorByName, "(self, name: string) -> Reactor?") {
  const game::field::Reactor* reactor =
      ResolveLive(self, args).reactor_pool().FindByName(args.CheckString(1));
  if (reactor == nullptr) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.ReturnObject(
      Reactor{.template_id = reactor->reactor_template->template_id(),
              .object_id = reactor->object_id,
              .x = reactor->x,
              .y = reactor->y,
              .field_id = self.field_id});
}

LONEMS_SCRIPT_METHOD(Field, setReactorState,
                     "(self, name: string, state: number) -> boolean") {
  return args.Return(
      ResolveLive(self, args)
          .SetReactorStateByName(args.CheckString(1), args.CheckInt(2)));
}

// Off: Map.wz life stops spawning and coming back
LONEMS_SCRIPT_METHOD(Field, setMobRespawn, "(self, on: boolean) -> ()") {
  ResolveLive(self, args).mob_pool().set_respawn(args.OptBool(1, true));
  return ScriptArgs::Return();
}

// Only these Map.wz life templates spawn. An empty list allows every one
LONEMS_SCRIPT_METHOD(Field, setRespawnTemplates,
                     "(self, templateIds: { number }) -> boolean") {
  const std::vector<int32_t> ids =
      args.CheckIntList(1, game::constants::kMaxRespawnTemplates);
  return args.Return(
      ResolveLive(self, args).mob_pool().SetRespawnTemplates(ids));
}

// Off: Map.wz life placed inside the rect does not spawn
LONEMS_SCRIPT_METHOD(Field, setSpawnRect,
                     "(self, left: number, top: number, right: number, "
                     "bottom: number, on: boolean) -> boolean") {
  const game::field::SpawnRect rect{.left = args.CheckInt(1),
                                    .top = args.CheckInt(2),
                                    .right = args.CheckInt(3),
                                    .bottom = args.CheckInt(4)};
  if (rect.left > rect.right || rect.top > rect.bottom) {
    luaL_argerror(args.state(), 2, "the rect is empty");
  }
  return args.Return(ResolveLive(self, args)
                         .mob_pool()
                         .SetSpawnRectEnabled(rect, args.OptBool(5, true)));
}

LONEMS_SCRIPT_METHOD(Field, dropItemAt,
                     "(self, itemId: number, x: number, y: number, count: "
                     "number?) -> boolean") {
  const int32_t item_id = args.CheckInt(1);
  const int32_t count = args.OptInt(4, 1);
  const int32_t x = args.CheckInt(2);
  const int32_t y = args.CheckInt(3);
  if (wz::ItemInfo::Get().GetItem(item_id) == nullptr || count <= 0 ||
      !std::in_range<int16_t>(x) || !std::in_range<int16_t>(y)) {
    luaL_argerror(args.state(), 2, "not an item, a count and a position");
  }
  return args.Return(ResolveLive(self, args)
                         .DropItemAt(item_id, count, static_cast<int16_t>(x),
                                     static_cast<int16_t>(y),
                                     game::field::FieldClock::now())
                         .has_value());
}

LONEMS_SCRIPT_METHOD(Field, dropMesoAt,
                     "(self, meso: number, x: number, y: number) -> boolean") {
  const int32_t meso = args.CheckInt(1);
  const int32_t x = args.CheckInt(2);
  const int32_t y = args.CheckInt(3);
  if (meso <= 0 || meso > game::constants::kMaxScriptDropMeso ||
      !std::in_range<int16_t>(x) || !std::in_range<int16_t>(y)) {
    luaL_argerror(args.state(), 2, "not a meso amount and a position");
  }
  return args.Return(ResolveLive(self, args)
                         .DropMesoAt(meso, static_cast<int16_t>(x),
                                     static_cast<int16_t>(y),
                                     game::field::FieldClock::now())
                         .has_value());
}

// Walks an escort mob over nodeInfo keys. Its node count, 0 when refused
LONEMS_SCRIPT_METHOD(Field, startEscort,
                     "(self, mobId: number, route: { start: number?, finish: "
                     "number?, random: boolean? }?) -> number") {
  const int32_t mob_id = args.CheckInt(1);
  game::mob::EscortStart start;
  if (args.IsTable(2)) {
    start.start_key = args.OptTableInt(2, "start");
    start.finish_key = args.OptTableInt(2, "finish");
    if (args.OptTableBool(2, "random").value_or(false)) {
      start.choice = game::mob::EscortRouteChoice::kRandom;
    }
  }
  if (mob_id <= 0) {
    return args.Return(int64_t{0});
  }
  return args.Return(static_cast<int64_t>(
      ResolveLive(self, args)
          .StartEscort(static_cast<game::field::ObjectId>(mob_id), start,
                       game::field::FieldClock::now())));
}

// The route index the escort walks to, the node count once arrived, else -1
LONEMS_SCRIPT_METHOD(Field, escortIndex, "(self, mobId: number) -> number") {
  const int32_t mob_id = args.CheckInt(1);
  const game::mob::Escort* escort =
      mob_id > 0 ? ResolveLive(self, args)
                       .FindEscort(static_cast<game::field::ObjectId>(mob_id))
                 : nullptr;
  return args.Return(escort != nullptr ? escort->progress.dest_index() : -1);
}

// Map.wz info/EscortMinTime in seconds, the earliest arrival a floor accepts
LONEMS_SCRIPT_METHOD(Field, escortMinTime, "(self) -> number") {
  return args.Return(Resolve(self, args).escort_min_time());
}

// The escort stands on node index - 1 and walks to node index
LONEMS_SCRIPT_METHOD(Field, escortReturn,
                     "(self, mobId: number, index: number) -> boolean") {
  const int32_t mob_id = args.CheckInt(1);
  const int32_t index = args.CheckInt(2);
  return args.Return(
      mob_id > 0 &&
      ResolveLive(self, args)
          .ReturnEscort(static_cast<game::field::ObjectId>(mob_id), index,
                        game::field::FieldClock::now()));
}

LONEMS_SCRIPT_METHOD(
    Field, escortState,
    "(self, mobId: number) -> { index: number, count: number, node: number, "
    "stopped: boolean, stopLeftMs: number, arrived: boolean, x: number, y: "
    "number }?") {
  const int32_t mob_id = args.CheckInt(1);
  const game::field::Field& field = ResolveLive(self, args);
  const auto object_id = static_cast<game::field::ObjectId>(mob_id);
  const game::mob::Escort* escort =
      mob_id > 0 ? field.FindEscort(object_id) : nullptr;
  const game::mob::Mob* mob =
      escort != nullptr ? field.mob_pool().Find(object_id) : nullptr;
  if (mob == nullptr) {
    lua_pushnil(args.state());
    return 1;
  }
  const game::mob::EscortProgress& progress = escort->progress;
  const int32_t index = progress.dest_index();
  const bool arrived = progress.phase() == game::mob::EscortPhase::kArrived;
  const bool stopped = progress.phase() == game::mob::EscortPhase::kStopped;
  const int64_t stop_left_ms =
      stopped ? std::max<int64_t>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        progress.stop_end() - game::field::FieldClock::now())
                        .count(),
                    0)
              : 0;
  const size_t node = std::min(static_cast<size_t>(std::max(index, 0)),
                               escort->route.size() - 1);
  lua_State* state = args.state();
  lua_createtable(state, 0, 8);
  lua_pushinteger(state, index);
  lua_setfield(state, -2, "index");
  lua_pushinteger(state, static_cast<int>(escort->route.size()));
  lua_setfield(state, -2, "count");
  lua_pushinteger(state, escort->route.node(node).key);
  lua_setfield(state, -2, "node");
  lua_pushboolean(state, stopped ? 1 : 0);
  lua_setfield(state, -2, "stopped");
  lua_pushnumber(state, static_cast<double>(stop_left_ms));
  lua_setfield(state, -2, "stopLeftMs");
  lua_pushboolean(state, arrived ? 1 : 0);
  lua_setfield(state, -2, "arrived");
  lua_pushinteger(state, mob->x());
  lua_setfield(state, -2, "x");
  lua_pushinteger(state, mob->y());
  lua_setfield(state, -2, "y");
  return 1;
}

// A line over any live mob, with the say action and a chat log line
LONEMS_SCRIPT_METHOD(Field, escortSay,
                     "(self, mobId: number, text: string, ms: number?) -> "
                     "boolean") {
  const int32_t mob_id = args.CheckInt(1);
  const std::string_view text = args.CheckString(2);
  const int32_t ms = args.OptInt(
      3, static_cast<int32_t>(game::mob::kEscortSayFallbackTime.count()));
  if (text.size() > game::constants::kMaxScriptMessageLength) {
    luaL_argerror(args.state(), 2, "text too long");
  }
  if (ms <= 0) {
    luaL_argerror(args.state(), 3, "not a duration");
  }
  net::packets::mob_pool::MobEscortStopSayInfo line;
  line.time = std::chrono::milliseconds(ms);
  line.chat_balloon = game::mob::kDefaultEscortChatBalloon;
  line.say = text;
  line.act = game::mob::kEscortSayAct;
  return args.Return(
      mob_id > 0 &&
      ResolveLive(self, args)
          .EscortSay(static_cast<game::field::ObjectId>(mob_id), line));
}

namespace {

[[nodiscard]] int32_t CheckGunRectSide(const ScriptArgs& args, const int index,
                                       const char* side) {
  const std::optional<int32_t> value = args.OptTableInt(index, side);
  if (!value) {
    luaL_argerror(args.state(), index + 1,
                  "rect needs left, top, right and bottom");
  }
  return *value;
}

}  // namespace

// onSignal("fps", id, result, kills) ends a turn. Goal 0: no mob left
LONEMS_SCRIPT_METHOD(
    Field, setGun,
    "(self, name: string, cameraInfo: string, ammo: number, mobCount: number, "
    "delayMs: number, rect: { left: number, top: number, right: number, "
    "bottom: number }, goal: number?) -> number") {
  game::field::Field& field = ResolveLive(self, args);
  game::field::GunSpec gun;
  gun.name = args.CheckString(1);
  gun.camera_move_info = args.CheckString(2);
  const int32_t ammo = args.CheckInt(3);
  gun.mob_count = args.CheckInt(4);
  gun.shoot_delay_ms = args.CheckInt(5);
  if (!args.IsTable(6)) {
    luaL_argerror(args.state(), 7, "rect must be a table");
  }
  gun.rect = {.left = CheckGunRectSide(args, 6, "left"),
              .top = CheckGunRectSide(args, 6, "top"),
              .right = CheckGunRectSide(args, 6, "right"),
              .bottom = CheckGunRectSide(args, 6, "bottom")};
  const int32_t goal = args.OptInt(7, 0);
  if (gun.name.empty() || gun.name.size() > game::field::kMaxGunNameLength ||
      gun.camera_move_info.size() > game::field::kMaxGunCameraMoveInfoLength) {
    luaL_argerror(args.state(), 2, "gun name or camera info length");
  }
  if (ammo < 0 || gun.mob_count < 1 ||
      gun.mob_count > game::field::kMaxFpsShotMobs || gun.shoot_delay_ms < 0 ||
      goal < 0) {
    luaL_argerror(args.state(), 4, "ammo, mobCount 1-15, delayMs or goal");
  }
  if (gun.rect.left > gun.rect.right || gun.rect.top > gun.rect.bottom) {
    luaL_argerror(args.state(), 7, "the rect is empty");
  }
  game::field::FpsModeState* fps = field.fps_mode();
  if (fps == nullptr) {
    util::LogWarn("[Script] field {} is no shooting field, setGun ignored",
                  field.field_id());
    return args.Return(int64_t{0});
  }
  return args.Return(static_cast<int64_t>(fps->SetGun(
      field, std::move(gun), ammo, goal, game::field::FieldClock::now())));
}

// LP 676 to every user who still holds the gun, with no outcome
LONEMS_SCRIPT_METHOD(Field, clearGun, "(self) -> ()") {
  game::field::Field& field = ResolveLive(self, args);
  if (game::field::FpsModeState* fps = field.fps_mode()) {
    fps->ClearGun(field);
  }
  return ScriptArgs::Return();
}

// LP 598 122 then LP 920. onSignal("cookPick", id, mobId) takes the pick
LONEMS_SCRIPT_METHOD(Field, openCookRecipes,
                     "(self, characterId: number, dish: number, mobs: { number "
                     "}) -> boolean") {
  const game::field::Field& field = ResolveLive(self, args);
  const int64_t character_id = args.CheckInt64(1);
  const int32_t dish = args.CheckInt(2);
  const std::vector<int32_t> mobs =
      args.CheckIntList(3, game::field::kCookRecipeSlots + 1);
  game::field::CookState* cook = field.cook();
  const user::User* user =
      std::in_range<uint32_t>(character_id)
          ? field.user_pool().Find(static_cast<uint32_t>(character_id))
          : nullptr;
  if (cook == nullptr || user == nullptr) {
    util::LogWarn("[Script] openCookRecipes for {} in field {}: {}",
                  character_id, field.field_id(),
                  cook == nullptr ? "no cooking field" : "not here");
    return args.Return(false);
  }
  return args.Return(cook->OpenRecipes(field, *user, dish, mobs));
}

// LP 598 123. onSignal("cookTaste", id, seconds, won) answers it once
LONEMS_SCRIPT_METHOD(Field, openCookTaste,
                     "(self, characterId: number, target: number) -> boolean") {
  const game::field::Field& field = ResolveLive(self, args);
  const int64_t character_id = args.CheckInt64(1);
  const int32_t target = args.CheckInt(2);
  game::field::CookState* cook = field.cook();
  const user::User* user =
      std::in_range<uint32_t>(character_id)
          ? field.user_pool().Find(static_cast<uint32_t>(character_id))
          : nullptr;
  if (cook == nullptr || user == nullptr) {
    util::LogWarn("[Script] openCookTaste for {} in field {}: {}", character_id,
                  field.field_id(),
                  cook == nullptr ? "no cooking field" : "not here");
    return args.Return(false);
  }
  return args.Return(
      cook->OpenTaste(field, *user, target, game::field::FieldClock::now()));
}

// LP 918 to the field, and to each later entrant
LONEMS_SCRIPT_METHOD(Field, setMultiStage, "(self, stage: number) -> boolean") {
  const game::field::Field& field = ResolveLive(self, args);
  const int32_t stage = args.CheckInt(1);
  if (!std::in_range<uint16_t>(stage)) {
    luaL_argerror(args.state(), 2, "stage must be 0 to 65535");
  }
  game::field::MultiStageState* multi_stage = field.multi_stage();
  if (multi_stage == nullptr) {
    return args.Return(false);
  }
  multi_stage->SetStage(field, static_cast<uint16_t>(stage));
  return args.Return(true);
}

// LP 919 with the live mob count. 0 hides the gauge
LONEMS_SCRIPT_METHOD(Field, setMultiStageGauge,
                     "(self, max: number) -> boolean") {
  const game::field::Field& field = ResolveLive(self, args);
  const int32_t max = args.CheckInt(1);
  game::field::MultiStageState* multi_stage = field.multi_stage();
  const bool set =
      multi_stage != nullptr &&
      multi_stage->SetGauge(field, max, game::field::FieldClock::now());
  if (!set) {
    util::LogWarn("[Script] setMultiStageGauge {} in field {} refused", max,
                  field.field_id());
  }
  return args.Return(set);
}

LONEMS_SCRIPT_METHOD(Field, multiStageGauge,
                     "(self) -> (number, number, number)") {
  const game::field::Field& field = ResolveLive(self, args);
  const game::field::MultiStageState* multi_stage = field.multi_stage();
  const game::field::MultiStageGauge gauge =
      multi_stage != nullptr
          ? multi_stage->Gauge(field, game::field::FieldClock::now())
          : game::field::MultiStageGauge{};
  static_cast<void>(args.Return(gauge.current));
  static_cast<void>(args.Return(gauge.max));
  return 2 + args.Return(gauge.full_seconds);
}

// The three LP 146 of the stage clear banner to one member in this field
LONEMS_SCRIPT_METHOD(Field, showMultiStageReward,
                     "(self, characterId: number, kind: string, exp: number, "
                     "itemId: number) -> boolean") {
  const game::field::Field& field = ResolveLive(self, args);
  const int64_t character_id = args.CheckInt64(1);
  const std::string_view kind = args.CheckString(2);
  const int64_t exp = args.CheckInt64(3);
  const int32_t item_id = args.CheckInt(4);
  const std::optional<game::field::MultiStageRewardType> type =
      game::field::ParseMultiStageRewardType(kind);
  if (!type) {
    luaL_argerror(args.state(), 3, "kind must be exp, item or expitem");
  }
  const user::User* user =
      std::in_range<uint32_t>(character_id)
          ? field.user_pool().Find(static_cast<uint32_t>(character_id))
          : nullptr;
  if (user == nullptr || field.multi_stage() == nullptr ||
      !game::field::MultiStageState::ShowReward(field, *user, *type, exp,
                                                item_id)) {
    util::LogWarn("[Script] showMultiStageReward for {} in field {} refused",
                  character_id, field.field_id());
    return args.Return(false);
  }
  return args.Return(true);
}

// The fieldType 21 score board, which the first LP 882 creates
LONEMS_SCRIPT_METHOD(Field, witchtowerScore, "(self, score: number) -> ()") {
  const int32_t score = args.CheckInt(1);
  if (!std::in_range<uint8_t>(score)) {
    luaL_argerror(args.state(), 2, "score must be 0 to 255");
  }
  ResolveLive(self, args).SetWitchtowerScore(static_cast<uint8_t>(score));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Field, users,
                     "(self) -> { { id: number, x: number, y: number, alive: "
                     "boolean } }") {
  const std::span<user::User* const> users =
      ResolveLive(self, args).user_pool().users();
  lua_State* state = args.state();
  lua_createtable(state, static_cast<int>(users.size()), 0);
  int index = 1;
  for (const user::User* user : users) {
    lua_createtable(state, 0, 4);
    lua_pushnumber(state, static_cast<double>(user->character_id()));
    lua_setfield(state, -2, "id");
    lua_pushinteger(state, user->position().x);
    lua_setfield(state, -2, "x");
    lua_pushinteger(state, user->position().y);
    lua_setfield(state, -2, "y");
    lua_pushboolean(state, user->dead() ? 0 : 1);
    lua_setfield(state, -2, "alive");
    lua_rawseti(state, -2, index++);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(Field, areaUsers, "(self) -> { [string]: { number } }") {
  const game::field::Field& field = ResolveLive(self, args);
  const std::span<user::User* const> users = field.user_pool().users();
  lua_State* state = args.state();
  lua_createtable(state, 0, 0);
  for (const wz::AreaInfo& area : field.field_template().areas()) {
    const auto [left, right] = std::minmax(area.x1, area.x2);
    const auto [top, bottom] = std::minmax(area.y1, area.y2);
    int index = 0;
    for (const user::User* user : users) {
      const int32_t x = user->position().x;
      const int32_t y = user->position().y;
      if (user->dead() || x < left || x > right || y < top || y > bottom) {
        continue;
      }
      if (index == 0) {
        lua_pushlstring(state, area.name.data(), area.name.size());
        lua_createtable(state, 1, 0);
      }
      lua_pushnumber(state, static_cast<double>(user->character_id()));
      lua_rawseti(state, -2, ++index);
    }
    if (index > 0) {
      lua_rawset(state, -3);
    }
  }
  return 1;
}

// False while a taggedObjRegenInfo tag fades out or is gone
LONEMS_SCRIPT_METHOD(Field, taggedObjectVisible,
                     "(self, tag: string) -> boolean") {
  return args.Return(ResolveLive(self, args)
                         .tagged_object_pool()
                         .IsVisible(args.CheckString(1)));
}

// LP 789 type 3 to Map.wz mobTeleport/<point>, a random point when omitted
LONEMS_SCRIPT_METHOD(Field, teleportMobToPoint,
                     "(self, mobId: number, point: number?) -> boolean") {
  const int32_t mob_id = args.CheckInt(1);
  const int32_t point = args.OptInt(2, -1);
  return args.Return(
      mob_id > 0 && ResolveLive(self, args)
                        .TeleportMobToMapPoint(
                            static_cast<game::field::ObjectId>(mob_id), point));
}

// MobBehavior::OnSignal on every live mob of the template. False for none
LONEMS_SCRIPT_METHOD(
    Field, signalMob,
    "(self, templateId: number, signal: number, value: number?) -> boolean") {
  const int32_t template_id = args.CheckInt(1);
  const int32_t signal = args.CheckInt(2);
  const int64_t value = args.IsNone(3) ? 0 : args.CheckInt64(3);
  return args.Return(ResolveLive(self, args)
                         .SignalMobs(template_id, signal, value,
                                     game::field::FieldClock::now()) > 0);
}

namespace {

constexpr size_t kMaxFieldQueryMobs = 64;
constexpr size_t kMaxDropSearchItems = 50;
constexpr size_t kMaxItemDropperRows = 150;
constexpr size_t kMaxDropQueryInputLength = 128;

struct FieldDropItemRow {
  int32_t item_id = 0;
  std::string_view name;
  int32_t min = 1;
  int32_t max = 1;
  double chance = 0.0;
  uint16_t quest_id = 0;
  bool global = false;
};

struct ItemDropperRow {
  int32_t mob_id = 0;
  std::string_view name;
  int32_t level = 0;
  int32_t min = 1;
  int32_t max = 1;
  double chance = 0.0;
  uint16_t quest_id = 0;
};

user::User* ActiveScriptUser(lua_State* const state) {
  const Conversation* conversation = RunningConversation(state);
  return conversation != nullptr ? conversation->user : nullptr;
}

}  // namespace

LONEMS_SCRIPT_METHOD(
    Field, mobs,
    "(self) -> { { id: number, name: string, level: number, boss: boolean } "
    "}") {
  const game::field::Field& field = ResolveLive(self, args);
  const wz::StringInfo& strings = wz::StringInfo::Get();
  std::array<int32_t, kMaxFieldQueryMobs> template_ids{};
  const size_t count = field.CollectMobTemplates(template_ids);
  lua_State* const state = args.state();
  lua_createtable(state, static_cast<int>(count), 0);
  int index = 0;
  for (const int32_t template_id : std::span(template_ids).first(count)) {
    const game::field::FieldMobProfile profile =
        field.ResolveMobProfile(template_id);
    if (profile.mob_template == nullptr) {
      continue;
    }
    const std::string_view name = strings.GetMobName(template_id);
    lua_createtable(state, 0, 4);
    lua_pushinteger(state, template_id);
    lua_setfield(state, -2, "id");
    lua_pushlstring(state, name.data(), name.size());
    lua_setfield(state, -2, "name");
    lua_pushinteger(state, profile.mob_template->level());
    lua_setfield(state, -2, "level");
    lua_pushboolean(state,
                    game::mob::IsBossTemplate(*profile.mob_template) ? 1 : 0);
    lua_setfield(state, -2, "boss");
    lua_rawseti(state, -2, ++index);
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(
    Field, mobStats,
    "(self, templateId: number) -> { id: number, name: string, level: number, "
    "maxHp: number, maxMp: number, exp: number, baseExp: number, expRate: "
    "number, maplePoints: number, pad: number, mad: number, pdd: number, mdd: "
    "number, pdr: number, mdr: number, acc: number, eva: number, speed: "
    "number, pushed: number, hpRecovery: number, mpRecovery: number, "
    "fixedDamage: number, boss: boolean, undead: boolean, firstAttack: "
    "boolean, bodyAttack: boolean, invincible: boolean, buffed: boolean, "
    "elemAttr: string }?") {
  const game::field::Field& field = ResolveLive(self, args);
  const int32_t template_id = args.CheckInt(1);
  const game::field::FieldMobProfile profile =
      field.ResolveMobProfile(template_id);
  lua_State* const state = args.state();
  if (profile.mob_template == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  const wz::MobTemplate& mob = *profile.mob_template;
  const std::string_view name = wz::StringInfo::Get().GetMobName(template_id);
  const int32_t exp_rate = server::GetServerSettings().exp_rate;
  const int64_t total_exp = int64_t{mob.exp()} * exp_rate;
  const int32_t speed =
      mob.move_ability() == wz::MobMoveAbility::kFly && mob.fly_speed() != 0
          ? mob.fly_speed()
          : mob.speed();
  const int32_t fixed_damage =
      mob.fixed_damage() > 0 ? mob.fixed_damage() : mob.basic_damage();

  lua_createtable(state, 0, 29);
  lua_pushinteger(state, template_id);
  lua_setfield(state, -2, "id");
  lua_pushlstring(state, name.data(), name.size());
  lua_setfield(state, -2, "name");
  lua_pushinteger(state, mob.level());
  lua_setfield(state, -2, "level");
  lua_pushnumber(state, static_cast<double>(profile.max_hp));
  lua_setfield(state, -2, "maxHp");
  lua_pushinteger(state, mob.max_mp());
  lua_setfield(state, -2, "maxMp");
  lua_pushnumber(state, static_cast<double>(total_exp));
  lua_setfield(state, -2, "exp");
  lua_pushinteger(state, mob.exp());
  lua_setfield(state, -2, "baseExp");
  lua_pushinteger(state, exp_rate);
  lua_setfield(state, -2, "expRate");
  lua_pushinteger(state, profile.maple_points);
  lua_setfield(state, -2, "maplePoints");
  lua_pushinteger(state, mob.pa_damage());
  lua_setfield(state, -2, "pad");
  lua_pushinteger(state, mob.ma_damage());
  lua_setfield(state, -2, "mad");
  lua_pushinteger(state, mob.pd_damage());
  lua_setfield(state, -2, "pdd");
  lua_pushinteger(state, mob.md_damage());
  lua_setfield(state, -2, "mdd");
  lua_pushinteger(state, mob.pd_rate());
  lua_setfield(state, -2, "pdr");
  lua_pushinteger(state, mob.md_rate());
  lua_setfield(state, -2, "mdr");
  lua_pushinteger(state, mob.acc());
  lua_setfield(state, -2, "acc");
  lua_pushinteger(state, mob.eva());
  lua_setfield(state, -2, "eva");
  lua_pushinteger(state, speed);
  lua_setfield(state, -2, "speed");
  lua_pushnumber(state, static_cast<double>(mob.pushed()));
  lua_setfield(state, -2, "pushed");
  lua_pushinteger(state, mob.hp_recovery());
  lua_setfield(state, -2, "hpRecovery");
  lua_pushinteger(state, mob.mp_recovery());
  lua_setfield(state, -2, "mpRecovery");
  lua_pushinteger(state, fixed_damage);
  lua_setfield(state, -2, "fixedDamage");
  lua_pushboolean(state, game::mob::IsBossTemplate(mob) ? 1 : 0);
  lua_setfield(state, -2, "boss");
  lua_pushboolean(state, mob.undead() != 0 ? 1 : 0);
  lua_setfield(state, -2, "undead");
  lua_pushboolean(state, mob.first_attack() != 0 ? 1 : 0);
  lua_setfield(state, -2, "firstAttack");
  lua_pushboolean(state, mob.body_attack() != 0 ? 1 : 0);
  lua_setfield(state, -2, "bodyAttack");
  lua_pushboolean(state, mob.invincible() != 0 ? 1 : 0);
  lua_setfield(state, -2, "invincible");
  lua_pushboolean(state, profile.buffed ? 1 : 0);
  lua_setfield(state, -2, "buffed");
  const std::string_view elem_attr = mob.elem_attr();
  lua_pushlstring(state, elem_attr.data(), elem_attr.size());
  lua_setfield(state, -2, "elemAttr");
  return 1;
}

LONEMS_SCRIPT_METHOD(
    Field, mobDrops,
    "(self, templateId: number) -> { meso: { min: number, max: number, chance: "
    "number, piles: number }?, items: { { id: number, name: string, min: "
    "number, max: number, chance: number, questId: number, global: boolean } } "
    "}?") {
  const game::field::Field& field = ResolveLive(self, args);
  const int32_t template_id = args.CheckInt(1);
  const game::field::FieldMobProfile profile =
      field.ResolveMobProfile(template_id);
  lua_State* const state = args.state();
  if (profile.mob_template == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  const wz::MobTemplate& mob = *profile.mob_template;
  const game::reward::RewardInfo* rewards = field.rewards();
  const game::reward::RewardRates rates =
      field.UserRewardRates(ActiveScriptUser(state));
  const game::reward::MobReward* table =
      rewards != nullptr ? rewards->GetMob(template_id) : nullptr;
  const std::optional<game::reward::MesoReward> meso =
      table != nullptr && table->meso ? table->meso
                                      : game::reward::GetMesoRule(mob);

  const wz::StringInfo& strings = wz::StringInfo::Get();
  std::vector<FieldDropItemRow> items;
  if (table != nullptr) {
    const std::span<const game::reward::RewardEntry> entries =
        rewards->entries(*table);
    items.reserve(entries.size() + rewards->globals().size());
    for (const game::reward::RewardEntry& entry : entries) {
      if (entry.item_id == 0 || entry.prob <= 0) {
        continue;
      }
      items.push_back({.item_id = entry.item_id,
                       .name = strings.GetItemName(entry.item_id),
                       .min = entry.min,
                       .max = entry.max,
                       .chance = game::reward::EffectiveDropChancePercent(
                           entry, rates, mob),
                       .quest_id = entry.quest_id,
                       .global = false});
    }
  }
  if (const game::reward::FieldRewardModifiers* modifiers =
          field.reward_modifiers()) {
    for (const game::reward::RandomItemReward& random_reward :
         modifiers->random_items) {
      if (random_reward.items.empty() ||
          (random_reward.boss_only && mob.boss() == 0)) {
        continue;
      }
      const double unit = static_cast<double>(random_reward.items.size());
      for (const int32_t item_id : random_reward.items) {
        const game::reward::RewardEntry entry{.item_id = item_id,
                                              .prob = random_reward.prob};
        const double chance =
            static_cast<double>(
                game::reward::EffectiveEntryProb(entry, rates, mob)) /
            unit / static_cast<double>(game::constants::kRewardProbMax) *
            util::kPercentDouble;
        items.push_back({.item_id = item_id,
                         .name = strings.GetItemName(item_id),
                         .min = 1,
                         .max = 1,
                         .chance = chance,
                         .quest_id = 0,
                         .global = false});
      }
    }
  }
  if (rewards != nullptr && (table == nullptr || table->global)) {
    for (const game::reward::GlobalReward& global : rewards->globals()) {
      if (mob.level() < global.min_level || mob.level() > global.max_level) {
        continue;
      }
      items.push_back({.item_id = global.entry.item_id,
                       .name = strings.GetItemName(global.entry.item_id),
                       .min = global.entry.min,
                       .max = global.entry.max,
                       .chance = game::reward::EffectiveDropChancePercent(
                           global.entry, rates, mob),
                       .quest_id = global.entry.quest_id,
                       .global = true});
    }
  }
  std::ranges::sort(
      items, [](const FieldDropItemRow& left, const FieldDropItemRow& right) {
        return std::tuple(left.global, left.quest_id != 0, -left.chance,
                          left.item_id) <
               std::tuple(right.global, right.quest_id != 0, -right.chance,
                          right.item_id);
      });

  lua_createtable(state, 0, 2);
  if (meso && meso->prob > 0) {
    lua_createtable(state, 0, 4);
    lua_pushinteger(state, game::reward::EffectiveMesoAmount(meso->min, rates));
    lua_setfield(state, -2, "min");
    lua_pushinteger(state, game::reward::EffectiveMesoAmount(meso->max, rates));
    lua_setfield(state, -2, "max");
    const double chance = static_cast<double>(meso->prob) /
                          static_cast<double>(game::constants::kRewardProbMax) *
                          util::kPercentDouble;
    lua_pushnumber(state, chance);
    lua_setfield(state, -2, "chance");
    lua_pushinteger(state, meso->piles);
    lua_setfield(state, -2, "piles");
    lua_setfield(state, -2, "meso");
  }
  lua_createtable(state, static_cast<int>(items.size()), 0);
  int index = 0;
  for (const FieldDropItemRow& item : items) {
    lua_createtable(state, 0, 7);
    lua_pushinteger(state, item.item_id);
    lua_setfield(state, -2, "id");
    lua_pushlstring(state, item.name.data(), item.name.size());
    lua_setfield(state, -2, "name");
    lua_pushinteger(state, item.min);
    lua_setfield(state, -2, "min");
    lua_pushinteger(state, item.max);
    lua_setfield(state, -2, "max");
    lua_pushnumber(state, item.chance);
    lua_setfield(state, -2, "chance");
    lua_pushinteger(state, item.quest_id);
    lua_setfield(state, -2, "questId");
    lua_pushboolean(state, item.global ? 1 : 0);
    lua_setfield(state, -2, "global");
    lua_rawseti(state, -2, ++index);
  }
  lua_setfield(state, -2, "items");
  return 1;
}

LONEMS_SCRIPT_METHOD(
    Field, searchDropItems,
    "(self, query: string) -> ({ { id: number, name: string } }, number)") {
  const game::field::Field& field = ResolveLive(self, args);
  const std::string_view query = args.CheckString(1);
  lua_State* const state = args.state();
  const game::reward::RewardInfo* rewards = field.rewards();
  if (rewards == nullptr || query.size() > kMaxDropQueryInputLength) {
    lua_createtable(state, 0, 0);
    lua_pushinteger(state, 0);
    return 2;
  }
  std::array<int32_t, kMaxDropSearchItems> item_ids{};
  const game::reward::DroppableItemSearchResult result =
      rewards->SearchDroppableItems(query, item_ids);
  const wz::StringInfo& strings = wz::StringInfo::Get();
  lua_createtable(state, static_cast<int>(result.count), 0);
  for (size_t i = 0; i < result.count; ++i) {
    const int32_t item_id = item_ids[i];
    const std::string_view name = strings.GetItemName(item_id);
    lua_createtable(state, 0, 2);
    lua_pushinteger(state, item_id);
    lua_setfield(state, -2, "id");
    lua_pushlstring(state, name.data(), name.size());
    lua_setfield(state, -2, "name");
    lua_rawseti(state, -2, static_cast<int>(i + 1));
  }
  lua_pushinteger(state, static_cast<int>(result.total_matches));
  return 2;
}

LONEMS_SCRIPT_METHOD(
    Field, itemDroppers,
    "(self, itemId: number) -> { globals: { { minLevel: number, maxLevel: "
    "number, min: number, max: number, chance: number, questId: number } }, "
    "mobs: { { id: number, name: string, level: number, min: number, max: "
    "number, chance: number, questId: number } }, totalMobs: number }") {
  const game::field::Field& field = ResolveLive(self, args);
  const int32_t item_id = args.CheckInt(1);
  lua_State* const state = args.state();
  const game::reward::RewardInfo* rewards = field.rewards();

  lua_createtable(state, 0, 3);
  if (rewards == nullptr || item_id <= 0) {
    lua_createtable(state, 0, 0);
    lua_setfield(state, -2, "globals");
    lua_createtable(state, 0, 0);
    lua_setfield(state, -2, "mobs");
    lua_pushinteger(state, 0);
    lua_setfield(state, -2, "totalMobs");
    return 1;
  }

  game::reward::RewardRates rates =
      field.UserRewardRates(ActiveScriptUser(state));
  rates.field = nullptr;

  const std::span<const game::reward::GlobalReward> globals =
      rewards->GetGlobalRewards(item_id);
  const wz::MobTemplate generic_mob;
  lua_createtable(state, static_cast<int>(globals.size()), 0);
  int global_index = 0;
  for (const game::reward::GlobalReward& global : globals) {
    lua_createtable(state, 0, 6);
    lua_pushinteger(state, global.min_level);
    lua_setfield(state, -2, "minLevel");
    lua_pushinteger(state, global.max_level);
    lua_setfield(state, -2, "maxLevel");
    lua_pushinteger(state, global.entry.min);
    lua_setfield(state, -2, "min");
    lua_pushinteger(state, global.entry.max);
    lua_setfield(state, -2, "max");
    lua_pushnumber(state, game::reward::EffectiveDropChancePercent(
                              global.entry, rates, generic_mob));
    lua_setfield(state, -2, "chance");
    lua_pushinteger(state, global.entry.quest_id);
    lua_setfield(state, -2, "questId");
    lua_rawseti(state, -2, ++global_index);
  }
  lua_setfield(state, -2, "globals");

  const std::span<const game::reward::ItemDropper> droppers =
      rewards->GetDroppers(item_id);
  const wz::MobInfo& mob_info = wz::MobInfo::Get();
  const wz::StringInfo& strings = wz::StringInfo::Get();
  std::vector<ItemDropperRow> rows;
  rows.reserve(droppers.size());
  for (const game::reward::ItemDropper& dropper : droppers) {
    const wz::MobTemplate* mob = mob_info.GetMobTemplate(dropper.mob_id);
    if (mob == nullptr) {
      continue;
    }
    const game::reward::RewardEntry entry{.item_id = dropper.item_id,
                                          .min = dropper.min,
                                          .max = dropper.max,
                                          .prob = dropper.prob,
                                          .quest_id = dropper.quest_id,
                                          .group_size = dropper.group_size};
    rows.push_back(
        {.mob_id = dropper.mob_id,
         .name = strings.GetMobName(dropper.mob_id),
         .level = mob->level(),
         .min = dropper.min,
         .max = dropper.max,
         .chance = game::reward::EffectiveDropChancePercent(entry, rates, *mob),
         .quest_id = dropper.quest_id});
  }
  const size_t total_mobs = rows.size();
  const size_t shown = std::min(rows.size(), kMaxItemDropperRows);
  std::ranges::partial_sort(
      rows, rows.begin() + static_cast<std::ptrdiff_t>(shown),
      [](const ItemDropperRow& left, const ItemDropperRow& right) {
        return std::tuple(left.quest_id != 0, -left.chance, left.level,
                          left.mob_id) < std::tuple(right.quest_id != 0,
                                                    -right.chance, right.level,
                                                    right.mob_id);
      });

  lua_createtable(state, static_cast<int>(shown), 0);
  for (size_t i = 0; i < shown; ++i) {
    const ItemDropperRow& row = rows[i];
    lua_createtable(state, 0, 7);
    lua_pushinteger(state, row.mob_id);
    lua_setfield(state, -2, "id");
    lua_pushlstring(state, row.name.data(), row.name.size());
    lua_setfield(state, -2, "name");
    lua_pushinteger(state, row.level);
    lua_setfield(state, -2, "level");
    lua_pushinteger(state, row.min);
    lua_setfield(state, -2, "min");
    lua_pushinteger(state, row.max);
    lua_setfield(state, -2, "max");
    lua_pushnumber(state, row.chance);
    lua_setfield(state, -2, "chance");
    lua_pushinteger(state, row.quest_id);
    lua_setfield(state, -2, "questId");
    lua_rawseti(state, -2, static_cast<int>(i + 1));
  }
  lua_setfield(state, -2, "mobs");
  lua_pushinteger(state, static_cast<int>(total_mobs));
  lua_setfield(state, -2, "totalMobs");
  return 1;
}

}  // namespace lonems::script

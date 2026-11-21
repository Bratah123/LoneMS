#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/party_quest_constants.h"
#include "game/constants/script_constants.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/object_slots.h"
#include "game/field/pool/npc_pool.h"
#include "game/mob/mob.h"
#include "game/npc/npc.h"
#include "net/packets/field/npc_pool_packet.h"
#include "script/binding/binding.h"
#include "script/binding/field.h"
#include "script/binding/reactor.h"
#include "script/binding/spawn.h"
#include "script/conversation.h"
#include "user/direction_mode.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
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
                     "options: { flip: boolean?, hide: boolean? }?) -> "
                     "number") {
  game::field::Field& field = ResolveLive(self, args);
  const game::field::ScriptNpcSpawn spawn{
      .template_id = args.CheckInt(1),
      .x = args.CheckInt(2),
      .y = args.CheckInt(3),
      .flip = args.OptTableBool(4, "flip").value_or(false),
      .hide = args.OptTableBool(4, "hide").value_or(false),
      .owner_id = ScriptNpcOwner(field, args)};
  if (!std::in_range<int16_t>(spawn.x) || !std::in_range<int16_t>(spawn.y)) {
    luaL_argerror(args.state(), 3, "x and y must fit 16 bits");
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
              .y = reactor->y});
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

}  // namespace lonems::script

#include "script/binding/spawn.h"

#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/object_slots.h"
#include "game/field/pool/debuff_obj_pool.h"
#include "net/packets/field/field_packet.h"
#include "script/binding/binding.h"
#include "util/time.h"
#include "wz/effect_art_info.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/reactor_info.h"

namespace lonems::script {

int PushSpawnedMobs(const ScriptArgs& args, game::field::Field& field,
                    const int32_t mob_id, const int32_t x, const int32_t y,
                    const int32_t count, const int count_arg) {
  lua_State* state = args.state();
  if (wz::MobInfo::Get().GetMobTemplate(mob_id) == nullptr) {
    luaL_error(state, "mob %d does not exist", mob_id);
  }
  if (count < 1 || count > game::field::kMaxScriptSpawnMobs) {
    luaL_argerror(state, count_arg, "count out of range");
  }
  lua_createtable(state, count, 0);
  for (int32_t i = 0; i < count; ++i) {
    const std::optional<game::field::ObjectId> mob =
        field.SpawnMob(mob_id, x, y);
    if (!mob) {
      break;
    }
    lua_pushnumber(state, static_cast<double>(*mob));
    lua_rawseti(state, -2, i + 1);
  }
  return 1;
}

namespace {

constexpr int32_t kMinObstacleAtomType = 1;
constexpr int32_t kMaxObstacleAtomType = 52;
constexpr int32_t kMaxObstacleAtomDamagePercent = 100;
constexpr int32_t kMaxObstacleAtomExtent = 10000;
constexpr int32_t kMaxObstacleAtomDelay = 60000;
constexpr int32_t kMaxObstacleAtomAngle = 359;
constexpr int32_t kMinAtomCoordinate = std::numeric_limits<int16_t>::min();
constexpr int32_t kMaxAtomCoordinate = std::numeric_limits<int16_t>::max();
constexpr uint32_t kObtacleAtomUnusedValue = 0;
constexpr int32_t kMinScriptDebuffObjSeconds = 1;
constexpr int32_t kMaxScriptDebuffObjSeconds = 600;

int32_t AtomInt(lua_State* state, const int table, const char* key,
                const int32_t low, const int32_t high) {
  lua_getfield(state, table, key);
  const std::optional<int32_t> value =
      lua_type(state, -1) == LUA_TNUMBER
          ? std::optional(static_cast<int32_t>(lua_tointeger(state, -1)))
          : std::nullopt;
  lua_pop(state, 1);
  if (!value || *value < low || *value > high) {
    luaL_error(state, "%s is missing or out of range", key);
  }
  return *value;
}

std::string_view ScriptDebuffObjString(lua_State* state, const int table,
                                       const char* key) {
  lua_getfield(state, table, key);
  size_t length = 0;
  const char* text = lua_type(state, -1) == LUA_TSTRING
                         ? lua_tolstring(state, -1, &length)
                         : nullptr;
  const std::string_view value =
      text == nullptr ? std::string_view() : std::string_view(text, length);
  if (value.empty()) {
    lua_pop(state, 1);
    luaL_error(state, "debuff object %s is missing", key);
  }
  return value;
}

std::string_view ScriptDebuffObjTag(lua_State* state, const int table,
                                    const wz::FieldTemplate& field_template) {
  const std::string_view tag = ScriptDebuffObjString(state, table, "tag");
  const std::span<const wz::TaggedObject> objects =
      field_template.tagged_objects();
  const auto found = std::ranges::find(objects, tag, &wz::TaggedObject::tag);
  lua_pop(state, 1);
  if (found == objects.end()) {
    luaL_error(state, "no object of field %d carries the debuff object tag",
               field_template.field_id());
  }
  return found->tag;
}

std::string_view ScriptDebuffObjEffect(lua_State* state, const int table) {
  const std::string_view effect = ScriptDebuffObjString(state, table, "effect");
  const wz::DebuffObjArt* art =
      wz::EffectArtInfo::Get().GetDebuffObjArt(effect);
  lua_pop(state, 1);
  if (art == nullptr) {
    luaL_error(state, "debuff object effect has no DebuffObjEff art");
  }
  return art->effect;
}

}  // namespace

int PushSpawnedReactor(const ScriptArgs& args, game::field::Field& field,
                       const int first_arg) {
  const int32_t template_id = args.CheckInt(first_arg);
  const int32_t x = args.CheckInt(first_arg + 1);
  const int32_t y = args.CheckInt(first_arg + 2);
  const bool flip = args.OptBool(first_arg + 3, false);
  if (wz::ReactorInfo::Get().GetReactorTemplate(template_id) == nullptr) {
    luaL_error(args.state(), "reactor %d does not exist", template_id);
  }
  if (!std::in_range<int16_t>(x) || !std::in_range<int16_t>(y)) {
    luaL_argerror(args.state(), args.stack_index(first_arg + 1),
                  "x and y must fit 16 bits");
  }
  return args.Return(static_cast<int64_t>(field.SpawnScriptedReactor(
      template_id, static_cast<int16_t>(x), static_cast<int16_t>(y), flip)));
}

void CreateObstacleAtoms(const ScriptArgs& args, game::field::Field& field,
                         const int atoms_arg) {
  lua_State* state = args.state();
  const int table = args.stack_index(atoms_arg);
  luaL_checktype(state, table, LUA_TTABLE);
  const auto count = static_cast<size_t>(lua_objlen(state, table));
  if (count == 0 || count > game::field::kMaxObstacleAtomsPerPacket) {
    luaL_argerror(state, table, "1 to 32 atoms expected");
  }
  std::array<net::packets::field::ObtacleAtomInfo,
             game::field::kMaxObstacleAtomsPerPacket>
      atoms{};
  for (size_t i = 0; i < count; ++i) {
    lua_rawgeti(state, table, static_cast<int>(i + 1));
    const int atom = lua_gettop(state);
    luaL_checktype(state, atom, LUA_TTABLE);
    net::packets::field::ObtacleAtomInfo& info = atoms[i];
    info.type = static_cast<uint32_t>(AtomInt(
        state, atom, "type", kMinObstacleAtomType, kMaxObstacleAtomType));
    info.x = AtomInt(state, atom, "x", kMinAtomCoordinate, kMaxAtomCoordinate);
    info.y = AtomInt(state, atom, "y", kMinAtomCoordinate, kMaxAtomCoordinate);
    info.speed = AtomInt(state, atom, "speed", 1, kMaxObstacleAtomExtent);
    info.speed_factor =
        AtomInt(state, atom, "speedFactor", 1, kMaxObstacleAtomExtent);
    info.unused = kObtacleAtomUnusedValue;
    info.radius = static_cast<uint32_t>(
        AtomInt(state, atom, "radius", 0, kMaxObstacleAtomExtent));
    info.damage_r = static_cast<uint32_t>(AtomInt(
        state, atom, "damagePercent", 0, kMaxObstacleAtomDamagePercent));
    info.delay_ms = static_cast<uint32_t>(
        AtomInt(state, atom, "delay", 0, kMaxObstacleAtomDelay));
    info.distance = static_cast<uint32_t>(
        AtomInt(state, atom, "distance", 0, kMaxObstacleAtomExtent));
    info.angle = static_cast<uint32_t>(
        AtomInt(state, atom, "angle", 0, kMaxObstacleAtomAngle));
    lua_pop(state, 1);
  }
  static_cast<void>(field.CreateObstacleAtoms(std::span(atoms).first(count),
                                              game::field::FieldClock::now()));
}

void CreateDebuffObjs(const ScriptArgs& args, game::field::Field& field,
                      const int entries_arg) {
  lua_State* state = args.state();
  const int table = args.stack_index(entries_arg);
  luaL_checktype(state, table, LUA_TTABLE);
  const auto count = static_cast<size_t>(lua_objlen(state, table));
  if (count == 0 || count > game::field::kMaxDebuffObjs) {
    luaL_argerror(state, table, "1 to 16 debuff objects expected");
  }
  std::array<game::field::DebuffObjRequest, game::field::kMaxDebuffObjs>
      requests{};
  for (size_t i = 0; i < count; ++i) {
    lua_rawgeti(state, table, static_cast<int>(i + 1));
    const int entry = lua_gettop(state);
    luaL_checktype(state, entry, LUA_TTABLE);
    game::field::DebuffObjRequest& request = requests[i];
    request.tag = ScriptDebuffObjTag(state, entry, field.field_template());
    request.effect = ScriptDebuffObjEffect(state, entry);
    request.kind = static_cast<net::packets::field::DebuffObjKind>(AtomInt(
        state, entry, "kind",
        static_cast<int32_t>(net::packets::field::DebuffObjKind::kOneShot),
        static_cast<int32_t>(net::packets::field::DebuffObjKind::kPersistent)));
    request.duration_ms = static_cast<int32_t>(
        AtomInt(state, entry, "seconds", kMinScriptDebuffObjSeconds,
                kMaxScriptDebuffObjSeconds) *
        util::kMillisPerSecond);
    request.key = field.NextDebuffObjKey();
    request.data_type = game::constants::kUnknownDebuffObjDataType;
    lua_pop(state, 1);
  }
  static_cast<void>(field.DebuffObjOn(std::span(requests).first(count),
                                      game::field::FieldClock::now()));
}

}  // namespace lonems::script
#include "script/binding/spawn.h"

#include <lua.h>
#include <lualib.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/object_slots.h"
#include "net/packets/field/field_packet.h"
#include "script/binding/binding.h"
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

// Effect/BasicEff.img/ObtacleAtom holds the art of types 1 to 52
constexpr int32_t kMinObstacleAtomType = 1;
constexpr int32_t kMaxObstacleAtomType = 52;
// true_dam_r is a percent of the user's max HP
constexpr int32_t kMaxObstacleAtomDamagePercent = 100;
// The bound on a script's box, fall height and speed
constexpr int32_t kMaxObstacleAtomExtent = 10000;
// The most a script staggers one atom's creation, in ms
constexpr int32_t kMaxObstacleAtomDelay = 60000;
// Atom points are field coordinates, which fit 16 bits
constexpr int32_t kMinAtomCoordinate = std::numeric_limits<int16_t>::min();
constexpr int32_t kMaxAtomCoordinate = std::numeric_limits<int16_t>::max();
// OnCreateObtacle 0x7F8A30 mob_dam_r: the atoms never hit mobs
constexpr uint32_t kObstacleAtomNoMobDamage = 0;

int32_t AtomInt(lua_State* state, const int table, const char* key,
                const int32_t low, const int32_t high) {
  lua_getfield(state, table, key);
  const std::optional<int32_t> value =
      lua_type(state, -1) == LUA_TNUMBER
          ? std::optional(static_cast<int32_t>(lua_tointeger(state, -1)))
          : std::nullopt;
  lua_pop(state, 1);
  if (!value || *value < low || *value > high) {
    luaL_error(state, "obstacle atom %s is missing or out of range", key);
  }
  return *value;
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
    info.atom_type = static_cast<uint32_t>(AtomInt(
        state, atom, "type", kMinObstacleAtomType, kMaxObstacleAtomType));
    info.start_x =
        AtomInt(state, atom, "startX", kMinAtomCoordinate, kMaxAtomCoordinate);
    info.start_y =
        AtomInt(state, atom, "startY", kMinAtomCoordinate, kMaxAtomCoordinate);
    info.end_x =
        AtomInt(state, atom, "endX", kMinAtomCoordinate, kMaxAtomCoordinate);
    info.end_y =
        AtomInt(state, atom, "endY", kMinAtomCoordinate, kMaxAtomCoordinate);
    info.hit_box_range = static_cast<uint32_t>(
        AtomInt(state, atom, "hitBox", 0, kMaxObstacleAtomExtent));
    info.true_dam_r = static_cast<uint32_t>(AtomInt(
        state, atom, "damagePercent", 0, kMaxObstacleAtomDamagePercent));
    info.mob_dam_r = kObstacleAtomNoMobDamage;
    info.create_delay = static_cast<uint32_t>(
        AtomInt(state, atom, "delay", 0, kMaxObstacleAtomDelay));
    info.height = static_cast<uint32_t>(
        AtomInt(state, atom, "height", 0, kMaxObstacleAtomExtent));
    info.v_per_sec = static_cast<uint32_t>(
        AtomInt(state, atom, "speed", 1, kMaxObstacleAtomExtent));
    lua_pop(state, 1);
  }
  field.CreateObstacleAtoms(std::span(atoms).first(count));
}

}  // namespace lonems::script
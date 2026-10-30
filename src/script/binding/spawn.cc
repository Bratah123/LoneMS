#include "script/binding/spawn.h"

#include <lua.h>
#include <lualib.h>

#include <cstdint>
#include <optional>

#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/object_slots.h"
#include "script/binding/binding.h"
#include "wz/mob_info.h"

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

}  // namespace lonems::script
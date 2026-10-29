#ifndef LONEMS_SCRIPT_BINDING_SPAWN_H_
#define LONEMS_SCRIPT_BINDING_SPAWN_H_

#include <cstdint>

#include "game/field/field.h"
#include "script/binding/binding.h"

namespace lonems::script {

// Spawns count mobs of mob_id at (x, y) and pushes the list of their object
// ids. count_arg is the argument index named in a count error
int PushSpawnedMobs(const ScriptArgs& args, game::field::Field& field,
                    int32_t mob_id, int32_t x, int32_t y, int32_t count,
                    int count_arg);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_SPAWN_H_
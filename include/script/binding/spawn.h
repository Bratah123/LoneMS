#ifndef LONEMS_SCRIPT_BINDING_SPAWN_H_
#define LONEMS_SCRIPT_BINDING_SPAWN_H_

#include <cstdint>

#include "script/binding/binding.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::script {

// Spawns count mobs of mob_id at (x, y) and pushes the list of their object
// ids. count_arg is the argument index named in a count error
int PushSpawnedMobs(const ScriptArgs& args, game::field::Field& field,
                    int32_t mob_id, int32_t x, int32_t y, int32_t count,
                    int count_arg);

// A script reactor at (x, y). Pushes its object id, 0 when the field refused
int PushSpawnedReactor(const ScriptArgs& args, game::field::Field& field,
                       int first_arg);

void CreateObstacleAtoms(const ScriptArgs& args, game::field::Field& field,
                         int atoms_arg);

void CreateDebuffObjs(const ScriptArgs& args, game::field::Field& field,
                      int entries_arg);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_SPAWN_H_
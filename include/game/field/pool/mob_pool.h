#ifndef LONEMS_GAME_FIELD_POOL_MOB_POOL_H_
#define LONEMS_GAME_FIELD_POOL_MOB_POOL_H_

#include <chrono>
#include <cstdint>
#include <vector>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "user/user.h"
#include "wz/field_info.h"

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

// One Map.wz life entry of type mob and the mob it keeps alive.
struct MobGen {
  const wz::FieldLife* life = nullptr;
  std::chrono::milliseconds regen_delay{};
  bool respawns = true;
  FieldClock::time_point next_regen;
  ObjectId alive = 0;
};

// Client CMobPool.
class MobPool {
 public:
  void BuildGens(const wz::FieldTemplate& field_template);

  [[nodiscard]] mob::Mob* Find(ObjectId object_id) {
    return mobs_.Find(object_id);
  }
  [[nodiscard]] size_t size() const { return mobs_.size(); }

  void SpawnInitial(FieldClock::time_point now, const UserPool& users);
  // Respawns every gen that is due. Only runs while the field has users.
  void Update(FieldClock::time_point now, const UserPool& users);
  void Remove(ObjectId object_id, mob::MobLeaveType leave_type,
              FieldClock::time_point now, const UserPool& users);

  void SendEnterField(const user::User& user) const;
  void OnUserEnter(const user::User& user);
  void OnUserLeave(const user::User& user, const UserPool& users);

 private:
  void Spawn(MobGen& gen, uint32_t gen_index, mob::MobAppearType appear,
             const UserPool& users);

  ObjectSlots<mob::Mob> mobs_;
  std::vector<MobGen> gens_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_MOB_POOL_H_

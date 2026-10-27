#ifndef LONEMS_GAME_FIELD_POOL_NPC_POOL_H_
#define LONEMS_GAME_FIELD_POOL_NPC_POOL_H_

#include <cstdint>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/npc/npc.h"
#include "user/user.h"
#include "wz/field_info.h"

namespace lonems::game::field {

// Client CNpcPool. NPCs come from the template once and never respawn.
class NpcPool {
 public:
  void SpawnFromTemplate(const wz::FieldTemplate& field_template);

  [[nodiscard]] const npc::Npc* Find(ObjectId object_id) const {
    return npcs_.Find(object_id);
  }
  [[nodiscard]] npc::Npc* Find(ObjectId object_id) {
    return npcs_.Find(object_id);
  }

  // Sends every NPC to a user who just entered.
  void SendEnterField(const user::User& user) const;
  // Hands uncontrolled NPCs to the user.
  void OnUserEnter(const user::User& user);
  // Moves the user's NPCs to another user of the pool, or clears them.
  void OnUserLeave(const user::User& user, const UserPool& users);

 private:
  ObjectSlots<npc::Npc> npcs_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_NPC_POOL_H_

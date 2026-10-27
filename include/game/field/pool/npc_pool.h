#ifndef LONEMS_GAME_FIELD_POOL_NPC_POOL_H_
#define LONEMS_GAME_FIELD_POOL_NPC_POOL_H_

#include <cstddef>
#include <cstdint>

#include "game/field/field_data.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/npc/npc.h"
#include "user/user.h"
#include "wz/field_info.h"

namespace lonems::game::field {

struct NpcReloadCount {
  size_t added = 0;
  size_t removed = 0;
};

// Client CNpcPool. NPCs come from Map.wz and the field file and never respawn
class NpcPool {
 public:
  void Spawn(const wz::FieldTemplate& field_template, const FieldData* data);
  // A new field file: removes and adds the placements that changed, live
  NpcReloadCount Reload(const wz::FieldTemplate& field_template,
                        const FieldData* data, const UserPool& users);

  [[nodiscard]] const npc::Npc* Find(ObjectId object_id) const {
    return npcs_.Find(object_id);
  }
  [[nodiscard]] npc::Npc* Find(ObjectId object_id) {
    return npcs_.Find(object_id);
  }

  // A Quick Move NPC at the owner's position. The owner controls it
  npc::Npc& SpawnForOwner(int32_t template_id,
                          const user::FieldPosition& position, uint32_t owner);
  [[nodiscard]] const npc::Npc* FindOwned(int32_t template_id,
                                          uint32_t owner) const;

  // Sends every NPC the user can see to a user who just entered
  void SendEnterField(const user::User& user) const;
  // Hands uncontrolled NPCs to the user
  void OnUserEnter(const user::User& user);
  // Erases the user's own NPCs and moves the shared ones it controlled
  void OnUserLeave(const user::User& user, const UserPool& users);

 private:
  ObjectSlots<npc::Npc> npcs_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_NPC_POOL_H_

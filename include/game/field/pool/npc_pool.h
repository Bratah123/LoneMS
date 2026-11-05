#ifndef LONEMS_GAME_FIELD_POOL_NPC_POOL_H_
#define LONEMS_GAME_FIELD_POOL_NPC_POOL_H_

#include <cstddef>
#include <cstdint>
#include <expected>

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

// An NPC a script adds. It stands on the floor at or below (x, y)
struct ScriptNpcSpawn {
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  bool flip = false;
  bool hide = false;
  // The character whose leaving removes it, 0 to keep it until removed
  uint32_t owner_id = 0;
};

enum class NpcAddError : uint8_t {
  kNoTemplate,
  kFieldFull,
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
  [[nodiscard]] bool HasNpc(int32_t template_id) const;
  [[nodiscard]] const npc::Npc* FindByTemplate(int32_t template_id) const;

  // Adds a script NPC, shows it to the field and gives it a controller
  [[nodiscard]] std::expected<ObjectId, NpcAddError> Add(
      const wz::FieldTemplate& field_template, const ScriptNpcSpawn& spawn,
      const UserPool& users);
  // Removes a script NPC from the field. False for any other NPC
  bool Remove(ObjectId object_id, const UserPool& users);
  [[nodiscard]] size_t script_npc_count() const { return script_npc_count_; }

  // Sends every NPC to a user who just entered
  void SendEnterField(const user::User& user) const;
  // Hands uncontrolled NPCs to the user
  void OnUserEnter(const user::User& user);
  // Removes the user's script NPCs, moves the ones it controlled to another
  void OnUserLeave(const user::User& user, const UserPool& users);

 private:
  ObjectSlots<npc::Npc> npcs_;
  size_t script_npc_count_ = 0;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_NPC_POOL_H_

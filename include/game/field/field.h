#ifndef LONEMS_GAME_FIELD_FIELD_H_
#define LONEMS_GAME_FIELD_FIELD_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "game/field/field_data.h"
#include "game/field/field_state.h"
#include "game/field/move_path.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/npc_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/reward/reward.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/stage/stage_packet.h"
#include "script/script_engine.h"
#include "user/user.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

// What every field of one channel shares, owned by its FieldManager
struct FieldChannel {
  uint8_t channel_id = 0;
  const net::packets::stage::FieldNotifier* notifier = nullptr;
  script::ScriptEngine* script_engine = nullptr;
  // Swapped by !reload rewards. A kill keeps the snapshot it started with
  std::shared_ptr<const reward::RewardInfo> rewards;
  // Swapped by !reload fields, then every loaded field reloads its NPCs
  std::shared_ptr<const FieldDataInfo> field_data;
  util::Rng* rng = nullptr;
};

// A CP 641 MobMove request, decoded by the handler
struct MobMoveRequest {
  ObjectId object_id = 0;
  uint16_t ctrl_sn = 0;
  uint8_t flags = 0;
  uint8_t action = 0;
  uint32_t target_info = 0;
  std::span<const std::pair<int16_t, int16_t>> multi_target;
  std::span<const int16_t> rand_times;
  const MovePath* path = nullptr;
};

// A CP 664 NpcMove request (CNpc::GenerateMovePath 0xB584C0)
struct NpcMoveRequest {
  ObjectId object_id = 0;
  int8_t action = 0;
  int8_t chat = 0;
  uint32_t duration = 0;
  const MovePath* path = nullptr;
};

// A CP 245 request (CUserLocal::TryRegisterTeleport 0x14D0C40)
struct PortalTeleportRequest {
  uint8_t field_key = 0;
  std::string_view portal_name;
  FieldPoint position;
  FieldPoint target_position;
};

// A CP 85 request from a portal (CField::SendTransferFieldRequest 0x79CAB0)
struct TransferFieldRequest {
  uint8_t field_key = 0;
  std::string_view portal_name;
  FieldPoint position;
};

// Client CField
class Field {
 public:
  Field(const wz::FieldTemplate& field_template, const FieldChannel& channel,
        FieldClock::time_point now);

  [[nodiscard]] int32_t field_id() const { return field_template_->field_id(); }
  [[nodiscard]] const wz::FieldTemplate& field_template() const {
    return *field_template_;
  }
  [[nodiscard]] const FieldStageState& stage_state() const {
    return stage_state_;
  }

  // The only entry into a field: sends SetField and the field contents
  void AddUser(user::User& user, TransferTarget target,
               FieldClock::time_point now);
  // The only exit: clears every reference the field has to the user
  void RemoveUser(user::User& user, FieldClock::time_point now);

  // The sn of the start point portal nearest to position, else fallback
  [[nodiscard]] int32_t NearestStartPoint(const user::FieldPosition& position,
                                          int32_t fallback) const;

  // This field's file in the channel's snapshot, or null when it has none
  [[nodiscard]] const FieldData* field_data() const;
  // After a field data swap: NpcLeaveField / NpcEnterField for the changes
  NpcReloadCount ReloadFieldData();

  // LP 818 for one user. Null when that user already has this NPC
  const npc::Npc* SpawnQuickMoveNpc(const user::User& user,
                                    int32_t template_id);

  [[nodiscard]] bool empty() const { return user_pool_.empty(); }
  [[nodiscard]] FieldClock::time_point empty_since() const {
    return empty_since_;
  }

  // Client CField::Update
  void Update(FieldClock::time_point now);

  void OnUserMove(user::User& user, std::span<const uint8_t> raw_path,
                  const MovePath& path) const;
  void OnMobMove(const user::User& controller, const MobMoveRequest& request,
                 bool next_attack_possible);
  // Relays LP 820 to every user who sees the NPC, the controller included
  void OnNpcMove(const user::User& controller, const NpcMoveRequest& request);
  // LP 539 to every other user of the field
  void OnUserEmotion(const user::User& user, int32_t emotion, int32_t duration,
                     bool by_item_option) const;
  // CP 245: moves the user to the target portal. False when refused
  [[nodiscard]] bool OnUserPortalTeleport(user::User& user,
                                          const PortalTeleportRequest& request);
  // CP 85 through a portal: where the portal leads, or nullopt when refused
  [[nodiscard]] std::optional<TransferTarget> OnUserTransferFieldRequest(
      const user::User& user, const TransferFieldRequest& request) const;

  // A kill: quest kill counts for the killers, then the mob's rewards
  void OnMobDead(const mob::Mob& mob, std::span<const uint32_t> killers,
                 FieldClock::time_point now);
  // Rolls a mob's rewards at a point, owned by the first killer
  size_t DropRewards(const wz::MobTemplate& mob, int16_t x, int16_t y,
                     uint32_t source_id, std::span<const uint32_t> killers,
                     FieldClock::time_point now);
  // CP 669. Every answer unlocks the client
  void OnDropPickUp(user::User& user, const DropPickUpRequest& request,
                    FieldClock::time_point now);

  [[nodiscard]] const DropPool& drop_pool() const { return drop_pool_; }
  [[nodiscard]] const UserPool& user_pool() const { return user_pool_; }
  [[nodiscard]] const NpcPool& npc_pool() const { return npc_pool_; }
  [[nodiscard]] NpcPool& npc_pool() { return npc_pool_; }
  [[nodiscard]] MobPool& mob_pool() { return mob_pool_; }

 private:
  [[nodiscard]] user::FieldPosition ResolveSpawn(
      const TransferTarget& target) const;

  const wz::FieldTemplate* field_template_;
  const FieldChannel* channel_;
  FieldStageState stage_state_;
  UserPool user_pool_;
  NpcPool npc_pool_;
  MobPool mob_pool_;
  DropPool drop_pool_;
  FieldClock::time_point empty_since_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_H_

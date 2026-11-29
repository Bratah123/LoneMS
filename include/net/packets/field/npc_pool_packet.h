#ifndef LONEMS_NET_PACKETS_FIELD_NPC_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_NPC_POOL_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/field/field_data.h"
#include "game/field/move_path.h"
#include "game/npc/npc.h"
#include "net/packet.h"

namespace lonems::net::packets::npc_pool {

// CNpcPool::OnPacket 0xB6CD70 -> CNpcPool::DecodeInitPacket 0xB6CB50
[[nodiscard]] OutPacket NpcEnterField(const game::npc::Npc& npc);

// CNpcPool::OnNpcLeaveField 0xB6C790
[[nodiscard]] OutPacket NpcLeaveField(uint32_t object_id);

// CNpcPool::OnNpcChangeController 0xB6CB10. Template and Init are always sent
[[nodiscard]] OutPacket NpcChangeController(const game::npc::Npc& npc,
                                            bool local);

// CNpc::OnMove 0xB65E20, the CP 664 body relayed to the other clients
[[nodiscard]] OutPacket NpcMove(const game::npc::Npc& npc, int8_t action,
                                int8_t chat, uint32_t duration,
                                const game::field::MovePath* path);

// CVecCtrlNpc::SetForceMoveByScript 0x1608D40 takes only 1 or -1
enum class NpcForceMoveDirection : int32_t {
  kLeft = -1,
  kRight = 1,
};

// CNpc::OnSetForceMove 0xB55620, only for an Npc.wz forceMove template
[[nodiscard]] OutPacket NpcSetForceMove(uint32_t object_id,
                                        NpcForceMoveDirection direction,
                                        int32_t distance, int32_t speed);

// CNpc::OnSetForceFlip 0xB617A0 -> CNpc+724, 0 keeps the action's facing
[[nodiscard]] OutPacket ForceFlipByScript(uint32_t object_id, int32_t flip);

// CNpc::OnViewOrHide 0xB55700 -> CNpc::ViewOrHide 0xB546A0
[[nodiscard]] OutPacket NpcViewOrHide(uint32_t object_id,
                                      const game::npc::NpcView& view);

// CNpcPool::OnNpcImitateData 0xB6CC00 updates only NPCs already in the pool
[[nodiscard]] OutPacket ImitatedNpcData(
    std::span<const game::field::FieldImitatedNpc> npcs);

[[nodiscard]] OutPacket NpcUpdateLimitedInfo(uint32_t object_id, bool enabled);

// CNpc::OnResetSpecialAction 0xB5A500 reads nothing after the object id
[[nodiscard]] OutPacket NpcSpecialActionReset(uint32_t object_id);

[[nodiscard]] OutPacket NpcEmotion(uint32_t object_id, int32_t emotion,
                                   int32_t duration_ms);

// CNpc::OnSetSpecialAction 0xB61680: an Npc.wz action name, any case
[[nodiscard]] OutPacket NpcSpecialAction(uint32_t object_id,
                                         std::string_view action,
                                         int32_t repeat_ms);

}  // namespace lonems::net::packets::npc_pool

#endif  // LONEMS_NET_PACKETS_FIELD_NPC_POOL_PACKET_H_

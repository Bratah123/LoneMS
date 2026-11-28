#ifndef LONEMS_NET_PACKETS_FIELD_FIELD_ATTACK_OBJ_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_FIELD_ATTACK_OBJ_PACKET_H_

#include <cstdint>
#include <span>

#include "game/field/object_slots.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "net/packet.h"

namespace lonems::net::packets::field_attack_obj {

// CFieldAttackObjPool::OnObjCreatePacket 0x87C790
[[nodiscard]] OutPacket ObjCreatePacket(const game::field::FieldAttackObj& obj);
// CFieldAttackObjPool::OnObjRemovePacketByKey 0x87C4B0
[[nodiscard]] OutPacket ObjRemovePacketByKey(game::field::ObjectId id);
// CFieldAttackObj::OnSetAttack 0x87A200, only to the owner of a sent object
[[nodiscard]] OutPacket SetAttack(game::field::ObjectId id,
                                  uint8_t attack_index);
// CFieldAttackObjPool::OnAllObjInfoPacket 0x87C940, one object per packet
[[nodiscard]] OutPacket FieldAttackObjSendAll(
    const game::field::FieldAttackObj& obj);
// CFieldAttackObjPool::OnObjRemoveListPacket 0x87C560
[[nodiscard]] OutPacket ObjRemoveListPacket(
    std::span<const game::field::ObjectId> ids);
// CFieldAttackObj::OnResultBoard 0x878DB0. A refusal carries the real owner
[[nodiscard]] OutPacket ResultBoard(game::field::ObjectId id, bool success,
                                    uint32_t boarder_id, uint32_t owner_id);
// CFieldAttackObj::OnResultGetOff 0x877A70
[[nodiscard]] OutPacket ResultGetOff(game::field::ObjectId id, bool success);
// CFieldAttackObj::OnPushAct 0x87A220
[[nodiscard]] OutPacket FieldAttackObjPushAct(game::field::ObjectId id,
                                              uint32_t act, bool flip);

}  // namespace lonems::net::packets::field_attack_obj

#endif  // LONEMS_NET_PACKETS_FIELD_FIELD_ATTACK_OBJ_PACKET_H_

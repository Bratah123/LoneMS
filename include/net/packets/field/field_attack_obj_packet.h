#ifndef LONEMS_NET_PACKETS_FIELD_FIELD_ATTACK_OBJ_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_FIELD_ATTACK_OBJ_PACKET_H_

#include <cstdint>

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

}  // namespace lonems::net::packets::field_attack_obj

#endif  // LONEMS_NET_PACKETS_FIELD_FIELD_ATTACK_OBJ_PACKET_H_

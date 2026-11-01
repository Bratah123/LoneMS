#include "net/packets/field/field_attack_obj_packet.h"

#include <cstdint>

#include "game/field/object_slots.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field_attack_obj {

namespace {

// RequestBoardFromLocalUser 0x87B870: an obj+8 of 0 lets anyone board
constexpr uint32_t kNoFieldAttackObjBoardReserve = 0;

// The fields OnObjCreatePacket 0x87C790 and OnAllObjInfoPacket 0x87C940 share
void EncodeObj(OutPacket& packet, const game::field::FieldAttackObj& obj) {
  packet.Encode4(obj.id);
  packet.Encode4(static_cast<uint32_t>(obj.template_id));
  packet.Encode4(obj.owner_id);
  packet.Encode4(kNoFieldAttackObjBoardReserve);
  packet.Encode4(static_cast<uint32_t>(obj.x));
  packet.Encode4(static_cast<uint32_t>(obj.y));
  packet.Encode1(obj.flip ? 1 : 0);
}

}  // namespace

OutPacket ObjCreatePacket(const game::field::FieldAttackObj& obj) {
  OutPacket packet(opcode::Server::kObjCreatePacket);
  EncodeObj(packet, obj);
  return packet;
}

OutPacket ObjRemovePacketByKey(const game::field::ObjectId id) {
  OutPacket packet(opcode::Server::kObjRemovePacketByKey);
  packet.Encode4(id);
  return packet;
}

OutPacket SetAttack(const game::field::ObjectId id,
                    const uint8_t attack_index) {
  OutPacket packet(opcode::Server::kSetAttack);
  packet.Encode4(id);
  packet.Encode4(attack_index);
  return packet;
}

OutPacket FieldAttackObjSendAll(const game::field::FieldAttackObj& obj) {
  OutPacket packet(opcode::Server::kFieldAttackObjSendAll);
  EncodeObj(packet, obj);
  return packet;
}

}  // namespace lonems::net::packets::field_attack_obj

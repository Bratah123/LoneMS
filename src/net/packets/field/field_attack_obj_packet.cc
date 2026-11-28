#include "net/packets/field/field_attack_obj_packet.h"

#include <cstdint>
#include <span>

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

OutPacket ObjRemoveListPacket(
    const std::span<const game::field::ObjectId> ids) {
  OutPacket packet(opcode::Server::kObjRemoveListPacket);
  packet.Encode4(static_cast<uint32_t>(ids.size()));
  for (const game::field::ObjectId id : ids) {
    packet.Encode4(id);
  }
  return packet;
}

OutPacket ResultBoard(const game::field::ObjectId id, const bool success,
                      const uint32_t boarder_id, const uint32_t owner_id) {
  OutPacket packet(opcode::Server::kResultBoard);
  packet.Encode4(id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode4(boarder_id);
  packet.Encode4(owner_id);
  return packet;
}

OutPacket ResultGetOff(const game::field::ObjectId id, const bool success) {
  OutPacket packet(opcode::Server::kResultGetOff);
  packet.Encode4(id);
  packet.Encode1(success ? 1 : 0);
  return packet;
}

OutPacket FieldAttackObjPushAct(const game::field::ObjectId id,
                                const uint32_t act, const bool flip) {
  OutPacket packet(opcode::Server::kFieldAttackObjPushAct);
  packet.Encode4(id);
  packet.Encode4(act);
  packet.Encode1(flip ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::field_attack_obj

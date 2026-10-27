#include "net/packets/field/npc_pool_packet.h"

#include <cstdint>

#include "game/field/move_path.h"
#include "game/npc/npc.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::npc_pool {

OutPacket NpcEnterField(const game::npc::Npc& npc) {
  OutPacket packet(opcode::Server::kNpcEnterField);
  packet.Encode4(npc.object_id());
  packet.Encode4(static_cast<uint32_t>(npc.template_id()));
  npc.EncodeInitData(packet);
  return packet;
}

OutPacket NpcEnterFieldForQuickMove(const game::npc::Npc& npc) {
  OutPacket packet(opcode::Server::kNpcEnterFieldForQuickMove);
  packet.Encode4(npc.object_id());
  packet.Encode4(static_cast<uint32_t>(npc.template_id()));
  npc.EncodeInitData(packet);
  return packet;
}

OutPacket NpcLeaveField(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kNpcLeaveField);
  packet.Encode4(object_id);
  return packet;
}

OutPacket NpcChangeController(const game::npc::Npc& npc, const bool local) {
  OutPacket packet(opcode::Server::kNpcChangeController);
  packet.Encode1(local ? 1 : 0);
  packet.Encode4(npc.object_id());
  if (local) {
    packet.Encode4(static_cast<uint32_t>(npc.template_id()));
    npc.EncodeInitData(packet);
  }
  return packet;
}

OutPacket NpcMove(const game::npc::Npc& npc, const int8_t action,
                  const int8_t chat, const uint32_t duration,
                  const game::field::MovePath* path) {
  OutPacket packet(opcode::Server::kNpcMove);
  packet.Encode4(npc.object_id());
  packet.Encode1(static_cast<uint8_t>(action));
  packet.Encode1(static_cast<uint8_t>(chat));
  packet.Encode4(duration);
  if (npc.moves() && path != nullptr) {
    path->Encode(packet, false);
  }
  return packet;
}

}  // namespace lonems::net::packets::npc_pool

#include "net/packets/field/npc_pool_packet.h"

#include <cstdint>
#include <span>
#include <string_view>

#include "game/field/field_data.h"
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
    if (const std::span<const uint8_t> raw = path->raw_without_trailer();
        !raw.empty()) {
      packet.EncodeBuffer(raw);
    } else {
      path->Encode(packet, false);
    }
  }
  return packet;
}

namespace {

// CNpc::SetSpecialAction 0xB5B060 a4: plays at once, not via the move path
constexpr bool kNpcActionLocal = true;

}  // namespace

OutPacket NpcSetForceMove(const uint32_t object_id,
                          const NpcForceMoveDirection direction,
                          const int32_t distance, const int32_t speed) {
  OutPacket packet(opcode::Server::kNpcSetForceMove);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(direction)));
  packet.Encode4(static_cast<uint32_t>(distance));
  packet.Encode4(static_cast<uint32_t>(speed));
  return packet;
}

OutPacket ForceFlipByScript(const uint32_t object_id, const int32_t flip) {
  OutPacket packet(opcode::Server::kForceFlipByScript);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(flip));
  return packet;
}

OutPacket NpcViewOrHide(const uint32_t object_id,
                        const game::npc::NpcView& view) {
  OutPacket packet(opcode::Server::kNpcViewOrHide);
  packet.Encode4(object_id);
  packet.Encode1(view.view ? 1 : 0);
  packet.Encode1(view.name_tag ? 1 : 0);
  return packet;
}

OutPacket ImitatedNpcData(
    const std::span<const game::field::FieldImitatedNpc> npcs) {
  OutPacket packet(opcode::Server::kImitatedNPCData);
  packet.Encode1(static_cast<uint8_t>(npcs.size()));
  for (const game::field::FieldImitatedNpc& npc : npcs) {
    packet.Encode4(static_cast<uint32_t>(npc.template_id));
    packet.EncodeStr(npc.name);
    npc.look.Encode(packet);
  }
  return packet;
}

OutPacket NpcUpdateLimitedInfo(const uint32_t object_id, const bool enabled) {
  OutPacket packet(opcode::Server::kNpcUpdateLimitedInfo);
  packet.Encode4(object_id);
  packet.Encode1(enabled ? 1 : 0);
  return packet;
}

OutPacket NpcSpecialActionReset(const uint32_t object_id) {
  OutPacket packet(opcode::Server::kNpcSpecialActionReset);
  packet.Encode4(object_id);
  return packet;
}

OutPacket NpcEmotion(const uint32_t object_id, const int32_t emotion,
                     const int32_t duration_ms) {
  constexpr uint8_t kOnSetEmotionB55670FlagSkipsAvatarCheck = 0;
  OutPacket packet(opcode::Server::kNpcEmotion);
  packet.Encode4(object_id);
  packet.Encode4(static_cast<uint32_t>(emotion));
  packet.Encode4(static_cast<uint32_t>(duration_ms));
  packet.Encode1(kOnSetEmotionB55670FlagSkipsAvatarCheck);
  return packet;
}

OutPacket NpcSpecialAction(const uint32_t object_id,
                           const std::string_view action,
                           const int32_t repeat_ms) {
  OutPacket packet(opcode::Server::kNpcSpecialAction);
  packet.Encode4(object_id);
  packet.EncodeStr(action);
  packet.Encode4(static_cast<uint32_t>(repeat_ms));
  packet.Encode1(kNpcActionLocal ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::npc_pool

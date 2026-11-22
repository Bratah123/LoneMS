#include "net/packets/user/gather_packet.h"

#include <cstdint>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::gather {

namespace {

// CUserRemote::OnGatherActionSet 0x1570B30: u8 active, tool and vehicle follow
constexpr uint8_t kGatherActionActive = 1;
constexpr uint8_t kGatherActionInactive = 0;

}  // namespace

OutPacket GatherRequestResult(const uint32_t reactor_object_id,
                              const GatherResult result) {
  OutPacket packet(opcode::Server::kGatherRequestResult);
  packet.Encode4(reactor_object_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(result)));
  return packet;
}

OutPacket GatherActionSetStart(const uint32_t character_id,
                               const int32_t tool_item_id,
                               const int32_t vehicle_id) {
  OutPacket packet(opcode::Server::kGatherActionSet);
  packet.Encode4(character_id);
  packet.Encode1(kGatherActionActive);
  packet.Encode4(static_cast<uint32_t>(tool_item_id));
  packet.Encode4(static_cast<uint32_t>(vehicle_id));
  return packet;
}

OutPacket GatherActionSetEnd(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kGatherActionSet);
  packet.Encode4(character_id);
  packet.Encode1(kGatherActionInactive);
  return packet;
}

OutPacket UserGatherResult(const uint32_t character_id, const bool success) {
  OutPacket packet(opcode::Server::kUserGatherResult);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::gather

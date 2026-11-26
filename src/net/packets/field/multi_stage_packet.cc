#include "net/packets/field/multi_stage_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

OutPacket MultiStageSetStage(const int32_t object_set, const uint16_t stage) {
  OutPacket packet(opcode::Server::kMultiStageStageSet);
  packet.Encode4(static_cast<uint32_t>(object_set));
  packet.Encode2(stage);
  return packet;
}

OutPacket MultiStageSetMonsterGauge(const int32_t max, const int32_t current) {
  OutPacket packet(opcode::Server::kMultiStageMobCount);
  packet.Encode4(static_cast<uint32_t>(max));
  packet.Encode4(static_cast<uint32_t>(current));
  return packet;
}

}  // namespace lonems::net::packets::field

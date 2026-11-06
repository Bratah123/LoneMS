#include "net/packets/user/wait_queue_packet.h"

#include <cstdint>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wait_queue {

namespace {

// 0x1462653 stores the third u32 at CWvsContext+30492, read nowhere found
constexpr uint32_t kUnknownWaitQueueContext30492 = 0;
// 0x146267A u32 12 shows SP 11163 and clears CWvsContext+30480
constexpr uint32_t kNoWaitQueueAlert = 0;

}  // namespace

OutPacket BossPartyCheckDone(const BossPartyCheckResult result) {
  OutPacket packet(opcode::Server::kBossPartyCheckDone);
  packet.Encode4(std::to_underlying(result));
  return packet;
}

OutPacket WaitQueueReponse(const uint32_t character_id,
                           const WaitQueueReponseType type,
                           const uint32_t queue_type, const uint32_t queue_id,
                           const WaitQueueNotice notice,
                           const WaitQueueRefuseReason reason,
                           const uint32_t field_id) {
  OutPacket packet(opcode::Server::kUserWaitQueueReponse);
  packet.Encode4(character_id);
  packet.Encode1(std::to_underlying(type));
  packet.Encode1(std::to_underlying(notice));
  packet.Encode4(queue_type);
  packet.Encode4(queue_id);
  packet.Encode4(kUnknownWaitQueueContext30492);
  packet.Encode4(std::to_underlying(reason));
  packet.Encode4(kNoWaitQueueAlert);
  if (type == WaitQueueReponseType::kRegister) {
    // 0x146251C -> CWvsContext+30480, the mapMark CUIWaitQueue draws
    packet.Encode4(field_id);
  }
  return packet;
}

}  // namespace lonems::net::packets::wait_queue

#include "net/packets/wvs_context/message_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::message {

namespace {

// CWvsContext::OnIncEXPMessage 0x1705170 bonus mask with no bonus line set
constexpr uint64_t kNoIncExpBonus = 0;
// CWvsContext::OnIncMoneyMessage 0x16F4260 -1 prints the plain gain or loss
constexpr int32_t kIncMoneyPlain = -1;

OutPacket Message(const MessageType type) {
  OutPacket packet(opcode::Server::kMessage);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

}  // namespace

OutPacket IncExp(const IncExpMessage& message) {
  OutPacket packet = Message(MessageType::kIncExp);
  packet.Encode1(message.is_last_hit ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(message.inc_exp));
  packet.Encode1(message.on_quest ? 1 : 0);
  packet.Encode8(kNoIncExpBonus);
  if (message.on_quest) {
    packet.Encode1(message.quest_bonus_rate);
    if (message.quest_bonus_rate != 0) {
      packet.Encode1(message.quest_bonus_remain_count);
    }
  }
  return packet;
}

OutPacket IncSp(const int16_t job, const uint8_t sp) {
  OutPacket packet = Message(MessageType::kIncSp);
  packet.Encode2(static_cast<uint16_t>(job));
  packet.Encode1(sp);
  return packet;
}

OutPacket IncPop(const int32_t pop) {
  OutPacket packet = Message(MessageType::kIncPop);
  packet.Encode4(static_cast<uint32_t>(pop));
  return packet;
}

OutPacket IncMoney(const int32_t money) {
  OutPacket packet = Message(MessageType::kIncMoney);
  packet.Encode4(static_cast<uint32_t>(money));
  packet.Encode4(static_cast<uint32_t>(kIncMoneyPlain));
  return packet;
}

}  // namespace lonems::net::packets::message

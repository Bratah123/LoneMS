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
// OnDropPickUpMessage 0x16F23A0 meso u8: nonzero logs StringPool 6201
constexpr bool kNoMoneyPortionLost = false;
// OnDropPickUpMessage 0x16F23A0 meso u16: above 0 shows StringPool 339
constexpr uint16_t kNoInternetCafeMoneyBonus = 0;
// OnDropPickUpMessage 0x16F23A0 meso u16: above 0 shows StringPool 340
constexpr uint16_t kNoSpottingSmallChange = 0;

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

OutPacket DropPickUpBundle(const int32_t item_id, const int32_t count) {
  OutPacket packet = Message(MessageType::kDropPickUp);
  packet.Encode1(static_cast<uint8_t>(DropPickUpMessageType::kBundle));
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(static_cast<uint32_t>(count));
  return packet;
}

OutPacket DropPickUpItem(const int32_t item_id) {
  OutPacket packet = Message(MessageType::kDropPickUp);
  packet.Encode1(static_cast<uint8_t>(DropPickUpMessageType::kItem));
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket DropPickUpMoney(const int32_t money) {
  OutPacket packet = Message(MessageType::kDropPickUp);
  packet.Encode1(static_cast<uint8_t>(DropPickUpMessageType::kMoney));
  packet.Encode1(kNoMoneyPortionLost ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(money));
  packet.Encode2(kNoInternetCafeMoneyBonus);
  packet.Encode2(kNoSpottingSmallChange);
  return packet;
}

OutPacket DropPickUpRefused(const DropPickUpMessageType type) {
  OutPacket packet = Message(MessageType::kDropPickUp);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

}  // namespace lonems::net::packets::message

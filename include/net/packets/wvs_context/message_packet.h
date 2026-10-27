#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_MESSAGE_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_MESSAGE_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::message {

// CWvsContext::OnMessage 0x1706F20 types, KMST MS_* minus one from 3 on
enum class MessageType : uint8_t {
  kIncExp = 3,
  kIncSp = 4,
  kIncPop = 5,
  kIncMoney = 6,
};

// What CWvsContext::OnIncEXPMessage 0x1705170 reads before its bonus mask
struct IncExpMessage {
  // White text when set, yellow otherwise
  bool is_last_hit = false;
  int32_t inc_exp = 0;
  // The quest reward line in the chat log instead of the side notice
  bool on_quest = false;
  // Read only when on_quest is set
  uint8_t quest_bonus_rate = 0;
  // Read only when quest_bonus_rate is not 0
  uint8_t quest_bonus_remain_count = 0;
};

// CWvsContext::OnIncEXPMessage 0x1705170
[[nodiscard]] OutPacket IncExp(const IncExpMessage& message);
// CWvsContext::OnIncSPMessage 0x16F3790
[[nodiscard]] OutPacket IncSp(int16_t job, uint8_t sp);
// CWvsContext::OnIncPOPMessage 0x16F4130
[[nodiscard]] OutPacket IncPop(int32_t pop);
// CWvsContext::OnIncMoneyMessage 0x16F4260
[[nodiscard]] OutPacket IncMoney(int32_t money);

}  // namespace lonems::net::packets::message

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_MESSAGE_PACKET_H_

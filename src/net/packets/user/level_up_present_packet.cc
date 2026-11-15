#include "net/packets/user/level_up_present_packet.h"

#include "game/character/character_records.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

// 0x14B5450: u16 step and u32 gift for the popup, then sub_6D4A60 / 6D4A90
OutPacket LevelUpPresentGiftResult(
    const game::character::LevelUpPresentCoin& coin,
    const game::character::LevelUpPresentGift& gift) {
  OutPacket packet(opcode::Server::kLevelUpPresentGiftResult);
  packet.Encode2(gift.key);
  packet.Encode4(gift.value);
  coin.Encode(packet);
  gift.Encode(packet);
  return packet;
}

OutPacket LevelUpPresentReset() {
  return OutPacket(opcode::Server::kLevelUpPresentReset);
}

OutPacket LevelUpPresentCoinUpdate(
    const game::character::LevelUpPresentCoin& coin) {
  OutPacket packet(opcode::Server::kLevelUpPresentCoinUpdate);
  coin.Encode(packet);
  return packet;
}

}  // namespace lonems::net::packets::user

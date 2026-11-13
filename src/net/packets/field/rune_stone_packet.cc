#include "net/packets/field/rune_stone_packet.h"

#include <cstdint>
#include <span>
#include <utility>

#include "game/rune_stone/rune_stone.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::rune_stone {

namespace {

// CRuneStoneForClient::Appear 0xC384F0 / AppearNoAni 0xC37BD0 read order
void EncodeStoneBody(OutPacket& packet,
                     const game::rune_stone::RuneStone& stone) {
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(stone.type)));
  packet.Encode4(static_cast<uint32_t>(stone.x));
  packet.Encode4(static_cast<uint32_t>(stone.y));
  packet.Encode1(stone.flip ? 1 : 0);
}

}  // namespace

OutPacket RuneStoneClearAndAllRegister(
    const std::span<const game::rune_stone::RuneStone> stones) {
  OutPacket packet(opcode::Server::kRuneStoneClearAndAllRegister);
  packet.Encode4(static_cast<uint32_t>(stones.size()));
  for (const game::rune_stone::RuneStone& stone : stones) {
    EncodeStoneBody(packet, stone);
  }
  return packet;
}

OutPacket RuneStoneDisappear(const int32_t index, const uint32_t character_id) {
  OutPacket packet(opcode::Server::kRuneStoneDisappear);
  packet.Encode4(static_cast<uint32_t>(index));
  packet.Encode4(character_id);
  return packet;
}

OutPacket RuneStoneAppear(const int32_t index,
                          const game::rune_stone::RuneStone& stone) {
  OutPacket packet(opcode::Server::kRuneStoneAppear);
  packet.Encode4(static_cast<uint32_t>(index));
  EncodeStoneBody(packet, stone);
  return packet;
}

}  // namespace lonems::net::packets::rune_stone

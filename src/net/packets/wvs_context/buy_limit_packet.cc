#include "net/packets/wvs_context/buy_limit_packet.h"

#include <cstdint>
#include <span>

#include "game/character/character_records.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket SetBuyLimitCount(const game::character::BuyLimitData& limit) {
  OutPacket packet(opcode::Server::kSetBuyLimitCount);
  limit.Encode(packet);
  return packet;
}

OutPacket ResetBuyLimitCount(const uint32_t npc_id,
                             const std::span<const uint16_t> item_indices) {
  OutPacket packet(opcode::Server::kResetBuyLimitCount);
  packet.Encode4(npc_id);
  packet.Encode4(static_cast<uint32_t>(item_indices.size()));
  for (const uint16_t index : item_indices) {
    packet.Encode2(index);
  }
  return packet;
}

}  // namespace lonems::net::packets::wvs_context

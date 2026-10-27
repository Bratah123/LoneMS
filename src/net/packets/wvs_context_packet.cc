#include "net/packets/wvs_context_packet.h"

#include <cstdint>

#include "game/character/character_records.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnEventNameTag 0x168BDA0
OutPacket EventNameTag(const game::character::CharacterRecords& records) {
  OutPacket packet(opcode::Server::kEventNameTag);
  for (uint8_t category = 0;
       category < game::character::kEventNameTagCategoryCount; ++category) {
    game::character::GetEventNameTag(records, category).Encode(packet);
  }
  return packet;
}

// CWvsContext::OnPacket 0x16C6B90 case 240 calls SetExclRequestSent(0).
OutPacket SetExclRequestSent() {
  return OutPacket(opcode::Server::kSetExclRequestSent);
}

}  // namespace lonems::net::packets::wvs_context

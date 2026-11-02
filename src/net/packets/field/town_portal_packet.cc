#include "net/packets/field/town_portal_packet.h"

#include <cstdint>

#include "game/field/pool/town_portal_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::town_portal {

OutPacket TownPortalCreated(const game::field::TownPortal& portal,
                            const game::field::TownPortalState state) {
  OutPacket packet(opcode::Server::kTownPortalCreated);
  packet.Encode1(static_cast<uint8_t>(state));
  packet.Encode4(portal.owner_id);
  packet.Encode4(static_cast<uint32_t>(portal.skill_id));
  packet.Encode2(static_cast<uint16_t>(portal.x));
  packet.Encode2(static_cast<uint16_t>(portal.y));
  return packet;
}

OutPacket TownPortalRemoved(const uint32_t owner_id,
                            const game::field::TownPortalRemoveType remove) {
  OutPacket packet(opcode::Server::kTownPortalRemoved);
  packet.Encode1(static_cast<uint8_t>(remove));
  packet.Encode4(owner_id);
  return packet;
}

}  // namespace lonems::net::packets::town_portal

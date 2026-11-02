#include "net/packets/wvs_context/town_portal_packet.h"

#include "net/opcodes.h"
#include "net/packet.h"
#include "world/party/party.h"

namespace lonems::net::packets::wvs_context {

OutPacket TownPortal(const world::party::TownPortal& portal) {
  OutPacket packet(opcode::Server::kTownPortal);
  if (portal.town_id == world::party::kNoFieldId ||
      portal.field_id == world::party::kNoFieldId) {
    packet.Encode4(portal.town_id);
    packet.Encode4(portal.field_id);
    return packet;
  }
  portal.Encode(packet);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context

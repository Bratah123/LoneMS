#include "net/packets/wvs_context/event_list_packet.h"

#include <cstdint>

#include "game/event/event_list.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket RequestEventList(const game::event::EventList& list,
                           const int32_t today) {
  OutPacket packet(opcode::Server::kRequestEventList);
  list.Encode(packet, today);
  return packet;
}

// The bool lands in CWvsContext+0x74A8, which IsInvisibleEvent 0xEDD2D0 reads
OutPacket UpdateUiEventListInfo(const game::event::EventList& list,
                                const int32_t today) {
  OutPacket packet(opcode::Server::kUpdateUIEventListInfo);
  packet.Encode2(list.ListedCount(today));
  for (const game::event::EventInfo& info : list.events) {
    if (info.IsListed(today)) {
      const bool invisible = !info.IsStarted(today);
      packet.Encode2(info.event_id);
      packet.Encode1(invisible ? 1 : 0);
    }
  }
  return packet;
}

}  // namespace lonems::net::packets::wvs_context

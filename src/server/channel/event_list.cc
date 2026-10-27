#include "server/channel/event_list.h"

#include <cstddef>
#include <cstdint>
#include <limits>

#include "game/event/event_list.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/event_list_packet.h"
#include "server/event_list_config.h"

namespace lonems::server {

namespace {

constexpr bool HasUniqueEventIds() {
  for (size_t i = 0; i < kEventInfos.size(); ++i) {
    for (size_t j = i + 1; j < kEventInfos.size(); ++j) {
      if (kEventInfos[i].event_id == kEventInfos[j].event_id) {
        return false;
      }
    }
  }
  return true;
}

static_assert(HasUniqueEventIds());
static_assert(kEventInfos.size() <= std::numeric_limits<uint16_t>::max());

}  // namespace

void SendEventList(net::ClientSocket& socket, const int64_t now_unix_millis) {
  const int32_t today = game::event::EventDate(now_unix_millis);
  socket.SendPacket(
      net::packets::wvs_context::RequestEventList(kEventList, today));
  socket.SendPacket(
      net::packets::wvs_context::UpdateUiEventListInfo(kEventList, today));
}

}  // namespace lonems::server

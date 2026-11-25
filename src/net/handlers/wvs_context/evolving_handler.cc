
#include <cstdint>
#include <utility>

#include "game/character/character_data.h"
#include "game/evolving/evolving_entry.h"
#include "game/evolving/evolving_system.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/evolving_packet.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_evolving.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {
namespace {

// CWvsContext::OnEvolvingResult 0x1706A30 answers the ESREQ inventory modes
enum class EvolvingRequestMode : uint8_t {
  kInvenChangeSlotPos = 0,
  kInvenSort = 1,
  kThrowCore = 2,
  kTryEnter = 3,
  kPartyTryEnter = 4,
  kCancelEnter = 5,
};

game::evolving::CoreSlot DecodeCoreSlot(net::InPacket& packet) {
  return {.type = static_cast<game::evolving::SlotType>(packet.Decode1()),
          .pos = packet.Decode1()};
}

bool WholeEvolvingRequest(const net::InPacket& packet) {
  return !packet.failed() && packet.remaining() == 0;
}

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kEvolvingRequest) {
  namespace wire = net::packets::evolving;
  const auto mode = static_cast<EvolvingRequestMode>(packet.Decode1());
  if (packet.failed()) {
    return;
  }
  switch (mode) {
    case EvolvingRequestMode::kInvenChangeSlotPos: {
      std::ignore = packet.Decode4();
      const auto src = DecodeCoreSlot(packet);
      const auto dst = DecodeCoreSlot(packet);
      if (WholeEvolvingRequest(packet)) {
        client.evolving().MoveCore(src, dst);
      } else {
        client.socket().SendPacket(
            wire::ChangeSlotPositionResult(false, src, dst));
      }
      return;
    }
    case EvolvingRequestMode::kInvenSort:
      std::ignore = packet.Decode4();
      if (WholeEvolvingRequest(packet)) {
        client.evolving().SortCores();
      } else {
        client.socket().SendPacket(
            wire::InvenSortResult(client.character_data().records().cores));
      }
      return;
    case EvolvingRequestMode::kThrowCore: {
      std::ignore = packet.Decode4();
      const auto src = DecodeCoreSlot(packet);
      const uint32_t count = packet.Decode4();
      client.evolving().ThrowCore(src,
                                  WholeEvolvingRequest(packet) ? count : 0);
      return;
    }
    case EvolvingRequestMode::kTryEnter:
    case EvolvingRequestMode::kPartyTryEnter: {
      const uint32_t id = packet.Decode4();
      std::ignore = packet.Decode4();
      std::ignore = packet.Decode1();
      if (WholeEvolvingRequest(packet)) {
        server.evolving_entry().TryEnter(
            client, id, mode == EvolvingRequestMode::kPartyTryEnter);
      } else {
        client.socket().SendPacket(
            wire::EntryMessage(wire::MessageCode::kEnterFailUnknown, true));
      }
      return;
    }
    case EvolvingRequestMode::kCancelEnter:
      if (WholeEvolvingRequest(packet)) {
        server.evolving_entry().Cancel(client);
      }
      return;
  }
  util::LogWarn("[Evolving] {} unknown CP 422 mode {}", client.character_id(),
                std::to_underlying(mode));
}

}  // namespace lonems::server

#include <chrono>
#include <cstdint>
#include <string_view>

#include "game/familiar/familiar.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/companion/user_familiars.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::SendFamiliarBoosterPackRequest 0x1676B69
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kFamiliarBoosterPackRequest) {
  client.familiars().RevealBoosterPack();
}

// CWvsContext::SendFamiliarRegisterRequest 0x168F6C0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarRegisterRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    util::LogDebug("[Familiar] {} CP 239 truncated", client.character_id());
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  client.familiars().OnFamiliarRegisterRequest(
      position, item_id, std::chrono::steady_clock::now());
}

// CWvsContext::SendFamiliarSummonRequest 0x16AC610, exclusive for both modes
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarSummonRequest) {
  client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  game::familiar::FamiliarSummonRequest request;
  if (!request.Decode(packet)) {
    return;
  }
  client.familiars().OnFamiliarSummonRequest(request,
                                             std::chrono::steady_clock::now());
}

// SendFamiliarRenameRequest 0x168FBA0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarRenameRequest) {
  const uint32_t familiar_id = packet.Decode4();
  const std::string_view name = packet.DecodeStr();
  if (packet.failed()) {
    return;
  }
  client.familiars().OnFamiliarRenameRequest(familiar_id, name,
                                             std::chrono::steady_clock::now());
}

}  // namespace lonems::server

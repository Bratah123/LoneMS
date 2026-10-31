#include <chrono>
#include <cstdint>
#include <string_view>

#include "game/familiar/familiar.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::SendFamiliarRegisterRequest 0x168F6C0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarRegisterRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    util::LogDebug("[Familiar] {} CP 239 truncated", client.character_id());
    client.ApplyInventoryChange({}, true);
    return;
  }
  client.OnFamiliarRegisterRequest(position, item_id,
                                   std::chrono::steady_clock::now());
}

// CWvsContext::SendFamiliarSummonRequest 0x16AC610, exclusive for both modes
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarSummonRequest) {
  client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  game::familiar::FamiliarSummonRequest request;
  if (!request.Decode(packet)) {
    return;
  }
  client.OnFamiliarSummonRequest(request, std::chrono::steady_clock::now());
}

// SendFamiliarRenameRequest 0x168FBA0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarRenameRequest) {
  const uint32_t familiar_id = packet.Decode4();
  const std::string_view name = packet.DecodeStr();
  if (packet.failed()) {
    return;
  }
  client.OnFamiliarRenameRequest(familiar_id, name,
                                 std::chrono::steady_clock::now());
}

// CWvsContext::SendFamiliarBoosterPackRequest 0x16769E0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserConsumeCashItemUseRequest) {
  util::LogDebug("[Familiar] {} CP 172 refused: no cash item use",
                 client.character_id());
  client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
}

}  // namespace lonems::server

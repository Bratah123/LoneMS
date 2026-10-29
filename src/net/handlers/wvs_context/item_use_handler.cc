#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::SendStatChangeItemUseRequest 0x16ADC50: u16 position, u32 item
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserStatChangeItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  client.OnStatChangeItemUseRequest(packet.failed() ? int16_t{0} : position,
                                    item_id, std::chrono::steady_clock::now());
}

// CWvsContext::SendStatChangeItemCancelRequest 0x16A38E0: u32 reason -item id
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserStatChangeItemCancelRequest) {
  const auto reason = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || reason >= 0 ||
      reason == std::numeric_limits<int32_t>::min()) {
    util::LogDebug("[Item] {} CP 161 reason {} refused", client.character_id(),
                   reason);
    return;
  }
  client.CancelItemBuff(-reason);
}

// CWvsContext::SendScriptRunItemRequest 0x16AEBD0: u16 position, u32 item, u32
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserScriptItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const uint32_t unknown_script_run_arg = packet.Decode4();
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 166 truncated", client.character_id());
    client.ApplyInventoryChange({}, true);
    return;
  }
  if (const std::optional<std::string_view> refused = client.CheckScriptItemUse(
          position, item_id, std::chrono::steady_clock::now())) {
    util::LogDebug("[Item] {} CP 166 item {} at {} refused: {}",
                   client.character_id(), item_id, position, *refused);
    client.ApplyInventoryChange({}, true);
    return;
  }
  client.ApplyInventoryChange({}, true);
  if (!RunItemScript(server, client, position, item_id)) {
    util::LogDebug("[Item] {} CP 166 item {} ({}) started no script",
                   client.character_id(), item_id, unknown_script_run_arg);
  }
}

}  // namespace lonems::server

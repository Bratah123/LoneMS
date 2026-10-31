#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

#include "game/constants/map_transfer_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// RunMapTransferItem 0x16B4596: an empty target name is never sent
std::optional<int32_t> FindUserField(const ChannelServer& server,
                                     const std::string_view name) {
  const user::User* target = server.FindUserByName(name);
  if (target == nullptr || target->field() == nullptr ||
      target->field()->instance() != nullptr) {
    return std::nullopt;
  }
  return target->field()->field_id();
}

}  // namespace

// CWvsContext::SendConsumeCashItemUseRequest 0x16B4700 case 95, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserConsumeCashItemUseRequest) {
  client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (item_id != game::constants::kHyperTeleportRockItemId) {
    util::LogDebug("[Item] {} CP 172 item {} refused: no cash item use",
                   client.character_id(), item_id);
    return;
  }
  const bool world_map = packet.Decode1() != 0;
  const bool by_name = packet.Decode1() != 0;
  std::optional<int32_t> target_field;
  if (by_name) {
    target_field = FindUserField(server, packet.DecodeStr());
  } else {
    target_field = static_cast<int32_t>(packet.Decode4());
  }
  if (packet.failed() || (world_map && by_name)) {
    return;
  }
  const std::optional<int32_t> field = client.OnHyperTeleportRockUse(
      position, target_field, by_name, std::chrono::steady_clock::now());
  if (field) {
    game::field::TransferTarget target;
    target.field_id = *field;
    server.field_manager().TransferUser(client, target,
                                        game::field::FieldClock::now());
  }
}

// CWvsContext::SendMapTransferRequest 0x16DB950
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserMapTransferRequest) {
  const bool add = packet.Decode1() != 0;
  const uint8_t client_type = packet.Decode1();
  const int32_t field_id = add ? 0 : static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  client.OnMapTransferRequest(add, client_type, field_id,
                              std::chrono::steady_clock::now());
}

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

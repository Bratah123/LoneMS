#include <chrono>
#include <cstdint>
#include <optional>

#include "game/constants/item/enchant_constants.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CEquipmentEnchantTab* senders 0x71F410 to 0x71A6C0, not exclusive
LONEMS_PACKET_HANDLER(
    ChannelServer, opcode::Client::kUserEquipmentEnchantWithSingleUIRequest) {
  using game::constants::EquipmentEnchantRequest;
  const auto request = static_cast<EquipmentEnchantRequest>(packet.Decode1());
  const auto now = std::chrono::steady_clock::now();
  switch (request) {
    case EquipmentEnchantRequest::kScrollUpgrade: {
      static_cast<void>(packet.Decode4());
      const auto position = static_cast<int16_t>(packet.Decode2());
      const uint32_t index = packet.Decode4();
      if (packet.failed()) {
        client.RefuseEquipmentEnchant("spell trace", "truncated");
        return;
      }
      client.OnScrollUpgradeRequest(position, index, now);
      return;
    }
    case EquipmentEnchantRequest::kHyperUpgrade: {
      static_cast<void>(packet.Decode4());
      const auto position = static_cast<int16_t>(packet.Decode2());
      std::optional<uint32_t> proof;
      if (packet.Decode1() != 0) {
        proof = packet.Decode4();
      }
      static_cast<void>(packet.Decode4());
      static_cast<void>(packet.Decode4());
      if (packet.failed()) {
        client.RefuseEquipmentEnchant("star force", "truncated");
        return;
      }
      client.OnHyperUpgradeRequest(position, proof, now);
      return;
    }
    case EquipmentEnchantRequest::kTransmission: {
      static_cast<void>(packet.Decode4());
      const auto item_position = static_cast<int16_t>(packet.Decode2());
      const auto trace_position = static_cast<int16_t>(packet.Decode2());
      if (packet.failed()) {
        client.RefuseEquipmentEnchant("transmission", "truncated");
        return;
      }
      client.OnTransmissionRequest(item_position, trace_position, now);
      return;
    }
    case EquipmentEnchantRequest::kScrollUpgradeDisplay: {
      const auto position = static_cast<int32_t>(packet.Decode4());
      if (!packet.failed()) {
        client.OnScrollUpgradeDisplayRequest(position);
      }
      return;
    }
    case EquipmentEnchantRequest::kScrollUpgradeRefresh:
      client.OnScrollUpgradeRefreshRequest();
      return;
    case EquipmentEnchantRequest::kHyperUpgradeDisplay: {
      const auto position = static_cast<int32_t>(packet.Decode4());
      if (packet.failed()) {
        client.RefuseEquipmentEnchant("star force display", "truncated");
        return;
      }
      client.OnHyperUpgradeDisplayRequest(position);
      return;
    }
    case EquipmentEnchantRequest::kMiniGameDisplay:
      client.OnMiniGameDisplayRequest();
      return;
  }
  util::LogDebug("[Item] {} CP 214 sub {} is unknown", client.character_id(),
                 static_cast<int>(request));
}

}  // namespace lonems::server

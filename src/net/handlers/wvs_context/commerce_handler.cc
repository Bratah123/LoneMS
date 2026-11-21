#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/commerce/commerce.h"
#include "game/constants/instance/commerce_constants.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/commerce_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::commerce::CommerciWarpRequest;

// CUICommerce_SendShipmentRequest 0x11C6AE0: u32 item, u32 quantity per row
constexpr size_t kShipmentRowBytes = 8;

void RefuseCommerciShipmentPacket(user::User& user, const net::InPacket& packet,
                                  const std::string_view why) {
  util::LogWarn("[Commerce] {} sent a bad CP 923/1 ({}, {} bytes left)",
                user.character_id(), why, packet.remaining());
  user.socket().SendPacket(
      net::packets::wvs_context::CommerciShipmentRefused());
}

// CUICommerce_SendShipmentRequest 0x11C6AE0
void DecodeCommerciShipment(ChannelServer& server, user::User& user,
                            net::InPacket& packet) {
  game::commerce::ShipmentRequest request;
  request.tutorial = packet.Decode1() != 0;
  request.destination = packet.Decode1();
  const uint32_t rows = packet.Decode4();
  if (packet.failed()) {
    RefuseCommerciShipmentPacket(user, packet, "truncated head");
    return;
  }
  if (rows > game::constants::kMaxShipmentRows ||
      packet.remaining() < rows * kShipmentRowBytes) {
    RefuseCommerciShipmentPacket(user, packet, "bad row count");
    return;
  }
  for (uint32_t i = 0; i < rows; ++i) {
    request.lines[request.line_count++] = {
        .item_id = static_cast<int32_t>(packet.Decode4()),
        .count = static_cast<int32_t>(packet.Decode4())};
  }
  if (packet.failed() || packet.remaining() != 0) {
    RefuseCommerciShipmentPacket(user, packet, "bad tail");
    return;
  }
  game::commerce::OnShipmentRequest(server.field_manager(), user, request);
}

}  // namespace

// CWvsContext::SendVesselUpgradeRequest 0x1676880 and the CUICommerce senders
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kCommerciWarp) {
  const uint8_t mode = packet.Decode1();
  if (packet.failed()) {
    util::LogWarn("[Commerce] {} sent an empty CP 923", client.character_id());
    return;
  }
  switch (static_cast<CommerciWarpRequest>(mode)) {
    case CommerciWarpRequest::kVesselUpgrade:
      if (packet.remaining() != 0) {
        util::LogWarn("[Commerce] {} sent CP 923/0 with {} extra bytes",
                      client.character_id(), packet.remaining());
        client.socket().SendPacket(
            net::packets::wvs_context::CommerciVesselUpgradeResult(nullptr));
        return;
      }
      game::commerce::OnVesselUpgradeRequest(client);
      return;
    case CommerciWarpRequest::kShipment:
      DecodeCommerciShipment(server, client, packet);
      return;
    case CommerciWarpRequest::kLicense: {
      const uint8_t destination = packet.Decode1();
      if (packet.failed() || packet.remaining() != 0) {
        util::LogWarn("[Commerce] {} sent a bad CP 923/4 ({} bytes left)",
                      client.character_id(), packet.remaining());
        client.socket().SendPacket(
            net::packets::wvs_context::CommerciLicenseResult(false,
                                                             destination));
        return;
      }
      game::commerce::OnLicenseRequest(client, destination);
      return;
    }
    case CommerciWarpRequest::kTutorial: {
      const auto quest_id = static_cast<int32_t>(packet.Decode4());
      const auto step = static_cast<int32_t>(packet.Decode4());
      if (packet.failed() || packet.remaining() != 0) {
        break;
      }
      game::commerce::OnTutorialRequest(client, quest_id, step);
      return;
    }
  }
  util::LogWarn("[Commerce] {} sent a bad CP 923 (mode {}, {} bytes left)",
                client.character_id(), mode, packet.remaining());
}

}  // namespace lonems::server

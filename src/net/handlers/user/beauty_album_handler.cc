#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/beauty_album_packet.h"
#include "server/channel/channel_server.h"
#include "user/look/user_look.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using net::packets::user::BeautyAlbumRequestType;
using net::packets::user::BeautyAlbumResult;

// The live client's CP 636 RefreshRequest body is C7 4C BE A0
static_assert(std::to_underlying(BeautyAlbumRequestType::kRefresh) ==
              0xA0BE'4CC7U);

// CUIBeautyAlbum::ChangeLook 0xE08290 sends mask 3: the slot, the form
constexpr uint8_t kBeautyAlbumChangeHasSlot = 0x01;
constexpr uint8_t kBeautyAlbumChangeHasForm = 0x02;
// CUIBeautyAlbum::SaveLook 0xE086D0 sends mask 7: slot, kind, u16 form
constexpr uint8_t kBeautyAlbumSaveHasSlot = 0x01;
constexpr uint8_t kBeautyAlbumSaveHasKind = 0x02;
constexpr uint8_t kBeautyAlbumSaveHasForm = 0x04;
// CUIBeautyAlbum::DeleteLook 0xE08480 sends mask 1: the slot
constexpr uint8_t kBeautyAlbumDeleteHasSlot = 0x01;

std::optional<uint32_t> DecodeBeautyAlbumField4(net::InPacket& packet,
                                                const uint8_t mask,
                                                const uint8_t bit) {
  if ((mask & bit) == 0) {
    return std::nullopt;
  }
  return packet.Decode4();
}

std::optional<uint16_t> DecodeBeautyAlbumField2(net::InPacket& packet,
                                                const uint8_t mask,
                                                const uint8_t bit) {
  if ((mask & bit) == 0) {
    return std::nullopt;
  }
  return packet.Decode2();
}

bool IsWholeBeautyAlbumRequest(const net::InPacket& packet) {
  return !packet.failed() && packet.remaining() == 0;
}

void LogMalformedBeautyAlbumRequest(const user::User& client,
                                    const std::string_view request) {
  util::LogWarn("[BeautyAlbum] {} CP 636 {} malformed", client.character_id(),
                request);
}

void OnBeautyAlbumChange(user::User& client, net::InPacket& packet) {
  const uint8_t mask = packet.Decode1();
  const std::optional<uint32_t> slot =
      DecodeBeautyAlbumField4(packet, mask, kBeautyAlbumChangeHasSlot);
  const std::optional<uint32_t> form =
      DecodeBeautyAlbumField4(packet, mask, kBeautyAlbumChangeHasForm);
  if (!IsWholeBeautyAlbumRequest(packet) || !slot || !form) {
    LogMalformedBeautyAlbumRequest(client, "ChangeRequest");
    client.socket().SendPacket(net::packets::user::BeautyAlbumChangeResponse(
        BeautyAlbumResult::kFailed));
    return;
  }
  client.look().OnBeautyAlbumChangeRequest(static_cast<int32_t>(*slot),
                                           *form != 0);
}

void OnBeautyAlbumSave(user::User& client, net::InPacket& packet) {
  const uint8_t mask = packet.Decode1();
  const std::optional<uint32_t> slot =
      DecodeBeautyAlbumField4(packet, mask, kBeautyAlbumSaveHasSlot);
  const std::optional<uint32_t> kind =
      DecodeBeautyAlbumField4(packet, mask, kBeautyAlbumSaveHasKind);
  const std::optional<uint16_t> form =
      DecodeBeautyAlbumField2(packet, mask, kBeautyAlbumSaveHasForm);
  if (!IsWholeBeautyAlbumRequest(packet) || !slot || !kind || !form) {
    LogMalformedBeautyAlbumRequest(client, "SaveRequest");
    client.socket().SendPacket(net::packets::user::BeautyAlbumSaveFailed());
    return;
  }
  client.look().OnBeautyAlbumSaveRequest(
      static_cast<int32_t>(*slot), static_cast<int32_t>(*kind), *form != 0);
}

void OnBeautyAlbumDelete(user::User& client, net::InPacket& packet) {
  const uint8_t mask = packet.Decode1();
  const std::optional<uint32_t> slot =
      DecodeBeautyAlbumField4(packet, mask, kBeautyAlbumDeleteHasSlot);
  if (!IsWholeBeautyAlbumRequest(packet) || !slot) {
    LogMalformedBeautyAlbumRequest(client, "DeleteRequest");
    client.socket().SendPacket(net::packets::user::BeautyAlbumSaveFailed());
    return;
  }
  client.look().OnBeautyAlbumDeleteRequest(static_cast<int32_t>(*slot));
}

}  // namespace

// BeautyAlbum_Send*Request 0xE06310..0xE08600: u32 type id, then its body
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kBeautyAlbumRequest) {
  const auto type = static_cast<BeautyAlbumRequestType>(packet.Decode4());
  if (packet.failed()) {
    LogMalformedBeautyAlbumRequest(client, "type id");
    return;
  }
  switch (type) {
    case BeautyAlbumRequestType::kRefresh:
      if (packet.remaining() != 0) {
        LogMalformedBeautyAlbumRequest(client, "RefreshRequest");
      }
      client.look().OnBeautyAlbumRefreshRequest();
      return;
    case BeautyAlbumRequestType::kChange:
      OnBeautyAlbumChange(client, packet);
      return;
    case BeautyAlbumRequestType::kSave:
      OnBeautyAlbumSave(client, packet);
      return;
    case BeautyAlbumRequestType::kDelete:
      OnBeautyAlbumDelete(client, packet);
      return;
  }
  util::LogWarn("[BeautyAlbum] {} CP 636 unknown type id {:08X}",
                client.character_id(), std::to_underlying(type));
}

}  // namespace lonems::server

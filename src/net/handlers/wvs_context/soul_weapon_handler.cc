#include <chrono>
#include <cstdint>

#include "game/item/item_upgrade.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// A page no collection has, so a truncated CP 221 is refused
constexpr int32_t kTruncatedSoulCollectionPage = -1;

// u32 update time, u16 use slot, u16 equip position, u8 bEnchantSkill
game::item::UpgradeItemUseRequest DecodeItemSkillUpgradeRequest(
    net::InPacket& packet) {
  static_cast<void>(packet.Decode4());
  game::item::UpgradeItemUseRequest request;
  request.scroll_position = static_cast<int16_t>(packet.Decode2());
  request.equip_position = static_cast<int16_t>(packet.Decode2());
  request.enchant_dlg = packet.Decode1() != 0;
  return request;
}

}  // namespace

// CWvsContext::SendItemSkillSocketUpgradeItemUseRequest 0x1678CA0, exclusive
LONEMS_PACKET_HANDLER(
    ChannelServer, opcode::Client::kUserItemSkillSocketUpgradeItemUseRequest) {
  game::item::UpgradeItemUseRequest request =
      DecodeItemSkillUpgradeRequest(packet);
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 211 truncated", client.character_id());
    request = {};
  }
  client.item_upgrade().OnItemSkillSocketUpgradeItemUseRequest(
      request, std::chrono::steady_clock::now());
}

// CWvsContext::SendItemSkillOptionUpgradeItemUseRequest 0x1678DA0, exclusive
LONEMS_PACKET_HANDLER(
    ChannelServer, opcode::Client::kUserItemSkillOptionUpgradeItemUseRequest) {
  game::item::UpgradeItemUseRequest request =
      DecodeItemSkillUpgradeRequest(packet);
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 212 truncated", client.character_id());
    request = {};
  }
  client.item_upgrade().OnItemSkillOptionUpgradeItemUseRequest(
      request, std::chrono::steady_clock::now());
}

// CWvsContext::SendWeaponTempItemOptionRequest 0x1678BF0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserWeaponTempItemOptionRequest) {
  static_cast<void>(packet.Decode4());
  const bool on = packet.Decode1() != 0;
  if (packet.failed()) {
    util::LogDebug("[Soul] {} CP 210 truncated", client.character_id());
  }
  client.item_upgrade().OnWeaponTempItemOptionRequest(
      on && !packet.failed(), std::chrono::steady_clock::now());
}

// CWvsContext::SendSoulEffectStateRequest 0x167BA30, exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSoulEffectRequest) {
  const bool on = packet.Decode1() != 0;
  if (packet.failed()) {
    util::LogDebug("[Soul] {} CP 477 truncated", client.character_id());
    client.item_upgrade().OnSoulEffectRequest(
        client.remote_state().soul_effect,
        std::chrono::steady_clock::time_point{});
    return;
  }
  client.item_upgrade().OnSoulEffectRequest(on,
                                            std::chrono::steady_clock::now());
}

// CUISoulCollection::PutItem 0x126E490, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserChangeSoulCollectionRequest) {
  const auto page = static_cast<int32_t>(packet.Decode4());
  const auto position = static_cast<int32_t>(packet.Decode4());
  const auto serial = static_cast<int64_t>(packet.Decode8());
  if (packet.failed()) {
    util::LogDebug("[Soul] {} CP 220 truncated", client.character_id());
    client.item_upgrade().OnChangeSoulCollectionRequest(
        page, 0, 0, std::chrono::steady_clock::now());
    return;
  }
  client.item_upgrade().OnChangeSoulCollectionRequest(
      page, position, serial, std::chrono::steady_clock::now());
}

// CUISoulCollection::OnButtonClicked 0x126D340 button 1003, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserSelectSoulSkillUpRequest) {
  const auto page = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    util::LogDebug("[Soul] {} CP 221 truncated", client.character_id());
  }
  client.item_upgrade().OnSelectSoulSkillUpRequest(
      packet.failed() ? kTruncatedSoulCollectionPage : page,
      std::chrono::steady_clock::now());
}

}  // namespace lonems::server

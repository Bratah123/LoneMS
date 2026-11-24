#include <chrono>
#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CWvsContext::OnReturnEffectConfirm 0x1694990 sends the modal result
enum class ReturnEffectChoice : uint8_t { kKeep, kRestore };

// u32 tick, u16 item slot, u16 equip position. Zeros when truncated
struct ItemOnEquipRequest {
  int16_t item_position = 0;
  int16_t equip_position = 0;
};

ItemOnEquipRequest DecodeItemOnEquip(net::InPacket& packet) {
  static_cast<void>(packet.Decode4());
  ItemOnEquipRequest request;
  request.item_position = static_cast<int16_t>(packet.Decode2());
  request.equip_position = static_cast<int16_t>(packet.Decode2());
  return packet.failed() ? ItemOnEquipRequest{} : request;
}

}  // namespace

// CUIAdditionalSlotExtend::SendItemUsePacket 0xDB33B0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserAdditionalSlotExtendItemUseRequest) {
  const ItemOnEquipRequest request = DecodeItemOnEquip(packet);
  client.item_upgrade().OnItemSlotExtendItemUseRequest(
      request.item_position, request.equip_position, true,
      std::chrono::steady_clock::now());
}

// EquipHelper::UnReleaseEquipItem 0x716E30, a Use stamp, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserItemSlotExtendItemUseRequest) {
  const ItemOnEquipRequest request = DecodeItemOnEquip(packet);
  client.item_upgrade().OnItemSlotExtendItemUseRequest(
      request.item_position, request.equip_position, false,
      std::chrono::steady_clock::now());
}

// EquipHelper::UnReleaseEquipItem 0x716E30, a Use tab cube, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserFreeMiracleCubeItemUseRequest) {
  const ItemOnEquipRequest request = DecodeItemOnEquip(packet);
  client.item_upgrade().OnFreeCubeItemUseRequest(
      request.item_position, request.equip_position,
      std::chrono::steady_clock::now());
}

// CWvsContext::SendItemReleaseRequest 0x1678890, exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserItemReleaseRequest) {
  const ItemOnEquipRequest request = DecodeItemOnEquip(packet);
  client.item_upgrade().OnItemReleaseRequest(request.item_position,
                                             request.equip_position,
                                             std::chrono::steady_clock::now());
}

// OnWhiteAddtionalCubeResult 0x16AA340 and OnMemorialCubeResult 0x16A9E50
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserMemorialCubeOptionRequest) {
  static_cast<void>(packet.Decode4());
  const uint16_t choice = packet.Decode2();
  const uint64_t token = packet.Decode8();
  if (packet.failed()) {
    util::LogDebug("[Item] {} CP 218 truncated", client.character_id());
    return;
  }
  client.item_upgrade().OnMemorialCubeOptionRequest(choice, token);
}

LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserReturnEffectResponse) {
  static_cast<void>(packet.Decode4());
  const auto choice = static_cast<ReturnEffectChoice>(packet.Decode1());
  if (!packet.failed() && (choice == ReturnEffectChoice::kKeep ||
                           choice == ReturnEffectChoice::kRestore)) {
    client.item_upgrade().OnReturnEffectResponse(choice ==
                                                 ReturnEffectChoice::kRestore);
  }
}

}  // namespace lonems::server

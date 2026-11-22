#include "net/packets/gachapon_renewal/gachapon_renewal_packet.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/gachapon/gachapon.h"
#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::gachapon_renewal {

namespace {

using game::gachapon::GachaponOpenMode;
using game::gachapon::GachaponResultCode;

// CUIGachaponRenewal_SelectTab 0xF84DA0: mode 0 index into the built tabs
constexpr uint8_t kFirstOwnedTabIndex = 0;

// CUIGachaponRenewal_OnPacket 0xF89190 result 0 and each history entry
void EncodePrize(OutPacket& packet, const game::item::ItemSlot& prize) {
  packet.Encode4(static_cast<uint32_t>(game::item::Base(prize).item_id));
  packet.Encode2(static_cast<uint16_t>(game::item::SlotNumber(prize)));
  game::item::Encode(packet, prize);
}

OutPacket GachaponResult(const GachaponResultCode code) {
  OutPacket packet(opcode::Server::kGachaponResult);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

}  // namespace

// CUIGachaponRenewal_Decode 0xF87230
OutPacket GachaponOpen(const std::optional<game::gachapon::GachaponTab> tab,
                       const game::gachapon::GachaponInfo& info,
                       const game::gachapon::GachaponHistory& history) {
  OutPacket packet(opcode::Server::kGachaponOpen);
  packet.Encode1(std::to_underlying(tab ? GachaponOpenMode::kSingleTab
                                        : GachaponOpenMode::kOwnedTickets));
  packet.Encode1(tab ? std::to_underlying(*tab) : kFirstOwnedTabIndex);
  packet.Encode1(static_cast<uint8_t>(info.notices().size()));
  for (const std::string& notice : info.notices()) {
    packet.EncodeStr(notice);
  }
  packet.Encode2(static_cast<uint16_t>(history.prizes().size()));
  for (const game::item::ItemSlot& prize : history.prizes()) {
    EncodePrize(packet, prize);
  }
  packet.Encode1(static_cast<uint8_t>(info.featured().size()));
  for (const game::gachapon::GachaponFeatured& featured : info.featured()) {
    packet.Encode1(std::to_underlying(featured.tab));
    packet.Encode4(static_cast<uint32_t>(featured.item_id));
  }
  return packet;
}

OutPacket GachaponResultSuccess(const game::item::ItemSlot& prize) {
  OutPacket packet = GachaponResult(GachaponResultCode::kSuccess);
  EncodePrize(packet, prize);
  return packet;
}

OutPacket GachaponResultClose() {
  return GachaponResult(GachaponResultCode::kClose);
}

OutPacket GachaponResultMessage(const std::string_view message) {
  OutPacket packet = GachaponResult(GachaponResultCode::kMessage);
  packet.EncodeStr(message);
  return packet;
}

}  // namespace lonems::net::packets::gachapon_renewal

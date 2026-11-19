#ifndef LONEMS_NET_PACKETS_GACHAPON_RENEWAL_GACHAPON_RENEWAL_PACKET_H_
#define LONEMS_NET_PACKETS_GACHAPON_RENEWAL_GACHAPON_RENEWAL_PACKET_H_

#include <optional>
#include <string_view>

#include "game/gachapon/gachapon.h"
#include "game/item/item_slot.h"
#include "net/packet.h"

namespace lonems::net::packets::gachapon_renewal {

// No tab lets the client build the tabs from its held tickets
[[nodiscard]] OutPacket GachaponOpen(
    std::optional<game::gachapon::GachaponTab> tab,
    const game::gachapon::GachaponInfo& info,
    const game::gachapon::GachaponHistory& history);

[[nodiscard]] OutPacket GachaponResultSuccess(
    const game::item::ItemSlot& prize);

[[nodiscard]] OutPacket GachaponResultClose();

[[nodiscard]] OutPacket GachaponResultMessage(std::string_view message);

}  // namespace lonems::net::packets::gachapon_renewal

#endif  // LONEMS_NET_PACKETS_GACHAPON_RENEWAL_GACHAPON_RENEWAL_PACKET_H_

#ifndef LONEMS_NET_PACKETS_GOLD_HAMMER_GOLD_HAMMER_PACKET_H_
#define LONEMS_NET_PACKETS_GOLD_HAMMER_GOLD_HAMMER_PACKET_H_

#include <cstdint>

#include "game/constants/item/enchant_constants.h"
#include "net/packet.h"

namespace lonems::net::packets::gold_hammer {

// CUIGoldHammer::OnItemUpgradeResult 0xF93780: LP 1196 mode 0 or 1, the roll
[[nodiscard]] OutPacket GoldHammerRolled(bool success);

// LP 1196 mode 2: the final text after CP 848
[[nodiscard]] OutPacket GoldHammerDone(bool success);

// LP 1196 mode 3: a refusal that closes the window
[[nodiscard]] OutPacket GoldHammerError(game::constants::HammerRefusal reason);

// CUIViciousHammer::OnItemUpgradeResult 0xF94850: LP 1233 mode 162, the roll
[[nodiscard]] OutPacket ViciousHammerRolled(bool success);

// LP 1233 mode 163: the final text after CP 849
[[nodiscard]] OutPacket ViciousHammerDone(bool success);

// LP 1233 mode 164
[[nodiscard]] OutPacket ViciousHammerError(
    game::constants::HammerRefusal reason);

}  // namespace lonems::net::packets::gold_hammer

#endif  // LONEMS_NET_PACKETS_GOLD_HAMMER_GOLD_HAMMER_PACKET_H_

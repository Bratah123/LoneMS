#ifndef LONEMS_NET_PACKETS_FOX_MAN_FOX_MAN_PACKET_H_
#define LONEMS_NET_PACKETS_FOX_MAN_FOX_MAN_PACKET_H_

#include <cstdint>
#include <span>

#include "game/companion/companion.h"
#include "net/packet.h"

namespace lonems::net::packets::fox_man {

// What CFoxMan::OnCreated 0x8B6F60 (LP 507) reads besides the position
struct FoxManLook {
  uint16_t type = 0;
  // 1 maps the action sets to 4212102x (get_foxman_upgraded_action_set_skill)
  bool upgraded = false;
  // The fan Haku holds, 0 for none (SetBodyPartEffect 0x8B5860)
  int32_t fan_item_id = 0;
};

[[nodiscard]] OutPacket FoxManEnterField(
    uint32_t character_id, const game::companion::Companion& fox_man,
    const FoxManLook& look);
// CFoxMan::OnMove 0x8B0320 (LP 508): the path as the client sent it
[[nodiscard]] OutPacket FoxManMove(uint32_t character_id,
                                   std::span<const uint8_t> raw_path);
// CFoxMan::OnExclResult 0x8B0340 (LP 509): clears the CP 521 pending flag
[[nodiscard]] OutPacket FoxManExclResult(uint32_t character_id);
// CFoxMan::OnShowChangeEffect 0x8B4EB0 (LP 510): the transformation flash
[[nodiscard]] OutPacket FoxManShowChangeEffect(uint32_t character_id);
// CFoxMan::OnModified 0x8B68F0 (LP 511). Only the owner reads the last u8
[[nodiscard]] OutPacket FoxManModified(uint32_t character_id,
                                       int32_t fan_item_id, bool for_owner);
// CUser::OnFoxManPacket 0x141C7A0 case 512
[[nodiscard]] OutPacket FoxManLeaveField(uint32_t character_id);

}  // namespace lonems::net::packets::fox_man

#endif  // LONEMS_NET_PACKETS_FOX_MAN_FOX_MAN_PACKET_H_

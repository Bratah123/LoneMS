#ifndef LONEMS_NET_PACKETS_FIELD_COOK_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_COOK_PACKET_H_

#include <cstdint>
#include <span>

#include "net/packet.h"

namespace lonems::net::packets::field {

// CField_Cook::OnUIRecipeSummon 0x7DE220 -> SetRecipes 0xE39510
[[nodiscard]] OutPacket CookSetRecipes(std::span<const int32_t> mob_ids);

}  // namespace lonems::net::packets::field

#endif  // LONEMS_NET_PACKETS_FIELD_COOK_PACKET_H_

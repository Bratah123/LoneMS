#ifndef LONEMS_NET_PACKETS_USER_NEBULITE_PACKET_H_
#define LONEMS_NET_PACKETS_USER_NEBULITE_PACKET_H_

#include <cstdint>
#include <string_view>

#include "game/constants/item/nebulite_constants.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

// LP 458, CUser::OnShowNebuliteEffect 0x145F9F0. Does not clear the lock
[[nodiscard]] OutPacket UserShowNebuliteEffect(uint32_t character_id,
                                               bool success,
                                               std::string_view chat_line);

// LP 459, CUserLocal::OnNebuliteFusionResult 0x14B5750 clears the lock
[[nodiscard]] OutPacket UserNebuliteFusionResult(uint32_t character_id,
                                                 bool success, int32_t item_id);

// LP 460, CUser::OnShowFusionEffect 0x1412D30
[[nodiscard]] OutPacket UserShowFusionEffect(uint32_t character_id);

// LP 1223 to CUISocketCreator::OnSocketAddResult 0xDC23A0 or Zero UI 0xE996E0
[[nodiscard]] OutPacket SocketAddResult(
    game::constants::SocketAddResult result);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_NEBULITE_PACKET_H_

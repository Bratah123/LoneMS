#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_BOHAB_MANAGER_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_BOHAB_MANAGER_PACKET_H_

#include "game/character/character_data.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// LP 351, CWvsContext::OnBohabManagerCharacterDataResult 0x16D8400: the aura
[[nodiscard]] OutPacket BohabManagerCharacterDataResult(
    const game::character::CharacterData& character);
// The same with success 0: the client only clears its exclusive request
[[nodiscard]] OutPacket BohabManagerCharacterDataFailed();

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_BOHAB_MANAGER_PACKET_H_

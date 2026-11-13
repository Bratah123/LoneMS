#ifndef LONEMS_NET_PACKETS_FIELD_RUNE_STONE_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_RUNE_STONE_PACKET_H_

#include <cstdint>
#include <span>

#include "game/rune_stone/rune_stone.h"
#include "net/packet.h"

namespace lonems::net::packets::rune_stone {

// LP 976, CRuneStoneMgrForClient::OnRuneStoneClearAndAllRegister 0xC3B5C0
[[nodiscard]] OutPacket RuneStoneClearAndAllRegister(
    std::span<const game::rune_stone::RuneStone> stones);
// LP 977, CRuneStoneMgrForClient::OnRuneStoneDisappear 0xC39BA0
[[nodiscard]] OutPacket RuneStoneDisappear(int32_t index,
                                           uint32_t character_id);
// LP 978, CRuneStoneMgrForClient::OnRuneStoneAppear 0xC3B730
[[nodiscard]] OutPacket RuneStoneAppear(
    int32_t index, const game::rune_stone::RuneStone& stone);

}  // namespace lonems::net::packets::rune_stone

#endif  // LONEMS_NET_PACKETS_FIELD_RUNE_STONE_PACKET_H_

#ifndef LONEMS_NET_PACKETS_USER_LEVEL_UP_PRESENT_PACKET_H_
#define LONEMS_NET_PACKETS_USER_LEVEL_UP_PRESENT_PACKET_H_

#include "game/character/character_records.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

// LP 726, CUserLocal::OnLevelUpPresentGiftResult 0x14B5450: the step's gift
[[nodiscard]] OutPacket LevelUpPresentGiftResult(
    const game::character::LevelUpPresentCoin& coin,
    const game::character::LevelUpPresentGift& gift);
// LP 727, CUserLocal::OnLevelUpPresentReset 0x14892D0: the CP 924 refusal
[[nodiscard]] OutPacket LevelUpPresentReset();
// LP 728, CUserLocal::OnLevelUpPresentCoinUpdate 0x14B55D0: a step's coins
[[nodiscard]] OutPacket LevelUpPresentCoinUpdate(
    const game::character::LevelUpPresentCoin& coin);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_LEVEL_UP_PRESENT_PACKET_H_

#ifndef LONEMS_NET_PACKETS_USER_ZERO_PACKET_H_
#define LONEMS_NET_PACKETS_USER_ZERO_PACKET_H_

#include <cstdint>

#include "game/character/avatar_look.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

// LP 565, CUserRemote::OnZeroTag 0x15693D0: the new main's AvatarLook
[[nodiscard]] OutPacket ZeroTag(uint32_t character_id,
                                const game::character::AvatarLook& look);
// LP 567, CUserRemote::OnZeroLastAssistState 0x1567A90: the sub's state 1 -> 2
[[nodiscard]] OutPacket ZeroLastAssistState(uint32_t character_id);
// LP 683, CUserLocal::OnZeroCombatRecovery 0x15391B0: 101110205's TF gain
[[nodiscard]] OutPacket ZeroCombatRecovery(uint8_t skill_level, int32_t amount);
// LP 688, CUserLocal::OnZeroLevelUpAlram 0x149CCF0: a beginner skill unlocked
[[nodiscard]] OutPacket ZeroLevelUpAlram(int32_t req_level, int32_t skill_id);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_ZERO_PACKET_H_

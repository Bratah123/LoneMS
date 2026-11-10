#ifndef LONEMS_NET_PACKETS_USER_SOUL_WEAPON_PACKET_H_
#define LONEMS_NET_PACKETS_USER_SOUL_WEAPON_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::user {

// LP 447, CUser::ShowItemSkillSocketUpgradeEffect 0x145E2E0. Keeps the lock
[[nodiscard]] OutPacket UserShowItemSkillSocketUpgradeEffect(
    uint32_t character_id, bool success);

// LP 448, CUser::ShowItemSkillOptionUpgradeEffect 0x145E570. Keeps the lock
[[nodiscard]] OutPacket UserShowItemSkillOptionUpgradeEffect(
    uint32_t character_id, bool success, bool destroyed);

// LP 480, CUser::OnSoulEffect 0x1413220 clears the requester's lock
[[nodiscard]] OutPacket UserSoulEffect(uint32_t character_id, bool on);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_SOUL_WEAPON_PACKET_H_

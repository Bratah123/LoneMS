#ifndef LONEMS_NET_PACKETS_USER_USER_REMOTE_PACKET_H_
#define LONEMS_NET_PACKETS_USER_USER_REMOTE_PACKET_H_

#include <cstdint>

#include "game/combat/combat.h"
#include "net/packet.h"

namespace lonems::net::packets::user_remote {

// The attacker as CUserRemote::OnAttack 0x1577640 shows it
struct RemoteAttacker {
  uint32_t character_id = 0;
  uint8_t level = 0;
  int32_t bullet_item_id = 0;
};

// CUserRemote::OnAttack 0x1577640: LP 531 / 532 / 533 by attack type
[[nodiscard]] OutPacket UserAttack(const RemoteAttacker& attacker,
                                   const game::combat::AttackRequest& request);

// CUserRemote::OnHit 0x1578FA0
[[nodiscard]] OutPacket UserHit(uint32_t character_id,
                                const game::combat::HitRequest& hit,
                                int32_t damage);

// CUserRemote::OnSkillPrepare 0x1569740
[[nodiscard]] OutPacket UserSkillPrepare(
    uint32_t character_id, const game::combat::SkillPrepareRequest& request);

// CUserRemote::OnSkillCancel sub_1569C20: u32 skill id
[[nodiscard]] OutPacket UserSkillCancel(uint32_t character_id,
                                        int32_t skill_id);

}  // namespace lonems::net::packets::user_remote

#endif  // LONEMS_NET_PACKETS_USER_USER_REMOTE_PACKET_H_

#ifndef LONEMS_NET_PACKETS_SUMMONED_SUMMONED_PACKET_H_
#define LONEMS_NET_PACKETS_SUMMONED_SUMMONED_PACKET_H_

#include <cstdint>
#include <span>

#include "game/character/character_data.h"
#include "game/summoned/summoned.h"
#include "net/packet.h"

namespace lonems::net::packets::summoned {

// LP 747, CSummonedPool::OnCreated 0xD67910. An avatar summon wears owner
[[nodiscard]] OutPacket SummonedEnterField(
    const game::summoned::Summoned& summoned,
    const game::character::CharacterData& owner,
    game::summoned::SummonedEnterType enter);
// LP 748, CSummoned::OnRemoved 0xD61C20
[[nodiscard]] OutPacket SummonedLeaveField(
    const game::summoned::Summoned& summoned,
    game::summoned::SummonedLeaveType leave);
// LP 749, CUser::OnSummonedMove 0x1416DF0: the owner's CP 502 path
[[nodiscard]] OutPacket SummonedMove(const game::summoned::Summoned& summoned,
                                     std::span<const uint8_t> raw_path);
// LP 750, CSummoned::OnAttack 0xD511F0, with the accepted targets only
[[nodiscard]] OutPacket SummonedAttack(
    const game::summoned::Summoned& summoned, uint8_t owner_level,
    const game::summoned::SummonedAttackRequest& accepted);
// LP 753, CSummoned::OnSkill 0xD51F60
[[nodiscard]] OutPacket SummonedSkill(const game::summoned::Summoned& summoned,
                                      uint8_t action);
// LP 758, CSummoned::OnActionChange 0xD51FF0
[[nodiscard]] OutPacket SummonedActionChange(
    const game::summoned::Summoned& summoned, bool left, uint8_t action);
// LP 760, CSummoned::OnHit 0xD520C0
[[nodiscard]] OutPacket SummonedHit(
    const game::summoned::Summoned& summoned,
    const game::summoned::SummonedHitRequest& hit);
// LP 691, CUserLocal::OnForceSummonedRemove 0x1493A80: no leave animation
[[nodiscard]] OutPacket ForceSummonedRemove(
    const game::summoned::Summoned& summoned);
// LP 755, CSummoned::OnUpdateHPTag 0xD4E680: a 3 s bar of 100 * hp / max
[[nodiscard]] OutPacket SummonedHPTagUpdate(
    const game::summoned::Summoned& summoned);
// LP 756, CSummoned::OnAttackDone 0xD47380: stuck follows the mob, else Miss
[[nodiscard]] OutPacket SummonedAttackDone(
    const game::summoned::Summoned& summoned, bool stuck, uint32_t mob_id);
// LP 759, CSummonedPool::OnAssistAttackRequest 0xD664F0, to the owner only
[[nodiscard]] OutPacket SummonedAssistAttackRequest(
    const game::summoned::Summoned& summoned);

}  // namespace lonems::net::packets::summoned

#endif  // LONEMS_NET_PACKETS_SUMMONED_SUMMONED_PACKET_H_

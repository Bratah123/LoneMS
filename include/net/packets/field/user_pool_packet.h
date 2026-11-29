#ifndef LONEMS_NET_PACKETS_FIELD_USER_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_USER_POOL_PACKET_H_

#include <cstdint>
#include <span>

#include "net/packet.h"
#include "user/user_fwd.h"

namespace lonems::net::packets::user_pool {

// CUserPool::OnUserEnterField 0x155F9A0 -> CUserRemote::Init 0x1571810
[[nodiscard]] OutPacket UserEnterField(const ::lonems::user::User& user);

// CUserPool::OnUserLeaveField 0x155DDD0
[[nodiscard]] OutPacket UserLeaveField(uint32_t character_id);

// CUserRemote::OnMove 0x1557FD0: the character id, then the move path
[[nodiscard]] OutPacket UserMove(uint32_t character_id,
                                 std::span<const uint8_t> move_path);

// CUserRemote::OnReceiveHP 0x1567CD0: a party member's HP bar
[[nodiscard]] OutPacket UserReceiveHP(const ::lonems::user::User& user);

// CUserPool::OnUserRemotePacket -> CUser::OnEmotion 0x1419950
[[nodiscard]] OutPacket UserEmotion(uint32_t character_id, int32_t emotion,
                                    int32_t duration, bool by_item_option);

// CUserPool::OnUserCommonPacket -> CUser::OnSitResult 0x1411120
[[nodiscard]] OutPacket UserSitResult(uint32_t character_id,
                                      int16_t field_seat_id);

// CUserPool::OnUserCommonPacket -> CUser::OnADBoard 0x1433F50, owner too
[[nodiscard]] OutPacket UserADBoard(const ::lonems::user::User& user);

// CUserRemote::OnSetActivePortableChair 0x1572C40: chair id and message
[[nodiscard]] OutPacket UserSetActivePortableChair(
    const ::lonems::user::User& user);

// CUserPool::OnUserCommonPacket 0x155CF40 -> CUser::OnSetDamageSkin 0x1559230
[[nodiscard]] OutPacket UserSetDamageSkin(const ::lonems::user::User& user);

// CUserRemote::OnSetActiveEffectItem 0x1559310: u32 item id
[[nodiscard]] OutPacket UserSetActiveEffectItem(
    const ::lonems::user::User& user);

// CUserRemote::OnSetActiveNickItem 0x1559350: the QR 7290 nick item
[[nodiscard]] OutPacket UserSetActiveNickItem(const ::lonems::user::User& user);

// CUserRemote::OnSetDefaultWingItem 0x1559370: u32 item, the job's wing
[[nodiscard]] OutPacket UserSetDefaultWingItem(
    const ::lonems::user::User& user);

// CUserRemote::OnSetKaiserTransformItem 0x1559390: u32 item, u8 kind
[[nodiscard]] OutPacket UserSetKaiserTransformItem(
    const ::lonems::user::User& user, int32_t item_id, uint8_t kind);
// CUserRemote::OnKaiserColorOrMorphChange 0x15713F0: the dragon hues
[[nodiscard]] OutPacket UserKaiserColorOrMorphChange(
    const ::lonems::user::User& user);

// CUserRemote::OnSetCustomizeEffect 0x1572D30: QR 7292 item and effect
[[nodiscard]] OutPacket UserSetCustomizeEffect(
    const ::lonems::user::User& user);
// LP 549: a changed look (skin, face, hair, job) for the other users
[[nodiscard]] OutPacket UserAvatarModified(const ::lonems::user::User& user);

[[nodiscard]] OutPacket UserTossedByMobSkill(uint32_t character_id,
                                              uint32_t mob_object_id,
                                              int32_t param, int32_t vy);

}  // namespace lonems::net::packets::user_pool

#endif  // LONEMS_NET_PACKETS_FIELD_USER_POOL_PACKET_H_

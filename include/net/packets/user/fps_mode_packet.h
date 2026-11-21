#ifndef LONEMS_NET_PACKETS_USER_FPS_MODE_PACKET_H_
#define LONEMS_NET_PACKETS_USER_FPS_MODE_PACKET_H_

#include <cstdint>

#include "game/field/fps_mode/fps_mode.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

// CUserLocal::OnCreateGun 0x14A2830: the MGGun LP 673 fills
[[nodiscard]] OutPacket UserCreateGun();
// CUserLocal::OnSetGun 0x1498CC0 -> MGGunSpec::Decode 0xA8E7F0
[[nodiscard]] OutPacket UserSetGun(const game::field::GunSpec& gun);
// The bullets left, which also redraws the CUIGun
[[nodiscard]] OutPacket UserSetAmmo(int32_t ammo);
// CUserLocal::OnClearGun 0x1491660
[[nodiscard]] OutPacket UserClearGun();
// CUserLocal::OnResultShootAttackInFPSMode 0x1498E30: 1 takes one bullet
[[nodiscard]] OutPacket ResultShootAttackInFpsMode(bool accepted);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_FPS_MODE_PACKET_H_

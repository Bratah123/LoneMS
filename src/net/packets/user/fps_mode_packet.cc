#include "net/packets/user/fps_mode_packet.h"

#include <cstdint>

#include "game/field/fps_mode/fps_mode.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

OutPacket UserCreateGun() { return OutPacket(opcode::Server::kUserCreateGun); }

OutPacket UserSetGun(const game::field::GunSpec& gun) {
  OutPacket packet(opcode::Server::kUserSetGun);
  packet.EncodeStr(gun.name);
  packet.EncodeStr(gun.camera_move_info);
  packet.Encode4(static_cast<uint32_t>(gun.mob_count));
  packet.Encode4(static_cast<uint32_t>(gun.shoot_delay_ms));
  packet.Encode4(static_cast<uint32_t>(gun.rect.left));
  packet.Encode4(static_cast<uint32_t>(gun.rect.top));
  packet.Encode4(static_cast<uint32_t>(gun.rect.right));
  packet.Encode4(static_cast<uint32_t>(gun.rect.bottom));
  return packet;
}

OutPacket UserSetAmmo(const int32_t ammo) {
  OutPacket packet(opcode::Server::kUserSetAmmo);
  packet.Encode4(static_cast<uint32_t>(ammo));
  return packet;
}

OutPacket UserClearGun() { return OutPacket(opcode::Server::kUserClearGun); }

OutPacket ResultShootAttackInFpsMode(const bool accepted) {
  OutPacket packet(opcode::Server::kResultShootAttackInFpsMode);
  packet.Encode1(accepted ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::user

#include "net/packets/field/side_scroll_fly_shooting_packet.h"

#include <cstddef>
#include <cstdint>

#include "game/field/side_scroll_fly_shooting/side_scroll_fly_shooting.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

namespace {

constexpr uint32_t kSsfShootingUnreadGameInitValue = 0;
constexpr uint32_t kSsfShootingUnreadReadyValue = 0;

}

OutPacket SsfShootingGameInit(const int32_t max_hearts) {
  OutPacket packet(opcode::Server::kSSFSGameInit);
  packet.Encode4(static_cast<uint32_t>(max_hearts));
  packet.Encode4(kSsfShootingUnreadGameInitValue);
  return packet;
}

OutPacket SsfShootingStageReady(const int32_t stage_index, const bool boss) {
  OutPacket packet(opcode::Server::kSSFSReady);
  packet.Encode4(static_cast<uint32_t>(stage_index));
  packet.Encode4(kSsfShootingUnreadReadyValue);
  packet.Encode4(kSsfShootingUnreadReadyValue);
  packet.Encode1(boss ? 1 : 0);
  return packet;
}

OutPacket SsfShootingStageClear() {
  return OutPacket(opcode::Server::kSSFSClear);
}

OutPacket SsfShootingStageFail() { return OutPacket(opcode::Server::kSSFSFail); }

OutPacket SsfShootingUserInfoPacket(const SsfShootingUserInfo& info) {
  OutPacket packet(opcode::Server::kSSFSUserInfo);
  packet.Encode4(info.character_id);
  packet.Encode4(static_cast<uint32_t>(info.hearts));
  packet.Encode4(static_cast<uint32_t>(info.level));
  packet.Encode4(static_cast<uint32_t>(info.charges.size()));
  for (size_t battery = 0; battery < info.charges.size(); ++battery) {
    packet.Encode4(static_cast<uint32_t>(battery));
    packet.Encode4(static_cast<uint32_t>(info.charges[battery]));
  }
  packet.Encode4(static_cast<uint32_t>(info.ready_battery));
  return packet;
}

OutPacket SsfShootingUserLethalAttack(const uint32_t character_id,
                                      const int32_t skill_id) {
  OutPacket packet(opcode::Server::kSSFSLethalAttack);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  return packet;
}

}

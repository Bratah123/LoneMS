#include "net/packets/wvs_context/invasion_support_packet.h"

#include <cstdint>
#include <string_view>
#include <utility>

#include "net/opcodes.h"

namespace lonems::net::packets::invasion {
namespace {

// OnInvasionSupportAttackResult 0x900100 decodes this many WorldBossAttack
constexpr uint32_t kNoSupportNotices = 0;

}  // namespace

OutPacket InvasionSupportState(const SupportState state, const int64_t boss_hp,
                               const int32_t boss_type,
                               const std::string_view boss_key) {
  OutPacket packet(opcode::Server::kInvasionSupportState);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(state)));
  packet.Encode8(static_cast<uint64_t>(boss_hp));
  packet.Encode4(static_cast<uint32_t>(boss_type));
  packet.EncodeStr(boss_key);
  return packet;
}

OutPacket InvasionSupportAttackResult(const int64_t boss_hp,
                                      const int32_t boss_type) {
  OutPacket packet(opcode::Server::kInvasionSupportAttackResult);
  packet.Encode8(static_cast<uint64_t>(boss_hp));
  packet.Encode4(static_cast<uint32_t>(boss_type));
  packet.Encode4(kNoSupportNotices);
  return packet;
}

OutPacket InvasionSupportSettingRefresh() {
  return OutPacket(opcode::Server::kInvasionSupportSettingRefresh);
}

OutPacket InvasionElapsedTime(const int32_t remaining_ms) {
  OutPacket packet(opcode::Server::kInvasionElapsedTime);
  packet.Encode4(static_cast<uint32_t>(remaining_ms));
  return packet;
}

OutPacket InvasionSystemMessage(const SystemMsg mode, const int64_t file_time) {
  OutPacket packet(opcode::Server::kInvasionSystemMsg);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(mode)));
  packet.Encode8(static_cast<uint64_t>(file_time));
  return packet;
}

}  // namespace lonems::net::packets::invasion

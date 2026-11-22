#include "net/packets/user/making_skill_packet.h"

#include <cstdint>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::making_skill {

OutPacket UserMakingSkillResult(const MakingSkillResult& result) {
  OutPacket packet(opcode::Server::kUserMakingSkillResult);
  packet.Encode4(result.character_id);
  packet.Encode4(static_cast<uint32_t>(result.recipe_id));
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(result.result)));
  if (IsSuccessMakingResult(result.result)) {
    packet.Encode4(static_cast<uint32_t>(result.item_id));
    packet.Encode4(static_cast<uint32_t>(result.count));
  }
  packet.Encode4(static_cast<uint32_t>(result.inc_proficiency));
  return packet;
}

OutPacket UserMakingMeisterSkillEff(const uint32_t character_id, const bool on,
                                    const int32_t meister_skill_id) {
  OutPacket packet(opcode::Server::kUserMakingMeisterSkillEff);
  packet.Encode4(character_id);
  packet.Encode1(on ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(meister_skill_id));
  return packet;
}

OutPacket MirrorStudyUiOpen(const int32_t skill_id, const int32_t grade,
                            const int32_t inc_mastery, const bool level_up) {
  OutPacket packet(opcode::Server::kMirrorStudyUIOpen);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(grade));
  packet.Encode4(static_cast<uint32_t>(inc_mastery));
  packet.Encode1(level_up ? 1 : 0);
  return packet;
}

OutPacket CoolTimeSet(const int32_t key, const int64_t over_unix_millis) {
  OutPacket packet(opcode::Server::kCoolTimeSet);
  packet.Encode4(static_cast<uint32_t>(key));
  packet.Encode8(
      static_cast<uint64_t>(util::UnixMillisToFileTime(over_unix_millis)));
  return packet;
}

}  // namespace lonems::net::packets::making_skill

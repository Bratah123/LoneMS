#include <cstdint>

#include "game/skill/heroes/phantom/steal.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CUserLocal::OnRequestTargetStealSkillList 0x15330B0: u32 target
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestStealSkillList) {
  const uint32_t target_id = packet.Decode4();
  if (packet.failed()) {
    client.socket().SendPacket(
        net::packets::wvs_context::ResultStealSkillListRefused(
            0, game::skill::StealSkillListResult::kNoTarget));
    return;
  }
  game::skill::OnRequestStealSkillList(client, target_id);
}

// CUserLocal::OnRequestStealSkillMemory 0x1532F10: u32 skill, target, u8
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestStealSkillMemory) {
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  const uint32_t target_id = packet.Decode4();
  const bool remove = packet.Decode1() != 0;
  if (packet.failed()) {
    client.socket().SendPacket(
        net::packets::wvs_context::ChangeStealMemoryRefused(
            game::skill::ChangeStealMemoryType::kFailed));
    return;
  }
  game::skill::OnRequestStealSkillMemory(client, skill_id, target_id, remove);
}

// CUserLocal::OnRequestSetStealSkillSlot 0x1538BA0: u32 memory, u32 stolen
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestSetStealSkillSlot) {
  const auto memory_skill_id = static_cast<int32_t>(packet.Decode4());
  const auto stolen_skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    client.socket().SendPacket(
        net::packets::wvs_context::ResultSetStealSkill(memory_skill_id, 0));
    return;
  }
  game::skill::OnRequestSetStealSkillSlot(client, memory_skill_id,
                                          stolen_skill_id);
}

}  // namespace lonems::server

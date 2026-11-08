#include <chrono>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/field/field.h"
#include "game/field/move_path.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CVecCtrlSkillPet::EndUpdateActive 0x160BB10: u32 key, u8 field key, path
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSkillPetMove) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t key = packet.Decode4();
  const uint8_t field_key = packet.Decode1();
  const std::span<const uint8_t> raw_path = packet.unread();
  game::field::MovePath path;
  path.Decode(packet, true);
  if (packet.failed()) {
    return;
  }
  field->OnSkillPetMove(client, key, field_key, raw_path, path);
}

// CSkillPet::DoAction 0x60AEA0: u32 key, u32 tick, u8 type, u8 action, chat
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSkillPetAction) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t key = packet.Decode4();
  static_cast<void>(packet.Decode4());
  const uint8_t type = packet.Decode1();
  const uint8_t action = packet.Decode1();
  const std::string_view chat = packet.DecodeStr();
  if (packet.failed()) {
    util::LogDebug("[SkillPet] {} CP 496 truncated", client.character_id());
    return;
  }
  field->OnSkillPetAction(client, key, type, action, chat,
                          std::chrono::steady_clock::now());
}

// CSkillPet::OnOwnerMessageStateSet 0x60BEC0: u32 key, u8 state
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSkillPetState) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t key = packet.Decode4();
  const uint8_t state = packet.Decode1();
  if (packet.failed()) {
    util::LogDebug("[SkillPet] {} CP 497 truncated", client.character_id());
    return;
  }
  field->OnSkillPetState(client, key, state);
}

}  // namespace lonems::server

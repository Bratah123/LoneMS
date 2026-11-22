#include <cstdint>
#include <optional>
#include <span>

#include "game/field/field.h"
#include "game/field/move_path.h"
#include "game/skill/skill_event.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/companion/user_companion.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CVecCtrlFoxMan::EndUpdateActive 0x15FE940: the whole body is the path
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFoxManMove) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const std::span<const uint8_t> raw_path = packet.unread();
  game::field::MovePath path;
  path.Decode(packet, true);
  if (packet.failed()) {
    return;
  }
  field->OnFoxManMove(client, raw_path, path);
}

// CFoxMan::TryDoingActionSet 0x8B5DC0 sets the FoxMan's own pending flag
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kFoxManActionSetUseRequest) {
  game::skill::SkillEventData::FoxManActionSet request;
  request.update_time = packet.Decode4();
  request.action_set = packet.Decode4();
  request.upgraded = packet.Decode1();
  request.skill_level = packet.Decode1();
  if (packet.failed()) {
    util::LogWarn("[Kanna] {} CP 521 malformed", client.character_id());
    client.companion().OnFoxManActionSetUseRequest(std::nullopt);
    return;
  }
  client.companion().OnFoxManActionSetUseRequest(request);
}

}  // namespace lonems::server

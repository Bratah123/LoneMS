#include <cstdint>
#include <utility>

#include "game/skill/skill_event.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUserLocal::RequestIncCombo 0x149ADB0: u8 kind, u32 skill. No answer refuses
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRequestIncCombo) {
  const uint8_t kind = packet.Decode1();
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  using game::skill::ComboRequestKind;
  if (kind != std::to_underlying(ComboRequestKind::kHit) &&
      kind != std::to_underlying(ComboRequestKind::kBossReverseTick)) {
    util::LogWarn("[Combo] {} sent CP 382 with unknown kind {}",
                  client.character_id(), kind);
    return;
  }
  client.skills().OnComboRequest(static_cast<ComboRequestKind>(kind), skill_id);
}

// CUserLocal::RequestDecCombo 0x1491ED0 encodes nothing
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRequestDecCombo) {
  client.skills().OnComboRequest(game::skill::ComboRequestKind::kDecay, 0);
}

// CUserLocal::HandleLButtonDblClk 0x1509CE0 on the tutor, which needs no answer
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kTalkToTutor) {
  util::LogDebug("[Tutor] {} double clicked the tutor", client.character_id());
}

}  // namespace lonems::server

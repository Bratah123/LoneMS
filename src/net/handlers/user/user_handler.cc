#include <cstdint>
#include <span>

#include "game/field/field.h"
#include "game/field/move_path.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUserLocal::SendMoveRequest, KMST CP 174 layout. Not live verified
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserMove) {
  game::field::Field* field = client.field();
  if (field == nullptr ||
      client.follow().phase == game::field::FollowPhase::kPassenger) {
    return;
  }
  const uint8_t field_key = packet.Decode1();
  [[maybe_unused]] const uint32_t field_crc = packet.Decode4();
  [[maybe_unused]] const uint32_t update_time = packet.Decode4();
  [[maybe_unused]] const uint8_t forced_flush = packet.Decode1();
  const std::span<const uint8_t> raw_path = packet.unread();
  game::field::MovePath path;
  path.Decode(packet, true);
  if (packet.failed() || packet.remaining() != 0 ||
      field_key != client.field_key()) {
    return;
  }
  field->OnUserMove(client, raw_path, path);
  client.skills().OnMovePathRelayed(path);
}

// CStage::OnSetField 0xCF7E87 sends it empty for a Demon Avenger
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRequestSetHpBaseDamage) {
  if (packet.remaining() != 0) {
    util::LogWarn("[User] {} sent CP 385 with {} bytes", client.character_id(),
                  packet.remaining());
    return;
  }
  client.stat().OnRequestSetHpBaseDamage();
}

}  // namespace lonems::server

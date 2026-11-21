#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/field/field.h"
#include "game/field/fps_mode/fps_mode.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/fps_mode_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::field::FpsShot;
using game::field::FpsShotHit;

void RefuseFpsShot(const user::User& user, const std::string_view reason) {
  util::LogWarn("[Fps] {} CP 312 refused: {}", user.character_id(), reason);
  user.socket().SendPacket(
      net::packets::user::ResultShootAttackInFpsMode(false));
}

[[nodiscard]] bool DecodeFpsShot(net::InPacket& packet, FpsShot& shot) {
  shot.update_time = packet.Decode4();
  shot.cursor_x = static_cast<int16_t>(packet.Decode2());
  shot.cursor_y = static_cast<int16_t>(packet.Decode2());
  const uint32_t count = packet.Decode4();
  if (packet.failed() ||
      count > static_cast<uint32_t>(game::field::kMaxFpsShotMobs) ||
      count > packet.remaining() / game::field::kFpsShotHitBytes) {
    return false;
  }
  for (uint32_t index = 0; index < count; ++index) {
    FpsShotHit& hit = shot.hit[index];
    hit.mob_id = packet.Decode4();
    hit.crc = packet.Decode4();
    hit.left = packet.Decode1();
    hit.action = packet.Decode1();
    hit.frame = packet.Decode1();
    hit.x = static_cast<int16_t>(packet.Decode2());
    hit.y = static_cast<int16_t>(packet.Decode2());
    hit.prev_x = static_cast<int16_t>(packet.Decode2());
    hit.prev_y = static_cast<int16_t>(packet.Decode2());
  }
  shot.hit_count = static_cast<uint8_t>(count);
  return !packet.failed() && packet.remaining() == 0;
}

}  // namespace

// CUserLocal::DoShootInFPSMode 0x14AB3C0, exclusive: LP 677 on every path
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserShootAttackInFPS) {
  FpsShot shot;
  if (!DecodeFpsShot(packet, shot)) {
    RefuseFpsShot(client, "malformed");
    return;
  }
  game::field::Field* field = client.field();
  game::field::FpsModeState* fps =
      field != nullptr ? field->fps_mode() : nullptr;
  if (fps == nullptr) {
    RefuseFpsShot(client, "not in a shooting field");
    return;
  }
  fps->OnShootAttack(*field, client, shot, std::chrono::steady_clock::now());
}

// CField_FPSMode::OnKey 0x7F1740: ESC and yes to the forfeit prompt
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFPSModeExitRequest) {
  if (packet.remaining() != 0) {
    util::LogWarn("[Fps] {} CP 717 malformed", client.character_id());
    return;
  }
  game::field::Field* field = client.field();
  game::field::FpsModeState* fps =
      field != nullptr ? field->fps_mode() : nullptr;
  if (fps == nullptr) {
    util::LogWarn("[Fps] {} CP 717 outside a shooting field",
                  client.character_id());
    return;
  }
  fps->OnExitRequest(*field, client);
}

}  // namespace lonems::server

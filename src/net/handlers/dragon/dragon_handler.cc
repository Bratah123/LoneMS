#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/job/evan_constants.h"
#include "game/field/field.h"
#include "game/field/move_path.h"
#include "game/skill/heroes/evan/evan.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/companion/user_companion.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CVecCtrlDragon::EndUpdateActive 0x15FC680: the whole body is the path
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kDragonMove) {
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
  field->OnDragonMove(client, raw_path, path);
}

// DoActiveSkill_Glide sends a start and vehicle, ResetEvanDragonGlide an end
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kDragonGlide) {
  using game::constants::DragonGlideMode;
  if (client.field() == nullptr) {
    return;
  }
  const uint32_t mode_value = packet.Decode4();
  const bool start = mode_value == std::to_underlying(DragonGlideMode::kStart);
  if (!start && mode_value != std::to_underlying(DragonGlideMode::kEnd)) {
    util::LogDebug("[Dragon] {} glide mode {} dropped", client.character_id(),
                   mode_value);
    return;
  }
  const int32_t vehicle_id = start ? static_cast<int32_t>(packet.Decode4()) : 0;
  if (packet.failed()) {
    return;
  }
  const auto mode = static_cast<DragonGlideMode>(mode_value);
  if (const std::optional<std::string_view> refused =
          game::skill::CheckDragonGlide(client, mode, vehicle_id)) {
    util::LogWarn("[Dragon] {} glide mode {} vehicle {} refused: {}",
                  client.character_id(), mode_value, vehicle_id, *refused);
    return;
  }
  client.companion().OnDragonGlide(mode, vehicle_id);
}

}  // namespace lonems::server

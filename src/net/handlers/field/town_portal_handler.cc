#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/pool/town_portal_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CTownPortalPool 0xD95F10 / CField::TryEnterTownPortal 0x7900E0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kEnterTownPortalRequest) {
  const uint32_t owner_id = packet.Decode4();
  const uint8_t mode = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0 ||
      mode > std::to_underlying(game::field::TownPortalEnterMode::kTownDoor)) {
    util::LogWarn("[{}] {} door request malformed", server.name(),
                  client.character_id());
    client.socket().SendPacket(net::packets::wvs_context::StatChanged(
        client.character_data(), 0,
        net::packets::wvs_context::StatChangedExtra{
            .excl_request_sent = true,
            .secondary_stat_changed_point = std::nullopt,
            .battle_recovery_info = std::nullopt}));
    return;
  }
  const user::User* owner =
      owner_id == client.character_id() ? &client : server.FindUser(owner_id);
  const std::optional<game::field::TownPortalRecord> owner_portal =
      owner != nullptr ? owner->skills().town_portal() : std::nullopt;
  const std::optional<game::field::TransferTarget> target =
      client.skills().OnEnterTownPortalRequest(
          owner_id, static_cast<game::field::TownPortalEnterMode>(mode),
          owner_portal);
  if (target &&
      server.field_manager().TransferUser(client, *target,
                                          std::chrono::steady_clock::now()) &&
      owner_portal) {
    client.skills().ShowSkillMoveEffect(owner_portal->portal.skill_id);
  }
}

}  // namespace lonems::server

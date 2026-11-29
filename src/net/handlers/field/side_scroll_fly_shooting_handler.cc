#include <chrono>
#include <cstdint>
#include <string_view>

#include "game/field/field.h"
#include "game/field/side_scroll_fly_shooting/side_scroll_fly_shooting.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rate_limit.h"

namespace lonems::server {

namespace {

constexpr std::chrono::seconds kSsfsRefusalLogInterval{1};

[[nodiscard]] game::field::SideScrollFlyShooting* FindShootingOf(
    const user::User& user, const std::string_view packet_name) {
  game::field::Field* field = user.field();
  game::field::SideScrollFlyShooting* shooting =
      field != nullptr ? field->side_scroll_fly_shooting() : nullptr;
  thread_local util::CharacterLogThrottle throttle{kSsfsRefusalLogInterval};
  if (shooting == nullptr &&
      throttle.Allow(user.character_id(), std::chrono::steady_clock::now())) {
    util::LogWarn("[Ssfs] {} {} outside a side-scroll shooting field",
                  user.character_id(), packet_name);
  }
  return shooting;
}

}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSSFSHitUser) {
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Ssfs] {} CP 793 malformed", client.character_id());
    return;
  }
  if (game::field::SideScrollFlyShooting* shooting =
          FindShootingOf(client, "CP 793")) {
    shooting->OnHitUser(*client.field(), client,
                        std::chrono::steady_clock::now());
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSSFSLethalAttack) {
  const auto ready_battery = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Ssfs] {} CP 794 malformed", client.character_id());
    return;
  }
  if (game::field::SideScrollFlyShooting* shooting =
          FindShootingOf(client, "CP 794")) {
    shooting->OnLethalAttack(*client.field(), client, ready_battery,
                             std::chrono::steady_clock::now());
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kSSFSExit) {
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Ssfs] {} CP 795 malformed", client.character_id());
    return;
  }
  if (game::field::SideScrollFlyShooting* shooting =
          FindShootingOf(client, "CP 795")) {
    shooting->OnExit(*client.field(), client);
  }
}

}

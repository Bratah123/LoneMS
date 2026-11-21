#include <chrono>
#include <cstdint>

#include "game/constants/instance/the_seed_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/instance_lives.h"
#include "game/field/the_seed/the_seed.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUIUserTimerMan::TimerInfoRequest 0x13EB030: u32 timer type, not exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserTimerReq) {
  const uint32_t timer_type = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[TheSeed] {} CP 572 malformed", client.character_id());
    return;
  }
  if (timer_type != game::constants::kUserTimerTypeTheSeed) {
    util::LogWarn("[TheSeed] {} CP 572 with timer type {}",
                  client.character_id(), timer_type);
    return;
  }
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::field::SendTheSeedTimer(client, std::chrono::steady_clock::now());
  const game::field::FieldInstance* instance = field->instance();
  const game::field::InstanceLives* lives =
      instance != nullptr ? instance->lives() : nullptr;
  if (lives != nullptr && game::field::IsTheSeedBossField(field->field_id()) &&
      lives->IsLivesField(field->field_id())) {
    lives->SendDisplay(client);
  }
}

}  // namespace lonems::server

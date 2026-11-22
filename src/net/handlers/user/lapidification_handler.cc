#include <cstdint>
#include <span>
#include <utility>

#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

constexpr uint32_t kLapidificationEscapeAnswer = 0;
constexpr uint32_t kLapidificationLastPhaseAnswer = 4;

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserUpdateLapidification) {
  using game::stat::CharacterTemporaryStat;
  const uint32_t answer = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[User] {} CP 295 malformed", client.character_id());
    return;
  }
  const game::stat::TemporaryStatEntry* held =
      client.buffs().temporary_stats().Get(
          CharacterTemporaryStat::kLapidification);
  if (client.field() == nullptr ||
      !client.buffs().lapidification().has_value() || held == nullptr ||
      held->expire <= game::stat::TemporaryStatClock::now()) {
    return;
  }
  if (answer == kLapidificationEscapeAnswer) {
    util::LogDebug("[User] {} broke out of Lapidification",
                   client.character_id());
    client.buffs().ResetTemporaryStatByStat(
        CharacterTemporaryStat::kLapidification);
    return;
  }
  if (answer > kLapidificationLastPhaseAnswer) {
    util::LogDebug("[User] {} CP 295 phase {} refused", client.character_id(),
                   answer);
    return;
  }
  if (std::cmp_less_equal(answer, held->value)) {
    return;
  }
  game::stat::TemporaryStatEntry phase = *held;
  phase.value = static_cast<int32_t>(answer);
  client.buffs().SetTemporaryStat(std::span(&phase, 1));
}

}  // namespace lonems::server

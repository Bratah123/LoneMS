#include <chrono>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "game/character/character_data.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/beast_tamer/beast_tamer_extras.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/beast_tamer_packet.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::server {

namespace {

using net::packets::user::BeastTamerHawkState;

// 112111000's SkillValues: the CP 626 window start and its request count
constexpr size_t kHawkStateWindowValue = 0;
constexpr size_t kHawkStateCountValue = 1;
constexpr int64_t kHawkStateWindow = util::kMillisPerSecond;

// The CP 626 flood cap: kHawkStateRequestsPerSecond in each window
[[nodiscard]] bool TakeHawkStateRequest(user::User& user, const int64_t now) {
  const int32_t fly =
      game::skill::SkillIdValue(game::skill::SkillId::kBeastTamer3Fly);
  const int64_t start =
      user.skills().skill_values().Get(fly, kHawkStateWindowValue);
  int64_t count = user.skills().skill_values().Get(fly, kHawkStateCountValue);
  if (start == 0 || now - start >= kHawkStateWindow) {
    if (!user.skills().SetSkillValue(fly, kHawkStateWindowValue, now)) {
      return false;
    }
    count = 0;
  }
  if (count >= game::constants::kHawkStateRequestsPerSecond) {
    return false;
  }
  return user.skills().SetSkillValue(fly, kHawkStateCountValue, count + 1);
}

}  // namespace

// CWvsContext::SendActiveEffectItemChange 0x16FFBA0: u32 item id
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kBeastTamerTransparentItemToggle) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[BeastTamer] {} CP 925 malformed", client.character_id());
    return;
  }
  if (!game::job::IsBeastTamerJob(
          client.character_data().character_stat().job)) {
    util::LogWarn("[BeastTamer] {} CP 925 from a job with no ears",
                  client.character_id());
    return;
  }
  game::skill::ToggleBeastTamerEarTail(client, item_id,
                                       std::chrono::steady_clock::now());
}

// CBeastTamerHawk::SendStateRequest 0x57EDA0: u8 state, u32 mob id
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kBeastTamerHawkStateRequest) {
  const uint8_t state = packet.Decode1();
  const uint32_t mob_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[BeastTamer] {} CP 626 malformed", client.character_id());
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr || client.dead() ||
      !game::job::IsBeastTamerJob(
          client.character_data().character_stat().job) ||
      game::skill::GetBeastTamerMode(client.buffs().temporary_stats()) !=
          game::skill::BeastTamerMode::kHawk ||
      state < std::to_underlying(BeastTamerHawkState::kDefensiveFormation) ||
      state > std::to_underlying(BeastTamerHawkState::kTornadoFlight)) {
    return;
  }
  const auto hawk = static_cast<BeastTamerHawkState>(state);
  if ((hawk == BeastTamerHawkState::kDefensiveFormation ||
       hawk == BeastTamerHawkState::kBabyBombers) &&
      field->mob_pool().Find(mob_id) == nullptr) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  if (!TakeHawkStateRequest(client, util::SteadyMillis(now)) ||
      !client.combat().TakeRemoteRelay(now,
                                       hawk == BeastTamerHawkState::kReturn)) {
    return;
  }
  field->user_pool().BroadcastCoalesced(
      net::packets::user::UserBeastTamerHawkTarget(client.character_id(), hawk,
                                                   mob_id),
      &client);
}

}  // namespace lonems::server

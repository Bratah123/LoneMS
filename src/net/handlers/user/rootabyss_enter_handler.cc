#include <cstdint>
#include <string_view>

#include "game/character/character_data.h"
#include "game/constants/boss/wait_queue_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::server {

namespace {

constexpr uint16_t kRootabyssEnterQuestRecord = 30029;
constexpr std::string_view kRootabyssEnterQuestStarted = "start";
constexpr std::string_view kRootabyssEnterQuestCleared{};
constexpr uint32_t kRootabyssEnterBlockedFieldLimits =
    0x8 | 0x10 | 0x20 | 0x40 | 0x100 | 0x2000;
constexpr int32_t kRootabyssEventMapContinentDivisor = 100'000'000;
constexpr int32_t kRootabyssEventMapFirstFreeContinent = 5;
constexpr int32_t kRootabyssEventMapLastFreeContinent = 8;
constexpr int32_t kRootabyssEventMapAreaDivisor = 1'000'000;
constexpr int32_t kRootabyssEventMapAreaModulus = 100;
constexpr int32_t kRootabyssEventMapArea = 9;

bool IsRootabyssEnterEventMap(const int32_t field_id) {
  const int32_t continent = field_id / kRootabyssEventMapContinentDivisor;
  if (continent >= kRootabyssEventMapFirstFreeContinent &&
      continent <= kRootabyssEventMapLastFreeContinent) {
    return false;
  }
  return (field_id / kRootabyssEventMapAreaDivisor) %
             kRootabyssEventMapAreaModulus ==
         kRootabyssEventMapArea;
}

bool MayEnterRootabyss(const user::User& user,
                       const game::field::Field& field) {
  const auto field_limit =
      static_cast<uint32_t>(field.field_template().field_limit());
  return !user.dead() && field.instance() == nullptr &&
         field.field_id() != game::constants::kRootAbyssField &&
         (field_limit & kRootabyssEnterBlockedFieldLimits) == 0 &&
         !IsRootabyssEnterEventMap(field.field_id()) &&
         user.character_data().GetQuest(kRootabyssEnterQuestRecord) ==
             kRootabyssEnterQuestStarted;
}

}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRootabyssEnterRequest) {
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[{}] {} Root Abyss shortcut refused: malformed",
                   server.name(), client.character_id());
    return;
  }
  const game::field::Field* field = client.field();
  if (field == nullptr || !MayEnterRootabyss(client, *field)) {
    return;
  }
  client.quests().SetQuestRecord(kRootabyssEnterQuestRecord,
                                 kRootabyssEnterQuestCleared);
  game::field::TransferTarget target;
  target.field_id = game::constants::kRootAbyssField;
  target.portal = game::constants::kWaitQueueSpawnPortal;
  server.field_manager().TransferUser(client, target,
                                      game::field::FieldClock::now());
}

}

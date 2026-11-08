#include <cstdint>
#include <string_view>

#include "game/field/mirror_dungeon/mirror_dungeon.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/time_gate_info.h"

namespace lonems::server {

namespace {

// Npc.wz 2400026 Temporal Gate Entrance speaks the village scripts
constexpr int32_t kTimeGateNpc = 2400026;

}  // namespace

// CUITimeGate::SelectVillage 0x1332A40: str village
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kTimeGateRequest) {
  const std::string_view key = packet.DecodeStr();
  if (packet.failed() || packet.remaining() != 0 ||
      key.size() > game::field::kMaxTimeGateVillageLength) {
    util::LogInfo("[TimeGate] {} sent a malformed CP 446",
                  client.character_id());
    return;
  }
  const wz::TimeGateVillage* village = wz::TimeGateInfo::Get().GetInfo(key);
  if (village == nullptr || village->script.empty()) {
    util::LogInfo("[TimeGate] {} asked for unknown village '{}'",
                  client.character_id(), key);
    return;
  }
  if (!game::field::IsTimeGateVillageEnabled(client, *village)) {
    util::LogInfo("[TimeGate] {} refused '{}': quest {} not in state {}",
                  client.character_id(), key, village->quest_id,
                  village->quest_state);
    return;
  }
  if (!RunNamedNpcScript(server, client, village->script, kTimeGateNpc)) {
    util::LogInfo("[TimeGate] {}: '{}' did not start", client.character_id(),
                  village->script);
  }
}

}  // namespace lonems::server

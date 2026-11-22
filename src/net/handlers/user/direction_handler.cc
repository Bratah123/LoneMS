#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <span>
#include <string_view>

#include "game/constants/script/script_constants.h"
#include "game/field/field.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/in_game_direction_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/direction_state.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::server {

namespace {

// Why a CP 532 started no script. Each one still frees the client's nodes
std::string_view RefuseNode(const user::User& user,
                            const wz::FieldTemplate& data,
                            const uint32_t index) {
  const user::DirectionState& state = user.conversation().direction_state();
  if (!state.in_game_direction) {
    return "the in-game direction mode is off";
  }
  if (index >= wz::kMaxDirectionNodes ||
      data.GetDirectionNode(static_cast<int32_t>(index)) == nullptr) {
    return "the field has no such node";
  }
  if (state.visited_nodes.test(index)) {
    return "the node fired since the last LP 600";
  }
  const wz::DirectionNode& node =
      *data.GetDirectionNode(static_cast<int32_t>(index));
  if (std::abs(user.position().x - node.x) >
          game::constants::kDirectionNodeSlack ||
      std::abs(user.position().y - node.y) >
          game::constants::kDirectionNodeSlack) {
    return "the user stands away from the node";
  }
  return {};
}

}  // namespace

// CInGameDirectionNodeInfo::Update 0x8F9340: u32 node, then none till LP 410
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kDirectionNodeCollision) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t index = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Direction] malformed node collision ({})",
                  client.character_id());
    return;
  }
  user::DirectionState& state = client.conversation().direction_state();
  if (state.pending_node) {
    util::LogWarn("[Direction] node {} while node {} runs ({})", index,
                  state.pending_node->node, client.character_id());
    return;
  }
  const wz::FieldTemplate& data = field->field_template();
  if (const std::string_view refusal = RefuseNode(client, data, index);
      !refusal.empty()) {
    util::LogWarn("[Direction] node {} of field {} refused: {} ({})", index,
                  field->field_id(), refusal, client.character_id());
    client.socket().SendPacket(net::packets::user::InCurNodeEventEnd());
    return;
  }
  state.visited_nodes.set(index);
  const wz::DirectionNode& node =
      *data.GetDirectionNode(static_cast<int32_t>(index));
  const std::span<const std::string_view> events = node.events();
  uint8_t& count = state.node_counts[index];
  const size_t pick = count;
  if (count < std::numeric_limits<uint8_t>::max()) {
    ++count;
  }
  if (events.empty()) {
    client.socket().SendPacket(net::packets::user::InCurNodeEventEnd());
    return;
  }
  const size_t event = std::min(pick, events.size() - 1);
  if (HasOpenConversation(server, client)) {
    util::LogInfo(
        "[Direction] node {} of field {} waits for the open script ({})", index,
        field->field_id(), client.character_id());
    state.pending_node =
        user::PendingDirectionNode{.node = static_cast<uint8_t>(index),
                                   .deferred = user::DeferredDirectionNode{
                                       .event = static_cast<uint8_t>(event),
                                       .field_key = client.field_key()}};
    return;
  }
  RunDirectionNodeScript(server, client, events[event],
                         static_cast<uint8_t>(index));
}

}  // namespace lonems::server

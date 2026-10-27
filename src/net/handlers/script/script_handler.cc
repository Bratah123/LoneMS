#include <cstdint>
#include <expected>
#include <string_view>
#include <utility>

#include "game/field/field.h"
#include "game/npc/npc.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context_packet.h"
#include "script/binding/portal.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "script/script_type.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::server {

// CUserLocal::TalkToNpc 0xB66570: npc object id, then the user's x and y.
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSelectNpc) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t object_id = packet.Decode4();
  [[maybe_unused]] const uint16_t x = packet.Decode2();
  [[maybe_unused]] const uint16_t y = packet.Decode2();
  if (packet.failed() || HasOpenConversation(server, client)) {
    return;
  }
  client.clear_conversation();
  const game::npc::Npc* npc = field->npc_pool().Find(object_id);
  if (npc == nullptr) {
    return;
  }
  StartNpcConversation(server, client, npc->template_id());
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserScriptMessageAnswer) {
  if (!client.conversation()) {
    return;
  }
  const script::ConversationHandle handle = *client.conversation();
  server.field_manager().script_engine().Answer(handle, packet);
  FinishScriptStep(server, client, handle);
}

// CUserLocal::CheckPortal_Collision 0x14D9D40 and HandleUpKeyDown 0x14DA2A0.
// Field key, portal name, then the user's x and y.
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserPortalScriptRequest) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  [[maybe_unused]] const uint8_t field_key = packet.Decode1();
  const std::string_view portal_name = packet.DecodeStr();
  [[maybe_unused]] const uint16_t x = packet.Decode2();
  [[maybe_unused]] const uint16_t y = packet.Decode2();
  if (packet.failed()) {
    return;
  }
  client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  const wz::Portal* portal =
      field->field_template().GetPortalByName(portal_name);
  if (portal == nullptr || portal->script.empty() ||
      HasOpenConversation(server, client)) {
    return;
  }
  client.clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(script::ScriptType::kPortal, portal->script, client);
  start.portal =
      script::Portal{.portal = portal, .field_id = field->field_id()};
  const auto started =
      server.field_manager().script_engine().Start(std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] portal '{}' in field {} has no script, add "
          "scripts/portal/{}.luau ({} {})",
          portal->name, field->field_id(), portal->script,
          client.character_data().character_stat().character_name,
          client.character_id());
    }
    return;
  }
  FinishScriptStep(server, client, *started);
}

}  // namespace lonems::server

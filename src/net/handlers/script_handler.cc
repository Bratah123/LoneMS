#include <chrono>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "game/field/field.h"
#include "game/npc/npc.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "script/script_message.h"
#include "script/script_resolver.h"
#include "script/script_type.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/npc_info.h"

namespace lonems::server {

namespace {

std::string ConversationOwner(const user::User& user) {
  return std::format("{} {}",
                     user.character_data().character_stat().character_name,
                     user.character_id());
}

bool HasOpenConversation(const user::User& user,
                         const script::ScriptEngine& engine) {
  return user.conversation() && engine.IsOpen(*user.conversation());
}

void StartNpcConversation(script::ScriptEngine& engine, user::User& user,
                          const int32_t template_id) {
  const std::vector<std::string> names = script::NpcScriptNames(
      template_id, wz::NpcInfo::Get().GetNpcTemplate(template_id),
      script::ScriptDate(std::chrono::system_clock::now()));
  for (const std::string& name : names) {
    script::ConversationStart start;
    start.type = script::ScriptType::kNpc;
    start.name = name;
    start.npc = script::ScriptSpeaker{.template_id = template_id};
    start.user = &user;
    start.sink = [socket = user.socket().shared_from_this()](
                     const net::OutPacket& packet) {
      socket->SendPacket(packet);
    };
    start.owner = ConversationOwner(user);
    const auto started = engine.Start(std::move(start));
    if (!started && started.error() == script::StartError::kScriptNotFound) {
      continue;
    }
    if (started && engine.IsOpen(*started)) {
      user.set_conversation(*started);
    }
    return;
  }
  util::LogInfo("[Script] npc {} has no script ({})", template_id,
                ConversationOwner(user));
}

}  // namespace

// CUserLocal::TalkToNpc 0xB66570: npc object id, then the user's x and y.
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSelectNpc) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t object_id = packet.Decode4();
  [[maybe_unused]] const uint16_t x = packet.Decode2();
  [[maybe_unused]] const uint16_t y = packet.Decode2();
  if (packet.failed()) {
    return;
  }
  script::ScriptEngine& engine = server.field_manager().script_engine();
  if (HasOpenConversation(client, engine)) {
    return;
  }
  client.clear_conversation();
  const game::npc::Npc* npc = field->npc_pool().Find(object_id);
  if (npc == nullptr) {
    return;
  }
  StartNpcConversation(engine, client, npc->template_id());
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserScriptMessageAnswer) {
  if (!client.conversation()) {
    return;
  }
  script::ScriptEngine& engine = server.field_manager().script_engine();
  engine.Answer(*client.conversation(), packet);
  if (!engine.IsOpen(*client.conversation())) {
    client.clear_conversation();
  }
}

}  // namespace lonems::server

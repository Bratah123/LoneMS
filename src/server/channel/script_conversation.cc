#include "server/channel/script_conversation.h"

#include <chrono>
#include <cstdint>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "script/binding/field.h"
#include "script/binding/quest.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "script/script_message.h"
#include "script/script_resolver.h"
#include "script/script_type.h"
#include "server/channel/channel_server.h"
#include "server/channel/npc_shop.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/npc_info.h"
#include "wz/quest_info.h"

namespace lonems::server {

namespace {

constexpr std::string_view kNpcFallbackScript = "fallback";

std::string ConversationOwner(const user::User& user) {
  return std::format("{} {}",
                     user.character_data().character_stat().character_name,
                     user.character_id());
}

void Warp(ChannelServer& server, user::User& user,
          const script::WarpAction& warp) {
  game::field::TransferTarget target;
  target.field_id = warp.field_id;
  if (const int32_t* sn = std::get_if<int32_t>(&warp.portal)) {
    target.portal = static_cast<uint8_t>(*sn);
  } else if (const std::string* name = std::get_if<std::string>(&warp.portal)) {
    const wz::FieldTemplate* field =
        wz::FieldInfo::Get().GetField(warp.field_id);
    const wz::Portal* portal =
        field != nullptr ? field->GetPortalByName(*name) : nullptr;
    if (portal != nullptr) {
      target.portal = static_cast<uint8_t>(portal->sn);
    } else {
      util::LogWarn("[Script] warp to field {} has no portal '{}' ({})",
                    warp.field_id, *name, ConversationOwner(user));
    }
  }
  server.field_manager().TransferUser(user, target,
                                      game::field::FieldClock::now());
}

std::string_view QuestScriptName(const wz::QuestTemplate& quest,
                                 const QuestScriptPhase phase) {
  return phase == QuestScriptPhase::kStart
             ? quest.start_demand().start_script()
             : quest.complete_demand().end_script();
}

}  // namespace

bool HasOpenConversation(ChannelServer& server, const user::User& user) {
  return user.conversation() &&
         server.field_manager().script_engine().IsOpen(*user.conversation());
}

script::ConversationStart MakeScriptStart(const script::ScriptType type,
                                          const std::string_view name,
                                          user::User& user) {
  script::ConversationStart start;
  start.type = type;
  start.name = std::string(name);
  start.user = &user;
  start.sink = [socket = user.socket().shared_from_this()](
                   const net::OutPacket& packet) {
    socket->SendPacket(packet);
  };
  start.owner = ConversationOwner(user);
  return start;
}

void FinishScriptStep(ChannelServer& server, user::User& user,
                      const script::ConversationHandle handle) {
  script::ScriptEngine& engine = server.field_manager().script_engine();
  if (engine.IsOpen(handle)) {
    user.set_conversation(handle);
  } else {
    user.clear_conversation();
  }
  const std::optional<script::EndAction> action = engine.TakeEndAction(handle);
  if (!action) {
    return;
  }
  if (const auto* warp = std::get_if<script::WarpAction>(&*action)) {
    Warp(server, user, *warp);
  } else if (const auto* shop = std::get_if<script::OpenShopAction>(&*action)) {
    std::ignore =
        OpenNpcShop(server, user, shop->npc_template_id, shop->shop_id);
  } else if (const auto* talk = std::get_if<script::NpcTalkAction>(&*action)) {
    StartNpcConversation(server, user, talk->npc_template_id);
  }
}

void StartNpcConversation(ChannelServer& server, user::User& user,
                          const int32_t template_id) {
  script::ScriptEngine& engine = server.field_manager().script_engine();
  const std::vector<std::string> names = script::NpcScriptNames(
      template_id, wz::NpcInfo::Get().GetNpcTemplate(template_id),
      script::ScriptDate(std::chrono::system_clock::now()));
  for (const std::string& name : names) {
    script::ConversationStart start =
        MakeScriptStart(script::ScriptType::kNpc, name, user);
    start.npc = script::ScriptSpeaker{.template_id = template_id};
    const auto started = engine.Start(std::move(start));
    if (!started && started.error() == script::StartError::kScriptNotFound) {
      continue;
    }
    if (started) {
      FinishScriptStep(server, user, *started);
    }
    return;
  }
  util::LogInfo("[Script] npc {} has no script, add scripts/npc/{}.luau ({})",
                template_id, names.front(), ConversationOwner(user));
  script::ConversationStart fallback =
      MakeScriptStart(script::ScriptType::kNpc, kNpcFallbackScript, user);
  fallback.npc = script::ScriptSpeaker{.template_id = template_id};
  if (const auto started = engine.Start(std::move(fallback))) {
    FinishScriptStep(server, user, *started);
  }
}

namespace {

// False when the user left the field or a dialog is still open
bool RunFieldEnterScript(ChannelServer& server, user::User& user,
                         const game::field::Field& field,
                         const std::string_view name) {
  if (name.empty()) {
    return true;
  }
  user.clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(script::ScriptType::kField, name, user);
  start.field = script::Field{.field_id = field.field_id()};
  const auto started =
      server.field_manager().script_engine().Start(std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] field {} has no script, add scripts/field/{}.luau ({})",
          field.field_id(), name, ConversationOwner(user));
    }
    return true;
  }
  FinishScriptStep(server, user, *started);
  return user.field() == &field && !HasOpenConversation(server, user);
}

}  // namespace

void RunFieldEnterScripts(ChannelServer& server, user::User& user) {
  const game::field::Field* field = user.field();
  if (field == nullptr || HasOpenConversation(server, user)) {
    return;
  }
  const wz::FieldTemplate& data = field->field_template();
  if (field->user_pool().users().size() == 1 &&
      !RunFieldEnterScript(server, user, *field, data.on_first_user_enter())) {
    return;
  }
  std::ignore = RunFieldEnterScript(server, user, *field, data.on_user_enter());
}

bool StartQuestScript(ChannelServer& server, user::User& user,
                      const int32_t npc_template_id, const int32_t quest_id,
                      const QuestScriptPhase phase) {
  if (!std::in_range<uint16_t>(quest_id)) {
    return false;
  }
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(quest_id);
  const std::string_view name =
      quest != nullptr ? QuestScriptName(*quest, phase) : std::string_view{};
  if (name.empty()) {
    return false;
  }
  if (HasOpenConversation(server, user)) {
    return true;
  }
  user.clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(script::ScriptType::kQuest, name, user);
  start.npc = script::ScriptSpeaker{.template_id = npc_template_id};
  start.quest = script::Quest{.quest_id = static_cast<uint16_t>(quest_id)};
  const auto started =
      server.field_manager().script_engine().Start(std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] quest {} has no script, add scripts/quest/{}.luau ({})",
          quest_id, name, ConversationOwner(user));
      return false;
    }
    return true;
  }
  FinishScriptStep(server, user, *started);
  return true;
}

}  // namespace lonems::server

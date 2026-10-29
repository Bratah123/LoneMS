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
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "script/binding/field.h"
#include "script/binding/item.h"
#include "script/binding/quest.h"
#include "script/binding/reactor.h"
#include "script/conversation.h"
#include "script/event_script.h"
#include "script/script_engine.h"
#include "script/script_message.h"
#include "script/script_resolver.h"
#include "script/script_type.h"
#include "server/channel/channel_server.h"
#include "server/channel/npc_shop.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/npc_info.h"
#include "wz/quest_info.h"
#include "wz/reactor_info.h"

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
  // A warp to a field of the user's instance stays inside, like a portal
  if (const game::field::Field* field = user.field();
      field != nullptr && field->instance() != nullptr &&
      field->instance()->Contains(warp.field_id)) {
    target.instance = field->instance()->id();
  }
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
  } else if (const auto* event =
                 std::get_if<script::EventStartAction>(&*action)) {
    std::ignore = StartEvent(server, user, event->name, event->field_id,
                             event->with_party);
  }
}

bool StartEvent(ChannelServer& server, user::User& user,
                const std::string_view name,
                const std::optional<int32_t> field_id, const bool with_party) {
  game::field::FieldManager& manager = server.field_manager();
  script::ScriptEngine& engine = manager.script_engine();
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  std::expected<script::EventScript, script::StartError> loaded =
      engine.LoadEvent(name, ConversationOwner(user));
  if (!loaded) {
    if (loaded.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] event {} has no script, add "
          "scripts/event/{}.luau ({})",
          name, name, ConversationOwner(user));
    }
    return false;
  }
  game::field::FieldInstanceConfig config = loaded->config;
  auto created = manager.CreateInstance(
      std::move(config),
      std::make_unique<script::EventScriptOwner>(engine, std::move(*loaded)),
      user.character_id(), now);
  if (!created) {
    util::LogWarn("[Script] event {} not started for {}: {}", name,
                  ConversationOwner(user),
                  game::field::InstanceCreateErrorName(created.error()));
    return false;
  }
  game::field::FieldInstance& instance = **created;
  std::vector<user::User*> party;
  if (const game::field::Field* origin = user.field();
      with_party && origin != nullptr && user.party_members().party_id != 0) {
    for (const uint32_t member : user.party_members().character_ids) {
      if (member == 0 || member == user.character_id()) {
        continue;
      }
      if (user::User* other = origin->user_pool().Find(member)) {
        party.push_back(other);
      }
    }
  }
  if (!manager.EnterInstance(user, instance, field_id, now)) {
    util::LogWarn(
        "[Script] event {} (instance {}): {} could not enter field "
        "{}",
        name, instance.id(), ConversationOwner(user),
        field_id.value_or(instance.entry_field_id()));
    instance.Finish(game::field::FieldInstanceEndReason::kFinished);
    return false;
  }
  for (user::User* member : party) {
    if (member->conversation().has_value()) {
      continue;
    }
    if (!manager.EnterInstance(*member, instance, field_id, now)) {
      util::LogInfo(
          "[Script] event {} (instance {}): party member {} stayed "
          "out",
          name, instance.id(), member->character_id());
    }
  }
  return true;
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

void RunReactorScript(ChannelServer& server, user::User& user,
                      const game::field::ReactorHitResult& hit) {
  const int32_t template_id = hit.template_id;
  const wz::ReactorTemplate* reactor =
      wz::ReactorInfo::Get().GetReactorTemplate(template_id);
  if (reactor == nullptr || reactor->action().empty() ||
      HasOpenConversation(server, user)) {
    return;
  }
  user.clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(script::ScriptType::kReactor, reactor->action(), user);
  start.reactor = script::Reactor{.template_id = template_id,
                                  .object_id = hit.object_id,
                                  .x = hit.x,
                                  .y = hit.y};
  const auto started =
      server.field_manager().script_engine().Start(std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] reactor {} has no script, add scripts/reactor/{}.luau "
          "({})",
          template_id, reactor->action(), ConversationOwner(user));
    }
    return;
  }
  FinishScriptStep(server, user, *started);
}

bool RunItemScript(ChannelServer& server, user::User& user,
                   const int16_t position, const int32_t item_id) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || item->spec_script().empty() ||
      HasOpenConversation(server, user)) {
    return false;
  }
  user.clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(script::ScriptType::kItem, item->spec_script(), user);
  start.npc = script::ScriptSpeaker{.template_id = item->spec_npc()};
  start.item = script::Item{.item_id = item_id, .position = position};
  const auto started =
      server.field_manager().script_engine().Start(std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] item {} has no script, add scripts/item/{}.luau ({})",
          item_id, item->spec_script(), ConversationOwner(user));
    }
    return false;
  }
  FinishScriptStep(server, user, *started);
  return true;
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

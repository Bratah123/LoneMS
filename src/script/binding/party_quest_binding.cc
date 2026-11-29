#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/level.h"
#include "game/constants/instance/party_quest_constants.h"
#include "game/constants/script/script_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/reactor_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/item_use.h"
#include "game/quest/quest_demand.h"
#include "game/reward_box/reward_box.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "script/binding/binding.h"
#include "script/binding/field.h"
#include "script/binding/instance.h"
#include "script/binding/party_quest.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "script/event_script.h"
#include "script/script_engine.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/string_info.h"

namespace lonems::script {

namespace {

using game::field::FieldClock;
using game::field::FieldInstance;
using game::field::PartyQuestRun;

constexpr int32_t kRunMaxPercent = 100;

struct RunHook {
  FieldInstance& instance;
  PartyQuestRun& run;
};

RunHook ResolveRunHook(const Instance& self, const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  if (conversation == nullptr || conversation->instance == nullptr ||
      conversation->instance->id() != self.instance_id) {
    luaL_error(args.state(), "instance %u is not running this hook",
               self.instance_id);
  }
  PartyQuestRun* run = conversation->instance->party_quest();
  if (run == nullptr) {
    luaL_error(args.state(), "instance %u runs no party quest",
               self.instance_id);
  }
  return {.instance = *conversation->instance, .run = *run};
}

struct InstanceHook {
  FieldInstance& instance;
  PartyQuestRun* run;
};

InstanceHook ResolveInstanceHook(const Instance& self, const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  if (conversation == nullptr || conversation->instance == nullptr ||
      conversation->instance->id() != self.instance_id) {
    luaL_error(args.state(), "instance %u is not running this hook",
               self.instance_id);
  }
  return {.instance = *conversation->instance,
          .run = conversation->instance->party_quest()};
}

InstanceHook AsInstanceHook(const RunHook& hook) {
  return {.instance = hook.instance, .run = &hook.run};
}

RunHook ResolveUserRun(const PartyQuest& self, const ScriptArgs& args) {
  const Conversation* conversation = RunningConversation(args.state());
  const game::field::Field* field =
      conversation != nullptr && conversation->user != nullptr
          ? conversation->user->field()
          : nullptr;
  FieldInstance* instance = field != nullptr ? field->instance() : nullptr;
  if (instance == nullptr || instance->id() != self.instance_id ||
      instance->party_quest() == nullptr) {
    luaL_error(args.state(), "the user left party quest instance %u",
               self.instance_id);
  }
  return {.instance = *instance, .run = *instance->party_quest()};
}

uint32_t CheckRunCharacterId(const ScriptArgs& args, const int index) {
  const int64_t character_id = args.CheckInt64(index);
  if (character_id <= 0 || !std::in_range<uint32_t>(character_id)) {
    luaL_argerror(args.state(), index + 1, "character id out of range");
  }
  return static_cast<uint32_t>(character_id);
}

uint16_t CheckRunQuestId(const ScriptArgs& args, const int index) {
  const int32_t quest_id = args.CheckInt(index);
  if (quest_id <= 0 || !std::in_range<uint16_t>(quest_id)) {
    luaL_argerror(args.state(), index + 1, "quest id out of range");
  }
  return static_cast<uint16_t>(quest_id);
}

user::User* FindRunUser(const InstanceHook& hook, const ScriptArgs& args,
                        const int index) {
  return hook.instance.FindUser(CheckRunCharacterId(args, index));
}

game::field::Field& CheckRunField(const InstanceHook& hook,
                                  const ScriptArgs& args, const int index) {
  const int32_t field_id = args.CheckInt(index);
  game::field::Field* field = hook.instance.FindField(field_id);
  if (field == nullptr) {
    luaL_error(args.state(), "field %d of instance %u is not open", field_id,
               hook.instance.id());
  }
  return *field;
}

std::string CheckRunName(const ScriptArgs& args, const int index,
                         const size_t cap) {
  const std::string_view name = args.CheckString(index);
  if (name.empty() || name.size() > cap) {
    luaL_argerror(args.state(), index + 1, "name is empty or too long");
  }
  return std::string(name);
}

std::string OptRunReason(const ScriptArgs& args, const int index) {
  return args.IsNone(index)
             ? std::string("script")
             : CheckRunName(args, index,
                            game::constants::kMaxPartyQuestSignalName);
}

bool QueueRunRequest(FieldInstance& instance,
                     const game::field::PartyQuestRequestKind kind,
                     std::string name, const uint32_t character_id,
                     const int32_t stage = -1) {
  game::field::InstancePartyQuestRequest request;
  request.kind = kind;
  request.stage = stage;
  request.signal.name = std::move(name);
  request.signal.character_id = character_id;
  return instance.QueuePartyQuestRequest(std::move(request));
}

std::optional<int32_t> OptRunFieldId(const InstanceHook& hook,
                                     const ScriptArgs& args, const int index) {
  if (args.IsNone(index)) {
    return std::nullopt;
  }
  return CheckRunField(hook, args, index).field_id();
}

int64_t GainInstanceExp(const InstanceHook& hook, user::User& user,
                        const int64_t exp, const int32_t percent) {
  if (hook.run != nullptr) {
    return hook.run->GainExp(user, exp, percent);
  }
  int64_t gained = std::max<int64_t>(exp, 0);
  if (percent > 0) {
    const int64_t next = game::character::GetNextLevelExp(
        user.character_data().character_stat().level);
    if (next > 0) {
      gained += next * percent / util::kPercent;
    }
  }
  if (gained <= 0 || !user.stat().IncExp(gained, true)) {
    return 0;
  }
  return gained;
}

std::shared_ptr<const game::field::PartyQuestDefinition> CheckDefinition(
    const user::User& user, const ScriptArgs& args, const int index) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return nullptr;
  }
  return field->script_engine().FindPartyQuest(args.CheckString(index));
}

}  // namespace

LONEMS_SCRIPT_PROPERTY(Instance, stage, "number") {
  return args.Return(ResolveRunHook(self, args).run.stage() + 1);
}

LONEMS_SCRIPT_METHOD(Instance, clearStage, "(self) -> boolean") {
  const RunHook hook = ResolveRunHook(self, args);
  return args.Return(QueueRunRequest(
      hook.instance, game::field::PartyQuestRequestKind::kClearStage, {}, 0,
      hook.run.stage()));
}

LONEMS_SCRIPT_METHOD(Instance, fail, "(self, reason: string?) -> boolean") {
  const RunHook hook = ResolveRunHook(self, args);
  return args.Return(QueueRunRequest(hook.instance,
                                     game::field::PartyQuestRequestKind::kFail,
                                     OptRunReason(args, 1), 0));
}

LONEMS_SCRIPT_METHOD(Instance, isLeader,
                     "(self, characterId: number) -> boolean") {
  const RunHook hook = ResolveRunHook(self, args);
  return args.Return(hook.run.leader_id() == CheckRunCharacterId(args, 1));
}

LONEMS_SCRIPT_METHOD(Instance, killCount,
                     "(self, characterId: number) -> number") {
  const RunHook hook = ResolveRunHook(self, args);
  return args.Return(
      static_cast<int32_t>(hook.run.KillCount(CheckRunCharacterId(args, 1))));
}

// kind is screen, sound, topScreen or object
LONEMS_SCRIPT_METHOD(Instance, fieldEffect,
                     "(self, fieldId: number, kind: string, path: string) -> "
                     "()") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  const game::field::Field& field = CheckRunField(hook, args, 1);
  const std::string_view kind = args.CheckString(2);
  const std::string_view path = args.CheckString(3);
  if (path.empty() || path.size() > game::constants::kMaxPartyQuestSignalText) {
    luaL_argerror(args.state(), 4, "path is empty or too long");
  }
  if (kind == "screen") {
    field.user_pool().Broadcast(net::packets::field::FieldEffectScreen(path));
  } else if (kind == "sound") {
    field.user_pool().Broadcast(net::packets::field::FieldEffectSound(path));
  } else if (kind == "topScreen") {
    field.user_pool().Broadcast(
        net::packets::field::FieldEffectTopScreen(path));
  } else if (kind == "object") {
    field.user_pool().Broadcast(net::packets::field::FieldEffectObject(path));
  } else {
    luaL_argerror(args.state(), 3,
                  "kind must be screen, sound, topScreen or object");
  }
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Instance, setObjectState,
                     "(self, fieldId: number, name: string, state: number) -> "
                     "boolean") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  game::field::Field& field = CheckRunField(hook, args, 1);
  return args.Return(field.SetObjectState(
      CheckRunName(args, 2, game::constants::kMaxPartyQuestNameLength),
      args.CheckInt(3)));
}

LONEMS_SCRIPT_METHOD(Instance, resetObjects, "(self, fieldId: number) -> ()") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  CheckRunField(hook, args, 1).ResetObjectStates();
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Instance, openPortal,
                     "(self, fieldId: number, name: string) -> ()") {
  const RunHook hook = ResolveRunHook(self, args);
  const int32_t field_id = args.CheckInt(1);
  if (!hook.instance.Contains(field_id)) {
    luaL_error(args.state(), "field %d is not in this instance", field_id);
  }
  hook.run.OpenPortal(field_id, args.CheckString(2));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Instance, closePortal,
                     "(self, fieldId: number, name: string) -> boolean") {
  const RunHook hook = ResolveRunHook(self, args);
  const int32_t field_id = args.CheckInt(1);
  if (!hook.instance.Contains(field_id)) {
    luaL_error(args.state(), "field %d is not in this instance", field_id);
  }
  return args.Return(hook.run.ClosePortal(field_id, args.CheckString(2)));
}

LONEMS_SCRIPT_METHOD(Instance, gainPartyExp,
                     "(self, exp: number, fieldId: number?) -> ()") {
  const RunHook hook = ResolveRunHook(self, args);
  hook.run.GainPartyExp(hook.instance, std::max<int64_t>(args.CheckInt64(1), 0),
                        0, OptRunFieldId(AsInstanceHook(hook), args, 2));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Instance, gainPartyExpPercent,
                     "(self, percent: number, fieldId: number?) -> ()") {
  const RunHook hook = ResolveRunHook(self, args);
  hook.run.GainPartyExp(hook.instance, 0,
                        std::clamp(args.CheckInt(1), 0, kRunMaxPercent),
                        OptRunFieldId(AsInstanceHook(hook), args, 2));
  return ScriptArgs::Return();
}

// Also the EXP the member gained after the run's rules, 0 at max level
LONEMS_SCRIPT_METHOD(Instance, gainExp,
                     "(self, characterId: number, exp: number) -> (boolean, "
                     "number)") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  user::User* user = FindRunUser(hook, args, 1);
  const int64_t exp = std::max<int64_t>(args.CheckInt64(2), 0);
  if (user == nullptr) {
    static_cast<void>(args.Return(false));
    return 1 + args.Return(int64_t{0});
  }
  const int64_t gained = GainInstanceExp(hook, *user, exp, 0);
  static_cast<void>(args.Return(true));
  return 1 + args.Return(gained);
}

LONEMS_SCRIPT_METHOD(Instance, gainExpPercent,
                     "(self, characterId: number, percent: number) -> "
                     "boolean") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  user::User* user = FindRunUser(hook, args, 1);
  if (user == nullptr) {
    return args.Return(false);
  }
  static_cast<void>(GainInstanceExp(
      hook, *user, 0, std::clamp(args.CheckInt(2), 0, kRunMaxPercent)));
  return args.Return(true);
}

// The item's Item.wz spec buff, free: no price, no cooldown, no item taken
LONEMS_SCRIPT_METHOD(Instance, applyItemEffect,
                     "(self, characterId: number, itemId: number) -> boolean") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  user::User* user = FindRunUser(hook, args, 1);
  const int32_t item_id = args.CheckInt(2);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    luaL_argerror(args.state(), 3, "not an item");
  }
  if (user == nullptr || user->field() == nullptr) {
    return args.Return(false);
  }
  const game::item::StatChangeEffect effect =
      game::item::GetStatChangeEffect(*item);
  if (effect.RefusedWhole() || effect.buff.empty() ||
      effect.buff.duration_ms <= 0 ||
      !effect.buff.AllowsField(user->field()->field_id())) {
    return args.Return(false);
  }
  user->buffs().ApplyItemBuff(effect.buff, item_id, FieldClock::now());
  return args.Return(true);
}

// KMST QUEST_STATE_*, and 0 for a member not inside
LONEMS_SCRIPT_METHOD(Instance, questState,
                     "(self, characterId: number, questId: number) -> number") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  const user::User* user = FindRunUser(hook, args, 1);
  const uint16_t quest_id = CheckRunQuestId(args, 2);
  return args.Return(
      user != nullptr
          ? static_cast<int32_t>(std::to_underlying(
                game::quest::GetQuestState(user->character_data(), quest_id)))
          : 0);
}

LONEMS_SCRIPT_METHOD(Instance, questRecord,
                     "(self, characterId: number, questId: number) -> string") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  const user::User* user = FindRunUser(hook, args, 1);
  const uint16_t quest_id = CheckRunQuestId(args, 2);
  return args.Return(user != nullptr ? user->character_data().GetQuest(quest_id)
                                     : std::string_view{});
}

// Starts the quest when it has no record, as user:quest(id):setRecord does
LONEMS_SCRIPT_METHOD(Instance, setQuestRecord,
                     "(self, characterId: number, questId: number, value: "
                     "string) -> boolean") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  user::User* user = FindRunUser(hook, args, 1);
  const uint16_t quest_id = CheckRunQuestId(args, 2);
  const std::string_view value = args.CheckString(3);
  if (value.size() > game::constants::kMaxQuestRecordLength) {
    luaL_argerror(args.state(), args.stack_index(3), "record too long");
  }
  if (user == nullptr) {
    return args.Return(false);
  }
  user->quests().SetQuestRecord(quest_id, value);
  return args.Return(true);
}

// A full inventory drops it at the member's feet, or with toRewardBox boxes it
LONEMS_SCRIPT_METHOD(Instance, giveItem,
                     "(self, characterId: number, itemId: number, count: "
                     "number, toRewardBox: boolean?) -> boolean") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  user::User* user = FindRunUser(hook, args, 1);
  const int32_t item_id = args.CheckInt(2);
  const int32_t count = args.CheckInt(3);
  if (wz::ItemInfo::Get().GetItem(item_id) == nullptr || count <= 0) {
    luaL_argerror(args.state(), 3, "not an item and a count above 0");
  }
  if (user == nullptr) {
    return args.Return(false);
  }
  const bool to_reward_box = args.OptBool(4, false);
  const std::array<user::ItemDelta, 1> gain{
      user::ItemDelta{.item_id = item_id, .count = count}};
  if (!user->inventory().ExchangeItems(gain, 0, true)) {
    return args.Return(true);
  }
  if (to_reward_box) {
    const game::reward_box::RewardBoxGrant grant{
        .date_start = 0,
        .date_end = 0,
        .title = "Party Quest reward",
        .description = std::string(wz::StringInfo::Get().GetItemName(item_id))};
    const std::optional<std::string_view> error =
        user->inventory().GiveRewardBox(game::reward_box::MakeGameItemReward(
            item_id, count, grant, util::NowUnixMillis()));
    if (error) {
      util::LogWarn("[Script] giveItem {} x{} to the reward box of {}: {}",
                    item_id, count, user->character_id(), *error);
    }
    return args.Return(!error);
  }
  game::field::Field* field = user->field();
  return args.Return(field != nullptr &&
                     field
                         ->DropItemAt(item_id, count, user->position().x,
                                      user->position().y, FieldClock::now())
                         .has_value());
}

LONEMS_SCRIPT_METHOD(Instance, takeItem,
                     "(self, characterId: number, itemId: number, count: "
                     "number) -> number") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  user::User* user = FindRunUser(hook, args, 1);
  const int32_t item_id = args.CheckInt(2);
  const int32_t wanted = args.CheckInt(3);
  if (user == nullptr || wanted <= 0) {
    return args.Return(0);
  }
  const int32_t taken = std::min(
      wanted, game::inventory::GetItemCount(user->character_data(), item_id));
  if (taken <= 0) {
    return args.Return(0);
  }
  const std::array<user::ItemDelta, 1> loss{
      user::ItemDelta{.item_id = item_id, .count = -taken}};
  return args.Return(user->inventory().ExchangeItems(loss, 0, true) ? 0
                                                                    : taken);
}

LONEMS_SCRIPT_METHOD(Instance, itemCount,
                     "(self, characterId: number, itemId: number) -> number") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  const user::User* user = FindRunUser(hook, args, 1);
  return args.Return(user != nullptr
                         ? game::inventory::GetItemCount(user->character_data(),
                                                         args.CheckInt(2))
                         : 0);
}

// 0 when the member is not inside
LONEMS_SCRIPT_METHOD(Instance, level, "(self, characterId: number) -> number") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  const user::User* user = FindRunUser(hook, args, 1);
  return args.Return(
      user != nullptr
          ? static_cast<int32_t>(user->character_data().character_stat().level)
          : 0);
}

// characterId 0 tells every member inside
LONEMS_SCRIPT_METHOD(Instance, message,
                     "(self, characterId: number, text: string) -> ()") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  const int64_t character_id = args.CheckInt64(1);
  const net::OutPacket packet = net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, args.CheckString(2));
  if (character_id == 0) {
    for (const std::unique_ptr<game::field::Field>& field :
         hook.instance.fields()) {
      field->user_pool().Broadcast(packet);
    }
  } else if (const user::User* user = FindRunUser(hook, args, 1)) {
    user->socket().SendPacket(packet);
  }
  return ScriptArgs::Return();
}

// A top line that replaces the last one and fades, to every field for 0
LONEMS_SCRIPT_METHOD(Instance, staticScreenMessage,
                     "(self, characterId: number, text: string) -> ()") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  const int64_t character_id = args.CheckInt64(1);
  const std::string_view text = args.CheckString(2);
  if (text.empty() || text.size() > game::constants::kMaxScriptMessageLength) {
    luaL_argerror(args.state(), args.stack_index(2), "1 to 1024 bytes");
  }
  const net::OutPacket packet =
      net::packets::wvs_context::ReplacingScreenMessage(text);
  if (character_id == 0) {
    for (const std::unique_ptr<game::field::Field>& field :
         hook.instance.fields()) {
      field->user_pool().Broadcast(packet);
    }
  } else if (const user::User* user = FindRunUser(hook, args, 1)) {
    user->socket().SendPacket(packet);
  }
  return ScriptArgs::Return();
}

// The run's copy of a field as a Field handle, nil before it exists
LONEMS_SCRIPT_METHOD(Instance, field, "(self, fieldId: number) -> Field?") {
  const InstanceHook hook = ResolveInstanceHook(self, args);
  const int32_t field_id = args.CheckInt(1);
  if (hook.instance.FindField(field_id) == nullptr) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.ReturnObject(Field{.field_id = field_id});
}

LONEMS_SCRIPT_PROPERTY(PartyQuest, stage, "number") {
  return args.Return(ResolveUserRun(self, args).run.stage() + 1);
}

LONEMS_SCRIPT_PROPERTY(PartyQuest, name, "string") {
  return args.Return(
      std::string_view(ResolveUserRun(self, args).run.definition().name));
}

LONEMS_SCRIPT_PROPERTY(PartyQuest, isLeader, "boolean") {
  const RunHook hook = ResolveUserRun(self, args);
  return args.Return(hook.run.leader_id() ==
                     RunningConversation(args.state())->user->character_id());
}

LONEMS_SCRIPT_PROPERTY(PartyQuest, killCount, "number") {
  const RunHook hook = ResolveUserRun(self, args);
  return args.Return(static_cast<int32_t>(hook.run.KillCount(
      RunningConversation(args.state())->user->character_id())));
}

// The event script's own state table, shared with its hooks
LONEMS_SCRIPT_PROPERTY(PartyQuest, state, "{ [string]: any }") {
  const RunHook hook = ResolveUserRun(self, args);
  const auto* owner =
      dynamic_cast<const EventScriptOwner*>(hook.instance.owner());
  if (owner == nullptr) {
    lua_pushnil(args.state());
    return 1;
  }
  lua_getref(args.state(), owner->state_ref());
  return 1;
}

LONEMS_SCRIPT_METHOD(PartyQuest, clearStage, "(self) -> boolean") {
  const RunHook hook = ResolveUserRun(self, args);
  const user::User& user = *RunningConversation(args.state())->user;
  const int32_t stage =
      hook.run.definition().StageIndexOf(user.field()->field_id());
  return args.Return(
      stage >= 0 &&
      QueueRunRequest(hook.instance,
                      game::field::PartyQuestRequestKind::kClearStage, {},
                      user.character_id(), stage));
}

LONEMS_SCRIPT_METHOD(PartyQuest, fail, "(self, reason: string?) -> boolean") {
  const RunHook hook = ResolveUserRun(self, args);
  return args.Return(
      QueueRunRequest(hook.instance, game::field::PartyQuestRequestKind::kFail,
                      OptRunReason(args, 1),
                      RunningConversation(args.state())->user->character_id()));
}

LONEMS_SCRIPT_METHOD(PartyQuest, quit, "(self) -> boolean") {
  const RunHook hook = ResolveUserRun(self, args);
  return args.Return(QueueRunRequest(
      hook.instance, game::field::PartyQuestRequestKind::kQuit, {},
      RunningConversation(args.state())->user->character_id()));
}

// Up to 4 numbers or strings follow the name, to the event's onSignal
LONEMS_SCRIPT_METHOD(PartyQuest, signal,
                     "(self, name: string, ...: number | string) -> boolean") {
  const RunHook hook = ResolveUserRun(self, args);
  game::field::InstancePartyQuestRequest request;
  request.kind = game::field::PartyQuestRequestKind::kSignal;
  request.signal.name =
      CheckRunName(args, 1, game::constants::kMaxPartyQuestSignalName);
  request.signal.character_id =
      RunningConversation(args.state())->user->character_id();
  for (int index = 2; !args.IsNone(index); ++index) {
    if (request.signal.arg_count == request.signal.args.size()) {
      luaL_argerror(args.state(), index + 1, "at most 4 signal values");
    }
    game::field::PartyQuestSignalArg& arg =
        request.signal.args[request.signal.arg_count++];
    if (args.IsString(index)) {
      arg =
          CheckRunName(args, index, game::constants::kMaxPartyQuestSignalText);
    } else {
      arg = args.CheckInt64(index);
    }
  }
  return args.Return(hook.instance.QueuePartyQuestRequest(std::move(request)));
}

// nil when the user is not in a party quest run
LONEMS_SCRIPT_PROPERTY(User, partyQuest, "PartyQuest?") {
  const game::field::Field* field = ResolveUser(self, args.state()).field();
  const FieldInstance* instance =
      field != nullptr ? field->instance() : nullptr;
  if (instance == nullptr || instance->party_quest() == nullptr) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.ReturnObject(PartyQuest{.instance_id = instance->id()});
}

// "ok" or the PartyQuestRefusal name, then the rules' line for memberRule
LONEMS_SCRIPT_METHOD(User, checkPartyQuest,
                     "(self, event: string) -> (string, string?)") {
  user::User& user = ResolveUser(self, args.state());
  const std::shared_ptr<const game::field::PartyQuestDefinition> definition =
      CheckDefinition(user, args, 1);
  if (definition == nullptr || user.field() == nullptr) {
    return args.Return(game::field::PartyQuestRefusalName(
        game::field::PartyQuestRefusal::kUnavailable));
  }
  const auto checked = game::field::CheckPartyQuestEntry(
      *definition, user, user.field()->manager(), {});
  if (checked) {
    return args.Return(std::string_view("ok"));
  }
  const game::field::PartyQuestBlock& block = checked.error();
  static_cast<void>(
      args.Return(game::field::PartyQuestRefusalName(block.refusal)));
  if (block.refusal != game::field::PartyQuestRefusal::kMemberRule ||
      block.name.empty()) {
    return 1;
  }
  return 1 + args.Return(std::string_view(block.name));
}

LONEMS_SCRIPT_METHOD(User, partyQuestCount, "(self, event: string) -> number") {
  user::User& user = ResolveUser(self, args.state());
  const std::shared_ptr<const game::field::PartyQuestDefinition> definition =
      CheckDefinition(user, args, 1);
  if (definition == nullptr) {
    return args.Return(0);
  }
  const std::chrono::system_clock::time_point now =
      std::chrono::system_clock::now();
  if (definition->daily_challenge != 0) {
    game::field::NormalizePartyQuestDaily(user, definition->daily_challenge,
                                          now);
  }
  return args.Return(game::field::PartyQuestDailyCount(user.character_data(),
                                                       *definition, now));
}

LONEMS_SCRIPT_METHOD(User, partyQuestLimit, "(self, event: string) -> number") {
  const user::User& user = ResolveUser(self, args.state());
  const std::shared_ptr<const game::field::PartyQuestDefinition> definition =
      CheckDefinition(user, args, 1);
  return args.Return(definition != nullptr
                         ? game::field::PartyQuestDailyLimit(*definition)
                         : 0);
}

}  // namespace lonems::script

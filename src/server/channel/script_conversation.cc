#include "server/channel/script_conversation.h"

#include <algorithm>
#include <asio/post.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <expected>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "game/boss/boss_entry.h"
#include "game/character/timed_record.h"
#include "game/commerce/commerce.h"
#include "game/field/dojang/dojang.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/voyage/voyage.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/in_game_direction_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/message_packet.h"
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
#include "server/channel/mini_room/shop/entrusted_shop.h"
#include "server/channel/npc_shop.h"
#include "server/channel/squad.h"
#include "server/channel/trunk.h"
#include "server/channel/user_drop.h"
#include "server/channel/user_rename.h"
#include "user/direction_state.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_shop.h"
#include "user/script/user_conversation.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "util/fixed_vector.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/npc_info.h"
#include "wz/quest_info.h"
#include "wz/reactor_info.h"
#include "wz/string_info.h"

namespace lonems::server {

struct ScriptTrampoline {
  struct TrackedUser {
    user::User* raw = nullptr;
    std::weak_ptr<user::User> weak;
    bool managed = false;

    [[nodiscard]] user::User* Resolve(std::shared_ptr<user::User>& keep) const {
      if (!managed) {
        return raw;
      }
      keep = weak.lock();
      return keep.get();
    }
  };

  struct PendingEndAction {
    TrackedUser user;
    script::EndAction action;
    std::string source_script;
  };

  struct PendingFieldScript {
    TrackedUser user;
    game::field::FieldKey field_key{};
    uint8_t user_field_key = 0;
    std::string name;
  };

  using Continuation = std::variant<PendingEndAction, PendingFieldScript>;

  bool active = false;
  bool staging = false;
  size_t chained_steps = 0;
  std::string last_script;
  std::vector<Continuation> staged;
  std::deque<Continuation> queue;
};

namespace {

constexpr std::string_view kNpcFallbackScript = "fallback";
constexpr size_t kMaxChainedScriptSteps = 16;

std::string ConversationOwner(const user::User& user) {
  return std::format("{} {}",
                     user.character_data().character_stat().character_name,
                     user.character_id());
}

ScriptTrampoline& GetTrampoline(ChannelServer& server) {
  std::shared_ptr<ScriptTrampoline>& slot = server.script_trampoline();
  if (slot == nullptr) {
    slot = std::make_shared<ScriptTrampoline>();
  }
  return *slot;
}

ScriptTrampoline::TrackedUser CaptureUser(user::User& user) {
  const std::weak_ptr<user::User> empty;
  std::weak_ptr<user::User> weak = user.weak_from_this();
  const bool managed = weak.owner_before(empty) || empty.owner_before(weak);
  return {.raw = &user, .weak = std::move(weak), .managed = managed};
}

bool IsUserUnavailable(const user::User* user) {
  return user == nullptr || user->state() == user::UserState::kMigrated ||
         user->state() == user::UserState::kDetached ||
         user->socket().handler_closed();
}

class TrampolineScope {
 public:
  explicit TrampolineScope(ScriptTrampoline& trampoline)
      : trampoline_(trampoline) {
    trampoline_.active = true;
    trampoline_.staging = false;
    trampoline_.chained_steps = 0;
    trampoline_.staged.clear();
  }
  ~TrampolineScope() {
    trampoline_.active = false;
    trampoline_.staging = false;
    trampoline_.chained_steps = 0;
    trampoline_.last_script.clear();
    trampoline_.staged.clear();
    trampoline_.queue.clear();
  }
  TrampolineScope(const TrampolineScope&) = delete;
  TrampolineScope& operator=(const TrampolineScope&) = delete;
  TrampolineScope(TrampolineScope&&) = delete;
  TrampolineScope& operator=(TrampolineScope&&) = delete;

 private:
  ScriptTrampoline& trampoline_;
};

class StageScope {
 public:
  explicit StageScope(ScriptTrampoline& trampoline) : trampoline_(trampoline) {
    trampoline_.staging = true;
    trampoline_.staged.clear();
  }
  ~StageScope() { trampoline_.staging = false; }
  StageScope(const StageScope&) = delete;
  StageScope& operator=(const StageScope&) = delete;
  StageScope(StageScope&&) = delete;
  StageScope& operator=(StageScope&&) = delete;

 private:
  ScriptTrampoline& trampoline_;
};

void EnqueueContinuation(ScriptTrampoline& trampoline,
                         ScriptTrampoline::Continuation task) {
  if (trampoline.staging) {
    trampoline.staged.push_back(std::move(task));
  } else {
    trampoline.queue.push_back(std::move(task));
  }
}

void PrependStaged(ScriptTrampoline& trampoline) {
  for (auto it = trampoline.staged.rbegin(); it != trampoline.staged.rend();
       ++it) {
    trampoline.queue.push_front(std::move(*it));
  }
  trampoline.staged.clear();
}

std::string DescribeEndAction(const script::EndAction& action) {
  if (const auto* warp = std::get_if<script::WarpAction>(&action)) {
    return std::format("warp({})", warp->field_id);
  }
  if (const auto* shop = std::get_if<script::OpenShopAction>(&action)) {
    if (shop->shop_id) {
      return std::format("openShop(npc={}, shop={})", shop->npc_template_id,
                         *shop->shop_id);
    }
    return std::format("openShop(npc={})", shop->npc_template_id);
  }
  if (const auto* trunk = std::get_if<script::OpenTrunkAction>(&action)) {
    return std::format("openTrunk(npc={})", trunk->npc_template_id);
  }
  if (const auto* bank = std::get_if<script::OpenStoreBankAction>(&action)) {
    return std::format("openStoreBank(npc={})", bank->npc_template_id);
  }
  if (const auto* gachapon = std::get_if<script::OpenGachaponAction>(&action)) {
    return gachapon->tab ? std::format("openGachapon({})",
                                       std::to_underlying(*gachapon->tab))
                         : "openGachapon()";
  }
  if (const auto* talk = std::get_if<script::NpcTalkAction>(&action)) {
    return std::format("openNpc({})", talk->npc_template_id);
  }
  if (const auto* event = std::get_if<script::EventStartAction>(&action)) {
    if (event->squad) {
      return std::format("squadStart({})", event->name);
    }
    return std::format("{}({})",
                       event->shared_room ? "enterSharedRoom" : "startEvent",
                       event->name);
  }
  if (const auto* enter = std::get_if<script::EnterDojangAction>(&action)) {
    return std::format("enterDojang({})",
                       game::field::DojangModeName(enter->mode));
  }
  if (std::holds_alternative<script::LeaveDojangAction>(action)) {
    return "leaveDojang";
  }
  if (std::holds_alternative<script::EncounterPortalAction>(action)) {
    return "useEncounterPortal";
  }
  if (std::holds_alternative<script::LeaveInstanceAction>(action)) {
    return "leaveInstance";
  }
  if (std::holds_alternative<script::DojangNextFloorAction>(action)) {
    return "dojangNextFloor";
  }
  if (std::holds_alternative<script::StartMerchantUnionVoyageAction>(action)) {
    return "startMerchantUnionVoyage";
  }
  if (std::holds_alternative<script::RetreatVoyageAction>(action)) {
    return "retreatVoyage";
  }
  if (const auto* drop = std::get_if<script::DropCashItemAction>(&action)) {
    return std::format("dropCashItem({}, {})", drop->item_id, drop->position);
  }
  if (std::holds_alternative<script::RenameAction>(action)) {
    return "rename";
  }
  return "unknown";
}

// The actions that send the user to another field, as a map portal does
[[nodiscard]] bool IsTransferAction(const script::EndAction& action) {
  return std::holds_alternative<script::WarpAction>(action) ||
         std::holds_alternative<script::EventStartAction>(action) ||
         std::holds_alternative<script::EncounterPortalAction>(action) ||
         std::holds_alternative<script::LeaveInstanceAction>(action) ||
         std::holds_alternative<script::EnterDojangAction>(action) ||
         std::holds_alternative<script::LeaveDojangAction>(action) ||
         std::holds_alternative<script::DojangNextFloorAction>(action) ||
         std::holds_alternative<script::StartMerchantUnionVoyageAction>(
             action) ||
         std::holds_alternative<script::RetreatVoyageAction>(action);
}

std::expected<script::ConversationHandle, script::StartError>
StartTrackedScript(ChannelServer& server, script::ConversationStart start) {
  std::string label =
      std::format("{}:{}", script::ScriptTypeFolder(start.type), start.name);
  auto started = server.field_manager().script_engine().Start(std::move(start));
  if (started) {
    GetTrampoline(server).last_script = std::move(label);
  }
  return started;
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

// The instance the user is a member of, when it is still the one asked for
game::field::FieldInstance* MemberInstance(const user::User& user,
                                           const uint32_t instance_id) {
  const game::field::Field* field = user.field();
  game::field::FieldInstance* instance =
      field != nullptr ? field->instance() : nullptr;
  return instance != nullptr && field->key().instance == instance_id &&
                 instance->IsMember(user.character_id())
             ? instance
             : nullptr;
}

void EnterSharedRoom(ChannelServer& server, user::User& user,
                     std::string_view name);
void StartSquadEvent(ChannelServer& server, user::User& leader,
                     std::string_view name);

void RunEndAction(ChannelServer& server, user::User& user,
                  const script::EndAction& action) {
  if (const auto* warp = std::get_if<script::WarpAction>(&action)) {
    Warp(server, user, *warp);
  } else if (const auto* route =
                 std::get_if<script::EncounterPortalAction>(&action)) {
    const game::field::FieldClock::time_point now =
        game::field::FieldClock::now();
    game::field::FieldInstance* instance =
        MemberInstance(user, route->instance_id);
    const std::optional<game::field::TransferTarget> target =
        instance != nullptr && route->portal != nullptr &&
                user.field_key() == route->field_key
            ? instance->RouteEncounterPortal(user, *route->portal, now)
            : std::nullopt;
    if (!target || !server.field_manager().TransferUser(user, *target, now)) {
      user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
          net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed));
    }
  } else if (const auto* exit =
                 std::get_if<script::LeaveInstanceAction>(&action)) {
    if (game::field::FieldInstance* instance =
            MemberInstance(user, exit->instance_id)) {
      instance->ExitUser(user, game::field::FieldClock::now());
    } else {
      user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
          net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed));
    }
  } else if (const auto* shop = std::get_if<script::OpenShopAction>(&action)) {
    std::ignore =
        OpenNpcShop(server, user, shop->npc_template_id, shop->shop_id);
  } else if (const auto* trunk =
                 std::get_if<script::OpenTrunkAction>(&action)) {
    OpenTrunk(server, user, trunk->npc_template_id);
  } else if (const auto* bank =
                 std::get_if<script::OpenStoreBankAction>(&action)) {
    OpenStoreBank(server, user, bank->npc_template_id);
  } else if (const auto* gachapon =
                 std::get_if<script::OpenGachaponAction>(&action)) {
    if (!user.shop().OpenGachapon(server.gachapon(), gachapon->tab)) {
      user.socket().SendPacket(net::packets::user::UserChatMsg(
          net::packets::user::ChatLogType::kSystem,
          "The Gachapon cannot be opened right now."));
    }
  } else if (const auto* talk = std::get_if<script::NpcTalkAction>(&action)) {
    StartNpcConversation(server, user, talk->npc_template_id);
  } else if (const auto* squad_start =
                 std::get_if<script::EventStartAction>(&action);
             squad_start != nullptr && squad_start->squad) {
    StartSquadEvent(server, user, squad_start->name);
  } else if (const auto* shared =
                 std::get_if<script::EventStartAction>(&action);
             shared != nullptr && shared->shared_room) {
    EnterSharedRoom(server, user, shared->name);
  } else if (const auto* event =
                 std::get_if<script::EventStartAction>(&action)) {
    EventStartOptions options;
    if (event->stage > 0) {
      options.stage = event->stage;
    }
    options.practice = event->practice;
    options.entry_item_id = event->entry_item_id;
    std::ignore = StartEvent(server, user, event->name, event->field_id,
                             event->with_party, options);
  } else if (const auto* enter =
                 std::get_if<script::EnterDojangAction>(&action)) {
    if (const auto refusal = game::field::EnterDojang(server.field_manager(),
                                                      user, enter->mode)) {
      user.socket().SendPacket(net::packets::user::UserChatMsg(
          net::packets::user::ChatLogType::kSystem, *refusal));
    }
  } else if (const auto* rename = std::get_if<script::RenameAction>(&action)) {
    RequestCharacterRename(server, user, rename->name, rename->donation_cost);
  } else if (const auto* drop =
                 std::get_if<script::DropCashItemAction>(&action)) {
    DropCashItem(server, user, drop->item_id, drop->position, drop->sn,
                 drop->count);
  } else if (std::holds_alternative<script::LeaveDojangAction>(action)) {
    game::field::LeaveDojang(user);
  } else if (std::holds_alternative<script::DojangNextFloorAction>(action)) {
    if (!game::field::DojangNextFloor(user)) {
      user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
          net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed));
    }
  } else if (std::holds_alternative<script::StartMerchantUnionVoyageAction>(
                 action)) {
    if (const auto refusal = game::field::StartMerchantUnionVoyage(
            server.field_manager(), user)) {
      user.socket().SendPacket(net::packets::user::UserChatMsg(
          net::packets::user::ChatLogType::kSystem,
          game::commerce::CommerceRefusalMessage(*refusal)));
    }
  } else if (std::holds_alternative<script::RetreatVoyageAction>(action) &&
             !game::field::RetreatVoyage(user)) {
    util::LogInfo("[Commerce] {} retreat refused: not aboard a voyage",
                  ConversationOwner(user));
  }
}

void StartFieldEnterScript(ChannelServer& server, user::User& user,
                           const game::field::Field& field,
                           const std::string_view name) {
  if (name.empty()) {
    return;
  }
  user.conversation().clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(server, script::ScriptType::kField, name, user);
  start.field = script::Field{.field_id = field.field_id()};
  const auto started = StartTrackedScript(server, std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] field {} has no script, add scripts/field/{}.luau ({})",
          field.field_id(), name, ConversationOwner(user));
    }
    return;
  }
  FinishScriptStep(server, user, *started);
}

void DrainQueue(ChannelServer& server, ScriptTrampoline& trampoline) {
  while (!trampoline.queue.empty()) {
    ScriptTrampoline::Continuation task = std::move(trampoline.queue.front());
    trampoline.queue.pop_front();

    if (const auto* end =
            std::get_if<ScriptTrampoline::PendingEndAction>(&task)) {
      std::shared_ptr<user::User> keep;
      user::User* resolved = end->user.Resolve(keep);
      if (IsUserUnavailable(resolved)) {
        continue;
      }
      if (trampoline.chained_steps >= kMaxChainedScriptSteps) {
        const int32_t current_field_id =
            resolved->field() != nullptr ? resolved->field()->field_id() : -1;
        util::LogError(
            "[Script] aborting script chain after {} steps for {} in field "
            "{} (from {} -> {})",
            trampoline.chained_steps, ConversationOwner(*resolved),
            current_field_id,
            end->source_script.empty() ? "conversation" : end->source_script,
            DescribeEndAction(end->action));
        break;
      }
      ++trampoline.chained_steps;
      {
        const StageScope stage(trampoline);
        RunEndAction(server, *resolved, end->action);
      }
      PrependStaged(trampoline);
      continue;
    }

    const auto& field_script =
        std::get<ScriptTrampoline::PendingFieldScript>(task);
    std::shared_ptr<user::User> keep;
    user::User* resolved = field_script.user.Resolve(keep);
    if (IsUserUnavailable(resolved)) {
      continue;
    }
    const game::field::Field* field = resolved->field();
    if (field == nullptr || field->key() != field_script.field_key ||
        resolved->field_key() != field_script.user_field_key ||
        HasOpenConversation(server, *resolved)) {
      continue;
    }
    {
      const StageScope stage(trampoline);
      StartFieldEnterScript(server, *resolved, *field, field_script.name);
    }
    PrependStaged(trampoline);
  }
}

std::string_view QuestScriptName(const wz::QuestTemplate& quest,
                                 const QuestScriptPhase phase) {
  return phase == QuestScriptPhase::kStart
             ? quest.start_demand().start_script()
             : quest.complete_demand().end_script();
}

// Starts a node that fired while another script ran, once none is open
void RunDeferredNode(ChannelServer& server, user::User& user) {
  user::DirectionState& state = user.conversation().direction_state();
  std::optional<user::PendingDirectionNode>& pending = state.pending_node;
  if (!pending || !pending->deferred || HasOpenConversation(server, user)) {
    return;
  }
  const uint8_t index = pending->node;
  const user::DeferredDirectionNode deferred = *pending->deferred;
  pending->deferred.reset();
  const game::field::Field* field = user.field();
  if (field == nullptr || user.field_key() != deferred.field_key) {
    return;
  }
  const wz::DirectionNode* node =
      field->field_template().GetDirectionNode(index);
  if (!user.conversation().in_game_direction_mode() || node == nullptr ||
      deferred.event >= node->events().size()) {
    EndDirectionNode(user, index, deferred.field_key);
    return;
  }
  RunDirectionNodeScript(server, user, node->events()[deferred.event], index);
}

// A scene whose script stopped early can never finish, so it is released
void OnScriptClosed(ChannelServer& server, const uint32_t character_id,
                    const script::ConversationEnd& end) {
  user::User* user = server.FindUser(character_id);
  // A timeout or an error closes it outside any handler that would clear it
  if (user != nullptr && user->conversation().handle() == end.handle) {
    user->conversation().clear_conversation();
  }
  if (IsUserUnavailable(user)) {
    return;
  }
  if (end.aborted && end.direction_scene) {
    util::LogInfo("[Direction] a scene script stopped early ({})",
                  ConversationOwner(*user));
    user->conversation().ReleaseDirectionModes();
  }
  if (!user->conversation().direction_state().has_deferred_node()) {
    return;
  }
  asio::post(server.game_context(), [&server, character_id] {
    if (user::User* resolved = server.FindUser(character_id);
        !IsUserUnavailable(resolved)) {
      RunDeferredNode(server, *resolved);
    }
  });
}

constexpr user::UserActivities kPartyEntryInFlightBlockers{
    user::UserActivity::kTrunkMove, user::UserActivity::kMiniRoomSave,
    user::UserActivity::kRewardBoxClaim};

void TellBossEntryBlocked(user::User& leader,
                          const game::boss::BossEntryGroup& group,
                          const game::boss::BossEntryBlock& blocked,
                          const std::chrono::system_clock::time_point now) {
  const std::string_view name =
      blocked.user->character_data().character_stat().character_name;
  if (blocked.refusal == game::boss::BossEntryRefusal::kNoEntriesLeft &&
      group.period == game::character::TimedRecordPeriod::kDay &&
      !blocked.clear_locked) {
    leader.socket().SendPacket(net::packets::message::EvolvingSystemWithName(
        net::packets::message::EvolvingSystemWithNameCode::kEntryLimitToday,
        name));
    return;
  }
  leader.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem,
      game::boss::BossEntryRefusalText(
          group, blocked, game::boss::BossEntryTextMarkup::kPlain, now)));
}

std::string_view BossEntryRefusalName(
    const game::boss::BossEntryRefusal refusal) {
  switch (refusal) {
    case game::boss::BossEntryRefusal::kNotEnoughClears:
      return "has too few clears";
    case game::boss::BossEntryRefusal::kQuestNotAccepted:
      return "has not accepted the quest";
    case game::boss::BossEntryRefusal::kQuestNotComplete:
      return "has not completed the quest";
    case game::boss::BossEntryRefusal::kItemLevel:
      return "lacks the item level";
    case game::boss::BossEntryRefusal::kNoEntriesLeft:
      break;
  }
  return "has no entries left";
}

const user::User* FirstInFlightMember(
    const user::User& leader, const std::span<user::User* const> party) {
  if (leader.Busy(kPartyEntryInFlightBlockers)) {
    return &leader;
  }
  const auto found = std::ranges::find_if(party, [](const user::User* member) {
    return member->Busy(kPartyEntryInFlightBlockers);
  });
  return found != party.end() ? *found : nullptr;
}

bool RefuseSharedRoomBossEntry(user::User& user,
                               const game::boss::BossEntryGroup& group) {
  const std::chrono::system_clock::time_point wall_now =
      std::chrono::system_clock::now();
  const std::string_view name =
      user.character_data().character_stat().character_name;
  if (const std::optional<game::boss::BossEntryBlock> blocked =
          game::boss::FirstBossEntryBlocked(user, group, false, wall_now)) {
    util::LogInfo("[BossEntry] {} refused {}: {}", name, group.key,
                  BossEntryRefusalName(blocked->refusal));
    TellBossEntryBlocked(user, group, *blocked, wall_now);
    return true;
  }
  if (FirstInFlightMember(user, {}) != nullptr) {
    util::LogInfo("[BossEntry] {} refused {}: a request is in flight", name,
                  group.key);
    user.socket().SendPacket(net::packets::message::EvolvingSystemWithName(
        net::packets::message::EvolvingSystemWithNameCode::
            kWorkingOnSomethingElse,
        name));
    return true;
  }
  return false;
}

void EnterSharedRoom(ChannelServer& server, user::User& user,
                     const std::string_view name) {
  game::field::FieldManager& manager = server.field_manager();
  game::field::FieldInstance* room = manager.FindSharedRoom(name);
  if (room == nullptr) {
    EventStartOptions options;
    options.shared_room = true;
    std::ignore = StartEvent(server, user, name, std::nullopt, false, options);
    return;
  }
  if (const std::optional<game::field::SharedRoomBlock> block =
          room->SharedRoomRefusal()) {
    const bool busy = *block == game::field::SharedRoomBlock::kBusy;
    util::LogInfo("[Instance {}] {}: {} refused, the room is {}", room->id(),
                  name, ConversationOwner(user), busy ? "busy" : "full");
    user.socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem,
        busy ? room->shared_room()->busy_text
             : room->shared_room()->full_text));
    return;
  }
  if (const game::boss::BossEntryGroup* group = room->boss_entry();
      group != nullptr && RefuseSharedRoomBossEntry(user, *group)) {
    return;
  }
  if (!manager.EnterInstance(user, *room, std::nullopt,
                             game::field::FieldClock::now())) {
    util::LogWarn("[Instance {}] {}: {} could not join the shared room",
                  room->id(), name, ConversationOwner(user));
  }
}

std::vector<uint8_t> SquadStartPoints(
    const game::field::FieldInstance& instance) {
  std::vector<uint8_t> start_points;
  const wz::FieldTemplate* entry =
      wz::FieldInfo::Get().GetField(instance.entry_field_id());
  if (entry == nullptr) {
    return start_points;
  }
  for (const wz::Portal& portal : entry->portals()) {
    if (portal.type == wz::kStartPointPortalType &&
        std::in_range<uint8_t>(portal.sn)) {
      start_points.push_back(static_cast<uint8_t>(portal.sn));
    }
  }
  return start_points;
}

void TellSquadStartFailed(user::User& leader, const std::string_view title,
                          const std::string_view reason) {
  leader.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem,
      std::format("The {} squad cannot start: {}.", title, reason)));
}

// Drops every member but the leader who may not enter now, false to abort
bool DropUnfitSquadMembers(ChannelServer& server, user::User& leader,
                           const script::SquadEvent& event,
                           std::vector<user::User*>& entering) {
  SquadRegistry& squads = server.squad_registry();
  const Squad* squad = squads.Find(event.name);
  if (squad == nullptr) {
    return false;
  }
  util::FixedVector<uint32_t, game::constants::kMaxSquadMembers> ids;
  for (const SquadMember& member : squad->members) {
    std::ignore = ids.TryPush(member.character_id);
  }
  entering.push_back(&leader);
  const auto wall_now = std::chrono::system_clock::now();
  for (const uint32_t id : ids) {
    if (id == leader.character_id()) {
      continue;
    }
    user::User* member = server.FindUser(id);
    if (member == nullptr || !InSquadLobby(*member, event.squad)) {
      squads.Drop(event.name, id,
                  "You were not in the lobby when your squad started.");
      continue;
    }
    if (event.boss_entry != nullptr) {
      if (const std::optional<game::boss::BossEntryBlock> blocked =
              game::boss::FirstBossEntryBlocked(*member, *event.boss_entry,
                                                false, wall_now)) {
        util::LogInfo("[Squad] {} stays out of {}: {}",
                      ConversationOwner(*member), event.name,
                      BossEntryRefusalName(blocked->refusal));
        TellBossEntryBlocked(leader, *event.boss_entry, *blocked, wall_now);
        squads.Drop(event.name, id,
                    game::boss::BossEntryRefusalText(
                        *event.boss_entry, *blocked,
                        game::boss::BossEntryTextMarkup::kPlain, wall_now));
        continue;
      }
    }
    if (member->Busy(kPartyEntryInFlightBlockers)) {
      util::LogInfo("[Squad] {} stays out of {}: a request is in flight",
                    ConversationOwner(*member), event.name);
      squads.Drop(event.name, id,
                  "You were busy with another request when your squad "
                  "started.");
      continue;
    }
    entering.push_back(member);
  }
  return true;
}

void StartSquadEvent(ChannelServer& server, user::User& leader,
                     const std::string_view name) {
  game::field::FieldManager& manager = server.field_manager();
  script::ScriptEngine& engine = manager.script_engine();
  SquadRegistry& squads = server.squad_registry();
  const script::SquadEvent* event = engine.FindSquadEvent(name);
  if (event == nullptr) {
    util::LogWarn("[Squad] squadStart({}) by {}: the event has no squad", name,
                  ConversationOwner(leader));
    return;
  }
  const std::string title =
      event->boss_entry != nullptr ? event->boss_entry->name : event->name;
  if (const std::optional<SquadRefusal> refused =
          squads.CheckStart(leader, *event)) {
    util::LogInfo("[Squad] {} could not start {}: {}",
                  ConversationOwner(leader), name, SquadRefusalName(*refused));
    TellSquadStartFailed(leader, title, SquadRefusalName(*refused));
    return;
  }
  if (leader.Busy(kPartyEntryInFlightBlockers)) {
    leader.socket().SendPacket(net::packets::message::EvolvingSystemWithName(
        net::packets::message::EvolvingSystemWithNameCode::
            kWorkingOnSomethingElse,
        leader.character_data().character_stat().character_name));
    return;
  }
  std::vector<user::User*> entering;
  if (!DropUnfitSquadMembers(server, leader, *event, entering)) {
    return;
  }
  if (entering.size() < event->squad.min_members) {
    util::LogInfo("[Squad] {} could not start {}: {} of {} members fit",
                  ConversationOwner(leader), name, entering.size(),
                  event->squad.min_members);
    TellSquadStartFailed(leader, title,
                         std::format("it needs {} members who can enter",
                                     event->squad.min_members));
    return;
  }
  std::expected<script::EventScript, script::StartError> loaded =
      engine.LoadEvent(name, ConversationOwner(leader));
  if (!loaded) {
    util::LogWarn("[Squad] the {} event did not load for {}", name,
                  ConversationOwner(leader));
    TellSquadStartFailed(leader, title, "the event is unavailable");
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  game::field::FieldInstanceConfig config = loaded->config;
  auto created = manager.CreateInstance(
      std::move(config),
      std::make_unique<script::EventScriptOwner>(engine, std::move(*loaded)),
      leader.character_id(), now);
  if (!created) {
    util::LogWarn("[Squad] {} not started for {}: {}", name,
                  ConversationOwner(leader),
                  game::field::InstanceCreateErrorName(created.error()));
    TellSquadStartFailed(leader, title, "try again in a moment");
    return;
  }
  game::field::FieldInstance& instance = **created;
  squads.MarkFighting(name, instance.id());
  ScriptTrampoline& trampoline = GetTrampoline(server);
  std::optional<TrampolineScope> scope;
  if (!trampoline.active) {
    scope.emplace(trampoline);
  }
  const std::vector<uint8_t> start_points = SquadStartPoints(instance);
  size_t entered = 0;
  for (size_t index = 0; index < entering.size(); ++index) {
    user::User& member = *entering[index];
    const std::optional<uint8_t> portal =
        start_points.empty()
            ? std::nullopt
            : std::optional(start_points[index % start_points.size()]);
    if (instance.open() && manager.EnterInstance(member, instance, std::nullopt,
                                                 now, false, portal)) {
      ++entered;
      continue;
    }
    util::LogInfo("[Squad] {} (instance {}): {} could not enter", name,
                  instance.id(), ConversationOwner(member));
    squads.Drop(name, member.character_id(),
                "You could not enter with your squad.");
  }
  if (entered == 0) {
    instance.Finish(game::field::FieldInstanceEndReason::kFinished);
    squads.Disband(name, std::format("The {} squad could not enter.", title));
  }
  if (scope) {
    DrainQueue(server, trampoline);
  }
}

bool IsWholePartyInField(const user::User& user) {
  const world::party::PartyMembers& party = user.party().party_members();
  if (party.party_id == 0) {
    return true;
  }
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return false;
  }
  return std::ranges::all_of(
      party.character_ids, [&user, field](const uint32_t member) {
        return member == 0 || member == user.character_id() ||
               field->user_pool().Find(member) != nullptr;
      });
}

void TellWholePartyNeeded(user::User& user) {
  user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
      net::packets::field::TransferFieldReqIgnoredCode::kPartyNotGathered));
}

bool PreparePartyAdmission(const game::field::FieldManager& manager,
                           const user::User& leader,
                           game::field::InstancePartyAdmission& admission,
                           const bool with_party,
                           std::vector<user::User*>& party) {
  const auto& roster = leader.party().party_members();
  const auto* field = leader.field();
  if (field == nullptr || field->instance() != nullptr ||
      field->field_id() != admission.field_id ||
      with_party != (roster.party_id != 0) ||
      (with_party && (roster.leader_id != leader.character_id() ||
                      !roster.FindSlot(leader.character_id())))) {
    return false;
  }
  auto& ids = admission.roster;
  if (with_party) {
    std::ranges::copy_if(roster.character_ids, std::back_inserter(ids),
                         [](const uint32_t cid) { return cid != 0; });
    std::ranges::sort(ids);
  } else {
    ids.push_back(leader.character_id());
  }
  if (std::ranges::adjacent_find(ids) != ids.end()) {
    return false;
  }
  for (const uint32_t cid : ids) {
    user::User* member = field->user_pool().Find(cid);
    const auto* reserved = manager.InstanceOf(cid);
    if (member == nullptr || member->field() != field || member->dead() ||
        member->state() != user::UserState::kInField ||
        member->socket().closing() || member->socket().handler_closed() ||
        std::ranges::any_of(user::kUserActivities,
                            [member](const auto activity) {
                              return member->IsDoing(activity);
                            }) ||
        (reserved != nullptr && reserved->has_fixed_roster()) ||
        member->party().party_members().party_id != roster.party_id ||
        (with_party &&
         (member->party().party_members().leader_id != roster.leader_id ||
          member->party().party_members().character_ids !=
              roster.character_ids))) {
      return false;
    }
    if (member != &leader) {
      party.push_back(member);
    }
  }
  return true;
}

void RollbackPartyAdmission(game::field::FieldInstance& instance,
                            user::User& leader,
                            const game::field::FieldClock::time_point now) {
  instance.Finish(game::field::FieldInstanceEndReason::kFinished);
  for (user::User* member : instance.users()) {
    instance.ExitUser(*member, now);
  }
  while (!instance.members().empty()) {
    instance.RemoveMember(instance.members().back());
  }
  TellWholePartyNeeded(leader);
}

user::ItemDelta EventEntryItemLoss(
    const game::field::InstanceEntryItem& entry_item) {
  return user::ItemDelta{.item_id = entry_item.item_id,
                         .count = -entry_item.count};
}

bool LeaderHoldsEventEntryItem(
    const user::User& leader,
    const game::field::InstanceEntryItem& entry_item) {
  const user::ItemDelta loss = EventEntryItemLoss(entry_item);
  return !leader.inventory().CanExchangeItems(std::span(&loss, 1)).has_value();
}

void TellEventEntryItemMissing(
    user::User& leader, const game::field::InstanceEntryItem& entry_item) {
  leader.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem,
      std::format("You need {} {} to enter.", entry_item.count,
                  wz::StringInfo::Get().GetItemName(entry_item.item_id))));
}

void TakeEventEntryItem(user::User& leader,
                        const game::field::InstanceEntryItem& entry_item,
                        const std::string_view event_name,
                        const game::field::InstanceId instance_id) {
  const user::ItemDelta loss = EventEntryItemLoss(entry_item);
  if (leader.inventory()
          .ExchangeItems(std::span(&loss, 1), 0, true)
          .has_value()) {
    util::LogError(
        "[Script] event {} (instance {}): {} entered without losing {} x{}",
        event_name, instance_id, ConversationOwner(leader), entry_item.item_id,
        entry_item.count);
  }
}

}  // namespace

bool HasOpenConversation(ChannelServer& server, const user::User& user) {
  return user.conversation().handle() &&
         server.field_manager().script_engine().IsOpen(
             *user.conversation().handle());
}

script::ConversationStart MakeScriptStart(ChannelServer& server,
                                          const script::ScriptType type,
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
  start.on_close = [&server, character_id = user.character_id()](
                       const script::ConversationEnd& end) {
    OnScriptClosed(server, character_id, end);
  };
  return start;
}

void FinishScriptStep(ChannelServer& server, user::User& user,
                      const script::ConversationHandle handle) {
  ScriptTrampoline& trampoline = GetTrampoline(server);
  std::string source_script = std::exchange(trampoline.last_script, {});
  script::ScriptEngine& engine = server.field_manager().script_engine();
  if (engine.IsOpen(handle)) {
    user.conversation().set_conversation(handle);
  } else {
    user.conversation().clear_conversation();
  }
  std::optional<script::EndedAction> ended = engine.TakeEndAction(handle);
  if (!ended) {
    return;
  }
  if (ended->from_portal && IsTransferAction(ended->action)) {
    user.conversation().PlayPortalSe();
  }
  EnqueueContinuation(trampoline,
                      ScriptTrampoline::PendingEndAction{
                          .user = CaptureUser(user),
                          .action = std::move(ended->action),
                          .source_script = std::move(source_script)});
  if (!trampoline.active) {
    const TrampolineScope scope(trampoline);
    DrainQueue(server, trampoline);
  }
}

bool StartEvent(ChannelServer& server, user::User& user,
                const std::string_view name,
                const std::optional<int32_t> field_id, const bool with_party,
                const EventStartOptions& options) {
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
  const bool shared_room = loaded->config.shared_room.has_value();
  if ((options.shared_room && !shared_room) ||
      (shared_room && manager.FindSharedRoom(name) != nullptr)) {
    util::LogWarn(
        "[Script] event {} refused for {}: {}", name, ConversationOwner(user),
        shared_room ? "its shared room is open, join it with enterSharedRoom"
                    : "it has no sharedRoom");
    engine.ReleaseEvent(*loaded);
    return false;
  }
  const game::boss::BossEntryGroup* boss_entry = loaded->config.boss_entry;
  const std::string_view leader_name =
      user.character_data().character_stat().character_name;
  if (boss_entry != nullptr && with_party && !IsWholePartyInField(user)) {
    util::LogInfo("[BossEntry] {} refused {}: a party member is not in the map",
                  leader_name, boss_entry->key);
    TellWholePartyNeeded(user);
    engine.ReleaseEvent(*loaded);
    return false;
  }
  std::vector<user::User*> party;
  game::field::FieldInstanceConfig config = loaded->config;
  const bool whole_party = config.whole_party_at_entry.has_value();
  if (whole_party &&
      (field_id.has_value() ||
       !PreparePartyAdmission(manager, user, *config.whole_party_at_entry,
                              with_party, party))) {
    TellWholePartyNeeded(user);
    engine.ReleaseEvent(*loaded);
    return false;
  }
  if (options.prepared != nullptr && config.party_quest == nullptr) {
    engine.ReleaseEvent(*loaded);
    return false;
  }
  if (config.party_quest != nullptr) {
    if (config.party_quest->prepared_entry != (options.prepared != nullptr) ||
        (options.prepared != nullptr && !with_party)) {
      engine.ReleaseEvent(*loaded);
      return false;
    }
    std::optional<game::field::PartyQuestAdmission> admission;
    if (with_party) {
      auto checked = game::field::CheckPartyQuestEntry(
          *config.party_quest, user, manager,
          {.ignore_daily = options.ignore_daily,
           .ignore_entry_field = options.stage.has_value()});
      if (!checked) {
        util::LogInfo(
            "[Script] event {} refused for {}: {} {}", name,
            ConversationOwner(user),
            game::field::PartyQuestRefusalName(checked.error().refusal),
            checked.error().name);
        user.socket().SendPacket(net::packets::user::UserChatMsg(
            net::packets::user::ChatLogType::kSystem,
            game::field::PartyQuestBlockText(checked.error())));
        engine.ReleaseEvent(*loaded);
        return false;
      }
      admission = *checked;
    }
    config.party_quest_start = game::field::PartyQuestStart{
        .party_id = user.party().party_members().party_id,
        .leader_id = user.party().party_members().leader_id,
        .mob_level = admission ? admission->mob_level
                               : user.character_data().character_stat().level,
        .charge_daily = with_party && !options.ignore_daily,
        .options = {},
        .practice = options.practice};
    if (const PreparedPartyQuestEntry* prepared = options.prepared) {
      config.party_quest_start.options.assign(prepared->options.begin(),
                                              prepared->options.end());
      config.party_quest_start.mob_level = prepared->mob_level;
      config.party_quest_start.leader_id = user.character_id();
    }
    if (const game::field::Field* entry = user.field();
        config.party_quest->return_to_entry_field && entry != nullptr &&
        std::ranges::contains(config.party_quest->entry_fields,
                              entry->field_id())) {
      config.return_field = entry->field_id();
    }
    if (admission && !whole_party) {
      for (user::User* member : admission->users().subspan(1)) {
        party.push_back(member);
      }
    }
  } else if (with_party && !whole_party) {
    game::boss::ForEachPartyMemberInField(
        user, [&party](user::User& member) { party.push_back(&member); });
  }
  config.creator_mob_level = user.character_data().character_stat().level;
  if (boss_entry != nullptr) {
    const std::chrono::system_clock::time_point wall_now =
        std::chrono::system_clock::now();
    if (const std::optional<game::boss::BossEntryBlock> blocked =
            game::boss::FirstBossEntryBlocked(user, *boss_entry, with_party,
                                              wall_now)) {
      util::LogInfo(
          "[BossEntry] {} refused {}: {} {}", leader_name, boss_entry->key,
          blocked->user->character_data().character_stat().character_name,
          BossEntryRefusalName(blocked->refusal));
      TellBossEntryBlocked(user, *boss_entry, *blocked, wall_now);
      engine.ReleaseEvent(*loaded);
      return false;
    }
    if (const user::User* busy = FirstInFlightMember(user, party)) {
      const std::string_view busy_name =
          busy->character_data().character_stat().character_name;
      util::LogInfo("[BossEntry] {} refused {}: {} has a request in flight",
                    leader_name, boss_entry->key, busy_name);
      user.socket().SendPacket(net::packets::message::EvolvingSystemWithName(
          net::packets::message::EvolvingSystemWithNameCode::
              kWorkingOnSomethingElse,
          busy_name));
      engine.ReleaseEvent(*loaded);
      return false;
    }
  }
  constexpr int32_t kEventTicketCount = 1;
  const std::optional<game::field::InstanceEntryItem> entry_item =
      options.entry_item_id != 0
          ? std::optional(game::field::InstanceEntryItem{
                .item_id = options.entry_item_id, .count = kEventTicketCount})
          : config.entry_item;
  if (entry_item && !LeaderHoldsEventEntryItem(user, *entry_item)) {
    util::LogInfo("[Script] event {} refused for {}: no {} x{} to enter", name,
                  ConversationOwner(user), entry_item->item_id,
                  entry_item->count);
    TellEventEntryItemMissing(user, *entry_item);
    engine.ReleaseEvent(*loaded);
    return false;
  }
  const bool party_quest = config.party_quest != nullptr;
  auto created = manager.CreateInstance(
      std::move(config),
      std::make_unique<script::EventScriptOwner>(engine, std::move(*loaded)),
      user.character_id(), now);
  if (!created) {
    util::LogWarn("[Script] event {} not started for {}: {}", name,
                  ConversationOwner(user),
                  game::field::InstanceCreateErrorName(created.error()));
    if (party_quest || !whole_party) {
      game::field::PartyQuestRefusal refusal =
          game::field::PartyQuestRefusal::kUnavailable;
      if (created.error() == game::field::InstanceCreateError::kTooMany) {
        refusal = game::field::PartyQuestRefusal::kChannelFull;
      } else if (created.error() ==
                 game::field::InstanceCreateError::kTooFast) {
        refusal = game::field::PartyQuestRefusal::kTooFast;
      }
      user.socket().SendPacket(net::packets::user::UserChatMsg(
          net::packets::user::ChatLogType::kSystem,
          game::field::PartyQuestBlockText({.refusal = refusal, .name = {}})));
    } else {
      user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
          net::packets::field::TransferFieldReqIgnoredCode::kCannotGoThere));
    }
    return false;
  }
  game::field::FieldInstance& instance = **created;
  ScriptTrampoline& trampoline = GetTrampoline(server);
  std::optional<TrampolineScope> scope;
  if (!trampoline.active) {
    scope.emplace(trampoline);
  }
  const bool prepared_entry = options.prepared != nullptr;
  if (!manager.EnterInstance(user, instance, field_id, now, prepared_entry)) {
    util::LogWarn(
        "[Script] event {} (instance {}): {} could not enter field "
        "{}",
        name, instance.id(), ConversationOwner(user),
        field_id.value_or(instance.entry_field_id()));
    if (whole_party) {
      RollbackPartyAdmission(instance, user, now);
    } else {
      instance.Finish(game::field::FieldInstanceEndReason::kFinished);
    }
    return false;
  }
  bool whole_party_entered = true;
  for (user::User* member : party) {
    if (member->Busy(kPartyEntryInFlightBlockers)) {
      whole_party_entered = false;
      util::LogInfo(
          "[Script] event {} (instance {}): party member {} stayed out with "
          "a request in flight",
          name, instance.id(), member->character_id());
      continue;
    }
    if (!manager.EnterInstance(*member, instance, field_id, now,
                               prepared_entry)) {
      whole_party_entered = false;
      util::LogInfo(
          "[Script] event {} (instance {}): party member {} stayed "
          "out",
          name, instance.id(), member->character_id());
    }
  }
  if (whole_party &&
      (!whole_party_entered || !instance.open() ||
       !std::ranges::all_of(
           instance.admission_roster(), [&instance](const uint32_t cid) {
             const auto* member = instance.FindUser(cid);
             return member != nullptr && !member->socket().closing();
           }))) {
    RollbackPartyAdmission(instance, user, now);
    return false;
  }
  if (const PreparedPartyQuestEntry* prepared = options.prepared) {
    if (!whole_party_entered || !instance.open() || !prepared->consume()) {
      if (whole_party) {
        RollbackPartyAdmission(instance, user, now);
      } else {
        instance.Finish(game::field::FieldInstanceEndReason::kFinished);
      }
      return false;
    }
    const auto wall_now = std::chrono::system_clock::now();
    const auto* run = instance.party_quest();
    run->CommitAdmission(instance, user, wall_now);
    for (user::User* member : party) {
      run->CommitAdmission(instance, *member, wall_now);
    }
  }
  if (whole_party) {
    const auto wall_now = std::chrono::system_clock::now();
    for (const uint32_t cid : instance.members()) {
      if (user::User* member = instance.FindUser(cid)) {
        if (boss_entry != nullptr) {
          game::boss::CountBossEntry(*member, *boss_entry, wall_now);
        }
        if (const auto* run = instance.party_quest();
            run != nullptr && !prepared_entry) {
          run->CommitAdmission(instance, *member, wall_now);
        }
      }
    }
  }
  if (entry_item) {
    TakeEventEntryItem(user, *entry_item, name, instance.id());
  }
  if (game::field::PartyQuestRun* run = instance.party_quest()) {
    if (options.stage) {
      run->JumpToStage(instance, *options.stage - 1, now);
    }
    if (with_party) {
      run->CheckMemberCountAfterEntry(instance, now);
    }
  }
  if (scope) {
    DrainQueue(server, trampoline);
  }
  return true;
}

void StartNpcConversation(ChannelServer& server, user::User& user,
                          const int32_t template_id) {
  const std::vector<std::string> names = script::NpcScriptNames(
      template_id, wz::NpcInfo::Get().GetNpcTemplate(template_id),
      script::ScriptDate(std::chrono::system_clock::now()));
  for (const std::string& name : names) {
    script::ConversationStart start =
        MakeScriptStart(server, script::ScriptType::kNpc, name, user);
    start.npc = script::ScriptSpeaker{.template_id = template_id};
    const auto started = StartTrackedScript(server, std::move(start));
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
  script::ConversationStart fallback = MakeScriptStart(
      server, script::ScriptType::kNpc, kNpcFallbackScript, user);
  fallback.npc = script::ScriptSpeaker{.template_id = template_id};
  if (const auto started = StartTrackedScript(server, std::move(fallback))) {
    FinishScriptStep(server, user, *started);
  }
}

void RunFieldEnterScripts(ChannelServer& server, user::User& user) {
  const game::field::Field* field = user.field();
  if (field == nullptr || HasOpenConversation(server, user) ||
      !field->runs_field_scripts()) {
    return;
  }
  const wz::FieldTemplate& data = field->field_template();
  const bool run_first = field->user_pool().users().size() == 1 &&
                         !data.on_first_user_enter().empty();
  const bool run_enter = !data.on_user_enter().empty();
  if (!run_first && !run_enter) {
    return;
  }
  ScriptTrampoline& trampoline = GetTrampoline(server);
  const ScriptTrampoline::TrackedUser tracked = CaptureUser(user);
  const game::field::FieldKey field_key = field->key();
  const uint8_t user_field_key = user.field_key();
  if (run_first) {
    EnqueueContinuation(trampoline,
                        ScriptTrampoline::PendingFieldScript{
                            .user = tracked,
                            .field_key = field_key,
                            .user_field_key = user_field_key,
                            .name = std::string(data.on_first_user_enter())});
  }
  if (run_enter) {
    EnqueueContinuation(trampoline,
                        ScriptTrampoline::PendingFieldScript{
                            .user = tracked,
                            .field_key = field_key,
                            .user_field_key = user_field_key,
                            .name = std::string(data.on_user_enter())});
  }
  if (!trampoline.active) {
    const TrampolineScope scope(trampoline);
    DrainQueue(server, trampoline);
  }
}

bool RunNamedFieldScript(ChannelServer& server, user::User& user,
                         const std::string_view name) {
  const game::field::Field* field = user.field();
  if (field == nullptr || name.empty() || HasOpenConversation(server, user)) {
    return false;
  }
  ScriptTrampoline& trampoline = GetTrampoline(server);
  EnqueueContinuation(trampoline, ScriptTrampoline::PendingFieldScript{
                                      .user = CaptureUser(user),
                                      .field_key = field->key(),
                                      .user_field_key = user.field_key(),
                                      .name = std::string(name)});
  if (!trampoline.active) {
    const TrampolineScope scope(trampoline);
    DrainQueue(server, trampoline);
  }
  return true;
}

void EndDirectionNode(user::User& user, const uint8_t node,
                      const uint8_t field_key) {
  user::DirectionState& state = user.conversation().direction_state();
  if (!state.IsPendingNode(node) || user.field() == nullptr ||
      user.field_key() != field_key) {
    return;
  }
  state.pending_node.reset();
  user.socket().SendPacket(net::packets::user::InCurNodeEventEnd());
}

void RunDirectionNodeScript(ChannelServer& server, user::User& user,
                            const std::string_view name, const uint8_t node) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const uint8_t field_key = user.field_key();
  user.conversation().direction_state().pending_node =
      user::PendingDirectionNode{.node = node, .deferred = std::nullopt};
  user.conversation().clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(server, script::ScriptType::kField, name, user);
  start.field = script::Field{.field_id = field->field_id()};
  start.direction_scene = true;
  start.on_close = [&server, tracked = CaptureUser(user), node,
                    field_key](const script::ConversationEnd& end) {
    std::shared_ptr<user::User> keep;
    user::User* resolved = tracked.Resolve(keep);
    if (IsUserUnavailable(resolved)) {
      return;
    }
    EndDirectionNode(*resolved, node, field_key);
    OnScriptClosed(server, resolved->character_id(), end);
  };
  const auto started = StartTrackedScript(server, std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] direction node {} of field {} has no script, add "
          "scripts/field/{}.luau ({})",
          node, field->field_id(), name, ConversationOwner(user));
    }
    EndDirectionNode(user, node, field_key);
    return;
  }
  FinishScriptStep(server, user, *started);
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
  user.conversation().clear_conversation();
  script::ConversationStart start = MakeScriptStart(
      server, script::ScriptType::kReactor, reactor->action(), user);
  start.reactor = script::Reactor{.template_id = template_id,
                                  .object_id = hit.object_id,
                                  .x = hit.x,
                                  .y = hit.y};
  const auto started = StartTrackedScript(server, std::move(start));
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

void RunMobScript(ChannelServer& server, user::User& user,
                  const int32_t template_id) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  if (HasOpenConversation(server, user)) {
    util::LogInfo("[Script] mob {} script not run: {} is in a conversation",
                  template_id, ConversationOwner(user));
    return;
  }
  user.conversation().clear_conversation();
  script::ConversationStart start = MakeScriptStart(
      server, script::ScriptType::kMob, std::to_string(template_id), user);
  start.field = script::Field{.field_id = field->field_id()};
  const auto started = StartTrackedScript(server, std::move(start));
  if (!started) {
    return;
  }
  FinishScriptStep(server, user, *started);
}

bool RunNamedNpcScript(ChannelServer& server, user::User& user,
                       const std::string_view name,
                       const int32_t speaker_template_id) {
  if (HasOpenConversation(server, user)) {
    return false;
  }
  user.conversation().clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(server, script::ScriptType::kNpc, name, user);
  start.npc = script::ScriptSpeaker{.template_id = speaker_template_id};
  const auto started = StartTrackedScript(server, std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo("[Script] add scripts/npc/{}.luau ({})", name,
                    ConversationOwner(user));
    }
    return false;
  }
  FinishScriptStep(server, user, *started);
  return true;
}

bool RunItemScript(ChannelServer& server, user::User& user,
                   const int16_t position, const int32_t item_id) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || item->spec_script().empty() ||
      HasOpenConversation(server, user)) {
    return false;
  }
  user.conversation().clear_conversation();
  script::ConversationStart start = MakeScriptStart(
      server, script::ScriptType::kItem, item->spec_script(), user);
  start.npc = script::ScriptSpeaker{.template_id = item->spec_npc()};
  start.item = script::Item{.item_id = item_id, .position = position};
  const auto started = StartTrackedScript(server, std::move(start));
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

bool RunLotteryItemScript(ChannelServer& server, user::User& user,
                          const int16_t position, const int32_t item_id) {
  if (HasOpenConversation(server, user)) {
    return false;
  }
  user.conversation().clear_conversation();
  const std::string name = std::format("lottery_{}", item_id);
  script::ConversationStart start =
      MakeScriptStart(server, script::ScriptType::kItem, name, user);
  start.item = script::Item{.item_id = item_id, .position = position};
  const auto started = StartTrackedScript(server, std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] box {} has no table, add scripts/item/{}.luau ({})",
          item_id, name, ConversationOwner(user));
    }
    return false;
  }
  FinishScriptStep(server, user, *started);
  return true;
}

bool RunPetLifeScript(ChannelServer& server, user::User& user,
                      const int16_t position) {
  const game::item::ItemSlot* slot = user.character_data().GetItem(
      game::inventory::InventoryType::kCash, position);
  const wz::ItemTemplate* premium =
      wz::ItemInfo::Get().GetItem(game::constants::kPremiumWaterOfLifeItemId);
  if (slot == nullptr || premium == nullptr ||
      HasOpenConversation(server, user)) {
    return false;
  }
  user.conversation().clear_conversation();
  script::ConversationStart start = MakeScriptStart(
      server, script::ScriptType::kItem, premium->spec_script(), user);
  start.npc = script::ScriptSpeaker{.template_id = premium->spec_npc()};
  start.item = script::Item{.item_id = game::item::Base(*slot).item_id,
                            .position = position};
  const auto started = StartTrackedScript(server, std::move(start));
  if (!started) {
    return false;
  }
  FinishScriptStep(server, user, *started);
  return true;
}

bool RunNpcSpeechScript(ChannelServer& server, user::User& user,
                        const uint16_t quest_id, const int32_t npc_template_id,
                        const std::string_view name) {
  if (name.empty() || HasOpenConversation(server, user)) {
    return false;
  }
  user.conversation().clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(server, script::ScriptType::kQuest, name, user);
  start.npc = script::ScriptSpeaker{.template_id = npc_template_id};
  start.quest = script::Quest{.quest_id = quest_id};
  const auto started = StartTrackedScript(server, std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] quest {} npcSpeech has no script, add "
          "scripts/quest/{}.luau ({})",
          quest_id, name, ConversationOwner(user));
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
  user.conversation().clear_conversation();
  script::ConversationStart start =
      MakeScriptStart(server, script::ScriptType::kQuest, name, user);
  start.npc = script::ScriptSpeaker{.template_id = npc_template_id};
  start.quest = script::Quest{.quest_id = static_cast<uint16_t>(quest_id)};
  const auto started = StartTrackedScript(server, std::move(start));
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

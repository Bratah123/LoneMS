#ifndef LONEMS_SCRIPT_CONVERSATION_H_
#define LONEMS_SCRIPT_CONVERSATION_H_

#include <lua.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "net/packet.h"
#include "script/binding/field.h"
#include "script/binding/item.h"
#include "script/binding/portal.h"
#include "script/binding/quest.h"
#include "script/binding/reactor.h"
#include "script/script_message.h"
#include "script/script_type.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::gachapon {
enum class GachaponTab : uint8_t;
}  // namespace lonems::game::gachapon

namespace lonems::game::field {
class FieldInstance;
enum class DojangMode : uint8_t;
}  // namespace lonems::game::field

namespace lonems::script {

struct ConversationHandle {
  uint32_t index = 0;
  uint32_t generation = 0;

  friend bool operator==(const ConversationHandle&,
                         const ConversationHandle&) = default;
};

struct WarpAction {
  int32_t field_id = 0;
  std::variant<std::monostate, int32_t, std::string> portal;
};

// npc:openShop. No shop id opens the shop of the conversation's NPC
struct OpenShopAction {
  int32_t npc_template_id = 0;
  std::optional<int32_t> shop_id;
};

// npc:openTrunk. Opens the storage of the conversation's NPC
struct OpenTrunkAction {
  int32_t npc_template_id = 0;
};

// npc:openStoreBank. Opens Fredrick's dialog for the account's closed store
struct OpenStoreBankAction {
  int32_t npc_template_id = 0;
};

// No tab shows the tabs of the held tickets
struct OpenGachaponAction {
  std::optional<game::gachapon::GachaponTab> tab;
};

// user:openNpc. Starts that NPC's conversation as if the user clicked it
struct NpcTalkAction {
  int32_t npc_template_id = 0;
};

// user:startEvent. Creates an instance running scripts/event/<name> and
// warps the user into it, at field_id or the event's entry field
struct EventStartAction {
  std::string name;
  std::optional<int32_t> field_id;
  // Party members standing in the user's field enter with it
  bool with_party = false;
  // A party quest starts at this 1-based stage, 0 at its first
  int32_t stage = 0;
  // A party quest's rules run it as a practice run
  bool practice = false;
  // One of it is taken from the user once inside, 0 for the event's own
  int32_t entry_item_id = 0;
  bool shared_room = false;
  // user:squadStart: the user's squad enters, spread over the start points
  bool squad = false;
};

struct EnterDojangAction {
  game::field::DojangMode mode;
};

struct LeaveDojangAction {};
// The running encounter of the instance routes the portal the script ran for
struct EncounterPortalAction {
  const wz::Portal* portal;
  uint32_t instance_id;
  uint8_t field_key;
};
struct LeaveInstanceAction {
  uint32_t instance_id;
};
struct DojangNextFloorAction {};
struct StartMerchantUnionVoyageAction {};
struct RetreatVoyageAction {};

struct DropCashItemAction {
  int32_t item_id;
  int32_t position;
  int64_t sn;
  int32_t count;
};

struct RenameAction {
  std::string name;
  int32_t donation_cost;
};

using EndAction =
    std::variant<WarpAction, OpenShopAction, OpenTrunkAction,
                 OpenStoreBankAction, OpenGachaponAction, NpcTalkAction,
                 EventStartAction, EnterDojangAction, LeaveDojangAction,
                 DojangNextFloorAction, StartMerchantUnionVoyageAction,
                 RetreatVoyageAction, DropCashItemAction, EncounterPortalAction,
                 LeaveInstanceAction, RenameAction>;

// What a conversation that closed by yielding an action asked for
struct EndedAction {
  EndAction action;
  // A portal script asked. The client plays no portal sound for those
  bool from_portal = false;
};

using ConversationSink = std::move_only_function<void(const net::OutPacket&)>;
struct ConversationEnd {
  ConversationHandle handle;
  // An error, a timeout, a refused answer or Esc stopped the script early
  bool aborted = false;
  // The script drove an in-game direction scene
  bool direction_scene = false;
};

// Runs once when the conversation closes, whichever way it ends
using ConversationClosed =
    std::move_only_function<void(const ConversationEnd&)>;

struct ConversationStart {
  ScriptType type = ScriptType::kNpc;
  std::string name;
  std::optional<ScriptSpeaker> npc;
  user::User* user = nullptr;
  std::optional<Quest> quest;
  std::optional<Portal> portal;
  std::optional<Item> item;
  std::optional<Reactor> reactor;
  std::optional<Field> field;
  ConversationSink sink;
  std::string owner;
  ConversationClosed on_close;
  // Started inside a scene, such as a direction node's EventQ script
  bool direction_scene = false;
};

struct SayPage {
  ScriptSpeaker speaker;
  Say say;
};

struct Conversation {
  struct Closed {};
  struct Running {};
  // Waits for the player with no deadline, as long as the client shows it
  struct AwaitingDialog {
    ScriptMessage message;
  };
  // An LP 640 ask, answered on CP 136 type 19 or 37 instead of a dialog
  struct AwaitingDirection {
    DirectionMessage message;
    std::chrono::steady_clock::time_point deadline;
  };
  // npc:openShop, user:warp and the rest yield with the action to run
  struct Ending {
    EndAction action;
  };
  using Phase =
      std::variant<Closed, Running, AwaitingDialog, AwaitingDirection, Ending>;

  uint32_t index = 0;
  uint32_t generation = 0;
  Phase phase;
  lua_State* thread = nullptr;
  int thread_ref = LUA_NOREF;
  std::string path;
  std::string owner;
  user::User* user = nullptr;
  ConversationSink sink;
  ConversationClosed on_close;
  bool direction_scene = false;
  bool field_entry = false;
  const wz::Portal* source_portal = nullptr;
  std::vector<SayPage> pages;
  size_t page = 0;
  // Set while an event hook runs, which shows no dialog and ends nothing
  game::field::FieldInstance* instance = nullptr;
  int event_state_ref = LUA_NOREF;

  [[nodiscard]] bool open() const {
    return !std::holds_alternative<Closed>(phase);
  }
  [[nodiscard]] bool running() const {
    return std::holds_alternative<Running>(phase);
  }
  [[nodiscard]] bool awaiting_answer() const {
    return std::holds_alternative<AwaitingDialog>(phase) ||
           std::holds_alternative<AwaitingDirection>(phase);
  }
  // Only a direction ask times out, nullopt for a dialog or no ask
  [[nodiscard]] std::optional<std::chrono::steady_clock::time_point>
  ask_deadline() const {
    if (const auto* direction = std::get_if<AwaitingDirection>(&phase)) {
      return direction->deadline;
    }
    return std::nullopt;
  }
};

[[nodiscard]] Conversation* RunningConversation(lua_State* thread);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_CONVERSATION_H_

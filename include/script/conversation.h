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

namespace lonems::game::field {
class FieldInstance;
}  // namespace lonems::game::field

namespace lonems::script {

struct ConversationHandle {
  uint32_t index = 0;
  uint32_t generation = 0;

  friend bool operator==(const ConversationHandle&,
                         const ConversationHandle&) = default;
};

enum class ConversationState : uint8_t {
  kClosed,
  kRunning,
  kAwaitingAnswer,
  kEnding,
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
};

using EndAction = std::variant<WarpAction, OpenShopAction, OpenTrunkAction,
                               NpcTalkAction, EventStartAction>;

using ConversationSink = std::move_only_function<void(const net::OutPacket&)>;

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
};

struct SayPage {
  ScriptSpeaker speaker;
  Say say;
};

struct Conversation {
  uint32_t index = 0;
  uint32_t generation = 0;
  ConversationState state = ConversationState::kClosed;
  lua_State* thread = nullptr;
  int thread_ref = LUA_NOREF;
  std::string path;
  std::string owner;
  user::User* user = nullptr;
  ConversationSink sink;
  std::optional<ScriptMessage> pending;
  std::vector<SayPage> pages;
  size_t page = 0;
  size_t page_count = 0;
  std::string dialog_scratch;
  std::chrono::steady_clock::time_point deadline;
  std::optional<EndAction> end_action;
  // Set while an event hook runs, which shows no dialog and ends nothing
  game::field::FieldInstance* instance = nullptr;
  int event_state_ref = LUA_NOREF;

  void Reset() {
    static constexpr size_t kMaxRetainedTextCapacity = 1024;
    state = ConversationState::kClosed;
    thread = nullptr;
    thread_ref = LUA_NOREF;
    if (path.capacity() > kMaxRetainedTextCapacity) {
      path = {};
    } else {
      path.clear();
    }
    if (owner.capacity() > kMaxRetainedTextCapacity) {
      owner = {};
    } else {
      owner.clear();
    }
    user = nullptr;
    sink = {};
    pending.reset();
    for (size_t i = 0; i < page_count; ++i) {
      SayPage& entry = pages[i];
      entry.speaker = {};
      entry.say.prev = false;
      entry.say.next = false;
      if (entry.say.text.capacity() > kMaxRetainedTextCapacity) {
        entry.say.text = {};
      } else {
        entry.say.text.clear();
      }
    }
    page = 0;
    page_count = 0;
    if (dialog_scratch.capacity() > kMaxRetainedTextCapacity) {
      dialog_scratch = {};
    } else {
      dialog_scratch.clear();
    }
    deadline = {};
    end_action.reset();
    instance = nullptr;
    event_state_ref = LUA_NOREF;
  }
};

[[nodiscard]] Conversation* RunningConversation(lua_State* thread);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_CONVERSATION_H_

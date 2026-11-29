#ifndef LONEMS_SERVER_CHANNEL_SCRIPT_CONVERSATION_H_
#define LONEMS_SERVER_CHANNEL_SCRIPT_CONVERSATION_H_

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>

#include "script/conversation.h"
#include "script/script_type.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
struct ReactorHitResult;
}  // namespace lonems::game::field

namespace lonems::server {

class ChannelServer;

enum class QuestScriptPhase : uint8_t {
  kStart,
  kEnd,
};

[[nodiscard]] bool HasOpenConversation(ChannelServer& server,
                                       const user::User& user);

// Closing a scene script early releases its direction modes
[[nodiscard]] script::ConversationStart MakeScriptStart(ChannelServer& server,
                                                        script::ScriptType type,
                                                        std::string_view name,
                                                        user::User& user);

void FinishScriptStep(ChannelServer& server, user::User& user,
                      script::ConversationHandle handle);

// CP 269: both waters run the one Premium Water of Life script
[[nodiscard]] bool RunPetLifeScript(ChannelServer& server, user::User& user,
                                    int16_t position);

void StartNpcConversation(ChannelServer& server, user::User& user,
                          int32_t template_id);

// scripts/npc/<name> spoken by the speaker NPC. False when none started
bool RunNamedNpcScript(ChannelServer& server, user::User& user,
                       std::string_view name, int32_t speaker_template_id);

// Map.wz info/onFirstUserEnter (the field's only user) then onUserEnter
void RunFieldEnterScripts(ChannelServer& server, user::User& user);
bool RunNamedFieldScript(ChannelServer& server, user::User& user,
                         std::string_view name);

// A Map.wz directionInfo EventQ field script. LP 410 follows its end
void RunDirectionNodeScript(ChannelServer& server, user::User& user,
                            std::string_view name, uint8_t node);
// LP 410 for the node, unless its script already sent it or the user left
void EndDirectionNode(user::User& user, uint8_t node, uint8_t field_key);

// The reactor's Reactor.wz action script, once the user destroyed it
void RunReactorScript(ChannelServer& server, user::User& user,
                      const game::field::ReactorHitResult& hit);

// scripts/mob/<template id>, for one killer of that mob
void RunMobScript(ChannelServer& server, user::User& user, int32_t template_id);

// The position a runOnPickup item's script gets: the item is in no slot
inline constexpr int16_t kNoItemPosition = 0;

// The item's Item.wz spec/script, spoken by spec/npc. False when none started
bool RunItemScript(ChannelServer& server, user::User& user, int16_t position,
                   int32_t item_id);
// scripts/item/lottery_<item id>, a CP 263 box's table. False when none started
bool RunLotteryItemScript(ChannelServer& server, user::User& user,
                          int16_t position, int32_t item_id);

struct PreparedPartyQuestEntry {
  std::span<const int32_t> options;
  int32_t mob_level = 1;
  std::function<bool()> consume;
};

struct EventStartOptions {
  // A party quest's daily count is neither checked nor charged
  bool ignore_daily = false;
  // A party quest starts at this 1-based stage
  std::optional<int32_t> stage;
  const PreparedPartyQuestEntry* prepared = nullptr;
  // PartyQuestStart::practice for the party quest's rules
  bool practice = false;
  // One of it is taken from the requester once inside, 0 for the event's own
  int32_t entry_item_id = 0;
  bool shared_room = false;
};

// A party quest event checks admission unless with_party is false
bool StartEvent(ChannelServer& server, user::User& user, std::string_view name,
                std::optional<int32_t> field_id, bool with_party,
                const EventStartOptions& options = {});

// A Check.img npcSpeech script entry: scripts/quest/<name> spoken by the NPC
bool RunNpcSpeechScript(ChannelServer& server, user::User& user,
                        uint16_t quest_id, int32_t npc_template_id,
                        std::string_view name);

// True when a WZ quest script took the request. Skip the normal flow then
[[nodiscard]] bool StartQuestScript(ChannelServer& server, user::User& user,
                                    int32_t npc_template_id, int32_t quest_id,
                                    QuestScriptPhase phase);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_SCRIPT_CONVERSATION_H_

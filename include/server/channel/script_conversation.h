#ifndef LONEMS_SERVER_CHANNEL_SCRIPT_CONVERSATION_H_
#define LONEMS_SERVER_CHANNEL_SCRIPT_CONVERSATION_H_

#include <cstdint>
#include <string_view>

#include "script/conversation.h"
#include "script/script_type.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::server {

class ChannelServer;

enum class QuestScriptPhase : uint8_t {
  kStart,
  kEnd,
};

[[nodiscard]] bool HasOpenConversation(ChannelServer& server,
                                       const user::User& user);

[[nodiscard]] script::ConversationStart MakeScriptStart(script::ScriptType type,
                                                        std::string_view name,
                                                        user::User& user);

void FinishScriptStep(ChannelServer& server, user::User& user,
                      script::ConversationHandle handle);

void StartNpcConversation(ChannelServer& server, user::User& user,
                          int32_t template_id);

// Map.wz info/onFirstUserEnter (the field's only user) then onUserEnter
void RunFieldEnterScripts(ChannelServer& server, user::User& user);

// True when a WZ quest script took the request. Skip the normal flow then
[[nodiscard]] bool StartQuestScript(ChannelServer& server, user::User& user,
                                    int32_t npc_template_id, int32_t quest_id,
                                    QuestScriptPhase phase);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_SCRIPT_CONVERSATION_H_

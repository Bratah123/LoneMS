#include <chrono>
#include <cstdint>
#include <string_view>

#include "game/character/character_data.h"
#include "game/constants/instance/black_heaven_constants.h"
#include "game/field/field.h"
#include "game/quest/quest_demand.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rate_limit.h"
#include "util/time.h"
#include "wz/quest_info.h"

namespace lonems::server {

namespace {

namespace constants = game::constants;

constexpr std::chrono::seconds kBlockbusterRefusalLogInterval{1};

void RefuseBlockbuster(const ChannelServer& server, const user::User& user,
                       const std::string_view reason) {
  thread_local util::CharacterLogThrottle throttle{
      kBlockbusterRefusalLogInterval};
  if (!throttle.Allow(user.character_id(), std::chrono::steady_clock::now())) {
    return;
  }
  util::LogInfo("[Blockbuster] [{}] {} act request dropped: {}", server.name(),
                user.character_id(), reason);
}

bool IsInBlockbusterHub(const user::User& user) {
  const game::field::Field* field = user.field();
  return field != nullptr && field->instance() == nullptr &&
         field->field_id() == constants::kBlockbusterHubField;
}

bool StartBlockbusterAct(user::User& user, const wz::QuestTemplate& quest) {
  const int64_t now = util::NowUnixMillis();
  const game::quest::QuestDemandContext context{
      .character = user.character_data(),
      .npc_template_id = constants::kBlockbusterActNpc,
      .field_id = user.field()->field_id(),
      .now = now,
      .temporary_stats = &user.buffs().temporary_stats()};
  if (!game::quest::CheckStartDemand(quest, context)) {
    return false;
  }
  const user::QuestRequest request{
      .npc_template_id = constants::kBlockbusterActNpc,
      .selection = -1,
      .force = true};
  return user.quests().StartQuest(quest, request, now).result ==
         user::QuestActResult::kDone;
}

}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kBlockbuster) {
  const uint8_t stream = packet.Decode1();
  const uint8_t act = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0) {
    RefuseBlockbuster(server, client, "malformed");
    return;
  }
  if (stream != constants::kBlockbusterBlackHeavenStream ||
      act >= constants::kBlockbusterActCount) {
    RefuseBlockbuster(server, client, "unknown stream or act");
    return;
  }
  if (client.dead() || !IsInBlockbusterHub(client)) {
    RefuseBlockbuster(server, client, "dead or not in the shared hub");
    return;
  }
  if (HasOpenConversation(server, client)) {
    RefuseBlockbuster(server, client, "a conversation is open");
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  if (now - client.last_blockbuster_request() <
      constants::kBlockbusterRequestGap) {
    RefuseBlockbuster(server, client, "too soon after the last one");
    return;
  }
  const auto quest_id =
      static_cast<uint16_t>(constants::kBlockbusterActQuestBase + act);
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(quest_id);
  if (quest == nullptr) {
    RefuseBlockbuster(server, client, "the act quest is not in Quest.wz");
    return;
  }
  const game::quest::QuestState state =
      game::quest::GetQuestState(client.character_data(), quest_id);
  if (state == game::quest::QuestState::kComplete) {
    RefuseBlockbuster(server, client, "the act is completed");
    return;
  }
  if (state == game::quest::QuestState::kNone &&
      !StartBlockbusterAct(client, *quest)) {
    RefuseBlockbuster(server, client, "the act's start demand failed");
    return;
  }
  client.set_last_blockbuster_request(now);
  static_cast<void>(StartQuestScript(server, client,
                                     constants::kBlockbusterActNpc, quest_id,
                                     QuestScriptPhase::kStart));
}

}

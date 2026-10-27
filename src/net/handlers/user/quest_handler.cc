#include <cstddef>
#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/quest_info.h"

namespace lonems::server {

namespace {

// KMST QuestReq_*: the mode byte CQuest::StartQuest 0xBEE7C0 and others send
enum class QuestRequest : uint8_t {
  kLostItem = 0,
  kAcceptQuest = 1,
  kCompleteQuest = 2,
  kResignQuest = 3,
  kOpeningScript = 4,
  kCompleteScript = 5,
  kLaterStep = 6,
};

// CQuest::StartQuest 0xBEE7C0 sends 0 or -1 when no delivery item is used
constexpr int32_t kNoDeliveryItem = 0;
constexpr int32_t kNoDeliveryItemAutoComplete = -1;
// CQuest::StartQuest 0xBEE7C0 tail: u16 x, u16 y, then the last u32
constexpr size_t kTailWithPosition = 8;
// CQuest::StartQuest 0xBEE7C0 tail for a no-position quest: the last u32
constexpr size_t kTailWithoutPosition = 4;

struct QuestActRequest {
  uint16_t quest_id = 0;
  int32_t npc_template_id = 0;
  int32_t delivery_item_position = 0;
  int16_t x = 0;
  int16_t y = 0;
  int32_t last_value = 0;
};

// CQuest::StartQuest 0xBEE7C0 modes 1 and 2. Some quests leave out x and y
bool DecodeQuestActRequest(net::InPacket& packet, QuestActRequest& request) {
  request.quest_id = packet.Decode2();
  request.npc_template_id = static_cast<int32_t>(packet.Decode4());
  request.delivery_item_position = static_cast<int32_t>(packet.Decode4());
  if (packet.remaining() == kTailWithPosition) {
    request.x = static_cast<int16_t>(packet.Decode2());
    request.y = static_cast<int16_t>(packet.Decode2());
  } else if (packet.remaining() != kTailWithoutPosition) {
    return false;
  }
  request.last_value = static_cast<int32_t>(packet.Decode4());
  return !packet.failed() && packet.remaining() == 0;
}

const wz::QuestTemplate* FindQuest(const uint16_t quest_id) {
  return quest_id != 0 ? wz::QuestInfo::Get().GetQuest(quest_id) : nullptr;
}

// A WZ startscript / endscript runs first. Without one the act applies here
void RunQuestAct(ChannelServer& server, user::User& user,
                 const wz::QuestTemplate& quest, const int32_t npc_template_id,
                 const bool complete) {
  if (StartQuestScript(
          server, user, npc_template_id, quest.quest_id(),
          complete ? QuestScriptPhase::kEnd : QuestScriptPhase::kStart)) {
    return;
  }
  const int64_t now = util::NowUnixMillis();
  if (complete) {
    user.CompleteQuest(quest, npc_template_id, now);
  } else {
    user.StartQuest(quest, npc_template_id, now);
  }
}

void HandleQuestAct(ChannelServer& server, user::User& user,
                    const QuestRequest mode, net::InPacket& packet) {
  QuestActRequest request;
  if (!DecodeQuestActRequest(packet, request)) {
    return;
  }
  const wz::QuestTemplate* quest = FindQuest(request.quest_id);
  if (quest == nullptr) {
    return;
  }
  if (request.delivery_item_position != kNoDeliveryItem &&
      request.delivery_item_position != kNoDeliveryItemAutoComplete) {
    user.socket().SendPacket(
        net::packets::quest::UserQuestResultActFailedUnknown());
    user.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
    return;
  }
  RunQuestAct(server, user, *quest, request.npc_template_id,
              mode == QuestRequest::kCompleteQuest);
}

// CQuest::StartQuest 0xBEE7C0 modes 4 and 5: u16 quest, u32 npc, u16 x, y
void HandleQuestScript(ChannelServer& server, user::User& user,
                       const QuestRequest mode, net::InPacket& packet) {
  const uint16_t quest_id = packet.Decode2();
  const auto npc_template_id = static_cast<int32_t>(packet.Decode4());
  [[maybe_unused]] const auto x = static_cast<int16_t>(packet.Decode2());
  [[maybe_unused]] const auto y = static_cast<int16_t>(packet.Decode2());
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  const wz::QuestTemplate* quest = FindQuest(quest_id);
  if (quest == nullptr) {
    return;
  }
  RunQuestAct(server, user, *quest, npc_template_id,
              mode == QuestRequest::kCompleteScript);
}

// CQuest::OnCompleteQuestFailed 0xBEC230: u16 quest, u32 n, n x u32 item
void HandleLostItem(const user::User& user, net::InPacket& packet) {
  const uint16_t quest_id = packet.Decode2();
  const uint32_t count = packet.Decode4();
  const wz::QuestTemplate* quest = FindQuest(quest_id);
  if (packet.failed() || quest == nullptr ||
      count > quest->start_act().items.size() ||
      packet.remaining() != count * sizeof(uint32_t)) {
    return;
  }
  util::LogWarn("[Channel] {} asks for {} lost items of quest {}: not handled",
                user.character_id(), count, quest_id);
}

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserQuestRequest) {
  if (client.field() == nullptr) {
    return;
  }
  const auto mode = static_cast<QuestRequest>(packet.Decode1());
  switch (mode) {
    case QuestRequest::kLostItem:
      HandleLostItem(client, packet);
      return;
    case QuestRequest::kAcceptQuest:
    case QuestRequest::kCompleteQuest:
      HandleQuestAct(server, client, mode, packet);
      return;
    case QuestRequest::kResignQuest: {
      const uint16_t quest_id = packet.Decode2();
      const wz::QuestTemplate* quest = FindQuest(quest_id);
      if (!packet.failed() && packet.remaining() == 0 && quest != nullptr) {
        client.ResignQuest(*quest);
      }
      return;
    }
    case QuestRequest::kOpeningScript:
    case QuestRequest::kCompleteScript:
      HandleQuestScript(server, client, mode, packet);
      return;
    case QuestRequest::kLaterStep:
      // Sent after Act_Success. No act the server applies has a later step
      return;
  }
}

}  // namespace lonems::server

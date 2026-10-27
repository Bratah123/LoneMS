#include <cstddef>
#include <cstdint>
#include <tuple>

#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"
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
// PlanAct selection when no prop -1 reward was chosen
constexpr int32_t kNoRewardSelection = -1;

using net::packets::quest::QuestActRequest;

const wz::QuestTemplate* FindQuest(const uint16_t quest_id) {
  return quest_id != 0 ? wz::QuestInfo::Get().GetQuest(quest_id) : nullptr;
}

// Act.img transferField warps after the act, to portalName when it has one
void TransferAfterAct(ChannelServer& server, user::User& user,
                      const user::QuestActOutcome& outcome) {
  if (outcome.result != user::QuestActResult::kDone ||
      outcome.transfer_field <= 0) {
    return;
  }
  game::field::TransferTarget target;
  target.field_id = outcome.transfer_field;
  if (!outcome.portal_name.empty()) {
    const wz::FieldTemplate* field =
        wz::FieldInfo::Get().GetField(outcome.transfer_field);
    const wz::Portal* portal = field != nullptr
                                   ? field->GetPortalByName(outcome.portal_name)
                                   : nullptr;
    if (portal != nullptr) {
      target.portal = static_cast<uint8_t>(portal->sn);
    }
  }
  server.field_manager().TransferUser(user, target,
                                      game::field::FieldClock::now());
}

// A WZ startscript / endscript runs first. Without one the act applies here
void RunQuestAct(ChannelServer& server, user::User& user,
                 const wz::QuestTemplate& quest, const int32_t npc_template_id,
                 const int32_t selection, const bool complete) {
  if (StartQuestScript(
          server, user, npc_template_id, quest.quest_id(),
          complete ? QuestScriptPhase::kEnd : QuestScriptPhase::kStart)) {
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const user::QuestRequest request{.npc_template_id = npc_template_id,
                                   .selection = selection,
                                   .force = false};
  TransferAfterAct(server, user,
                   complete ? user.CompleteQuest(quest, request, now)
                            : user.StartQuest(quest, request, now));
}

void HandleQuestAct(ChannelServer& server, user::User& user,
                    const QuestRequest mode, net::InPacket& packet) {
  QuestActRequest request;
  if (!request.Decode(packet)) {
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
  const bool complete = mode == QuestRequest::kCompleteQuest;
  RunQuestAct(server, user, *quest, request.npc_template_id,
              complete ? request.last_value : kNoRewardSelection, complete);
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
  RunQuestAct(server, user, *quest, npc_template_id, kNoRewardSelection,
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
        std::ignore = client.ResignQuest(*quest);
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

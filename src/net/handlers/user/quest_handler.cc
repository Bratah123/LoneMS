#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/character/character_stat.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/pool/npc_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/npc/npc.h"
#include "game/quest/quest_act.h"
#include "game/quest/quest_demand.h"
#include "game/quest/story_reset.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/companion/user_companion.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rate_limit.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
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
constexpr std::chrono::seconds kQuestRefusalLogInterval{5};
// Distinct lost items one request gives back, one plan's requests at most
constexpr size_t kMaxLostItems = game::inventory::kMaxPlanRequests;
// CQuest::LoadReward 0xBE5A90: prop 0 is given always, others by a roll or pick
constexpr int32_t kGuaranteedActItemProp = 0;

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

enum class QuestAskPlace : uint8_t {
  kAllowed,
  kNpcNotHere,
  kNoClientPath,
};

bool IsQuestNpcNear(const user::User& user, const int32_t npc_template_id) {
  return user.companion().HasCompanionNpc(npc_template_id) ||
         game::quest::IsJobQuestNpc(user.character_data().character_stat().job,
                                    npc_template_id) ||
         (user.field() != nullptr &&
          user.field()->npc_pool().HasNpc(npc_template_id));
}

bool IsStoryOwnedQuest(const int32_t quest_id) {
  return std::ranges::any_of(
      game::quest::StoryResetTable::Get().groups(),
      [quest_id](const game::quest::StoryResetGroup& group) {
        return std::ranges::contains(group.quests, quest_id);
      });
}

QuestAskPlace CheckStartPlace(const user::User& user,
                              const wz::QuestTemplate& quest,
                              const int32_t npc_template_id) {
  if (quest.start_demand().npc() == 0 || npc_template_id == 0 ||
      game::quest::IsAutoStartQuest(quest) ||
      IsQuestNpcNear(user, npc_template_id)) {
    return QuestAskPlace::kAllowed;
  }
  return QuestAskPlace::kNpcNotHere;
}

QuestAskPlace CheckCompletePlace(const user::User& user,
                                 const wz::QuestTemplate& quest,
                                 const int32_t npc_template_id) {
  const bool completable_away = game::quest::IsCompletableAwayFromNpc(quest);
  if (npc_template_id == 0) {
    return completable_away ? QuestAskPlace::kAllowed
                            : QuestAskPlace::kNoClientPath;
  }
  const int32_t end_npc = quest.complete_demand().npc();
  // CUserLocal::ShowAutoStartQuestList 0x14AD110 falls back to the start NPC
  const int32_t away_npc = end_npc != 0 ? end_npc : quest.start_demand().npc();
  if (completable_away && npc_template_id == away_npc) {
    return QuestAskPlace::kAllowed;
  }
  if (end_npc == 0 && (npc_template_id != quest.start_demand().npc() ||
                       IsStoryOwnedQuest(quest.quest_id()))) {
    return QuestAskPlace::kNoClientPath;
  }
  return IsQuestNpcNear(user, npc_template_id) ? QuestAskPlace::kAllowed
                                               : QuestAskPlace::kNpcNotHere;
}

void LogQuestRefusal(const user::User& user, const wz::QuestTemplate& quest,
                     const int32_t npc_template_id, const bool complete,
                     const std::string_view reason) {
  thread_local util::CharacterLogThrottle throttle{kQuestRefusalLogInterval};
  if (!throttle.Allow(user.character_id(), std::chrono::steady_clock::now())) {
    return;
  }
  util::LogInfo("[Quest] {} quest {} {} refused: {} (npc {}, field {})",
                user.character_id(), quest.quest_id(),
                complete ? "complete" : "start", reason, npc_template_id,
                user.field() != nullptr ? user.field()->field_id() : 0);
}

bool PassesDemand(const user::User& user, const wz::QuestTemplate& quest,
                  const int32_t npc_template_id, const bool complete,
                  const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = user.character_data(),
      .npc_template_id = npc_template_id,
      .field_id = user.field() != nullptr ? user.field()->field_id() : 0,
      .now = now,
      .temporary_stats = &user.buffs().temporary_stats()};
  return complete ? game::quest::CheckCompleteDemand(quest, context)
                  : game::quest::CheckStartDemand(quest, context);
}

// A start or end script runs only once the demand passes, as in the client
void RunQuestAct(ChannelServer& server, user::User& user,
                 const wz::QuestTemplate& quest, const int32_t npc_template_id,
                 const int32_t selection, const bool complete) {
  const int64_t now = util::NowUnixMillis();
  const QuestAskPlace place =
      complete ? CheckCompletePlace(user, quest, npc_template_id)
               : CheckStartPlace(user, quest, npc_template_id);
  if (place == QuestAskPlace::kNoClientPath) {
    LogQuestRefusal(user, quest, npc_template_id, complete,
                    "no client path completes it from this npc");
    return;
  }
  if (place == QuestAskPlace::kNpcNotHere) {
    LogQuestRefusal(user, quest, npc_template_id, complete,
                    "the npc is not in the field");
    if (quest.auto_start() == 0) {
      user.socket().SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return;
  }
  const bool passes = PassesDemand(user, quest, npc_template_id, complete, now);
  if (!passes) {
    LogQuestRefusal(user, quest, npc_template_id, complete, "demand failed");
  }
  if (passes &&
      StartQuestScript(
          server, user, npc_template_id, quest.quest_id(),
          complete ? QuestScriptPhase::kEnd : QuestScriptPhase::kStart)) {
    return;
  }
  const user::QuestRequest request{.npc_template_id = npc_template_id,
                                   .selection = selection,
                                   .force = false};
  TransferAfterAct(server, user,
                   complete ? user.quests().CompleteQuest(quest, request, now)
                            : user.quests().StartQuest(quest, request, now));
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

// The start act copies missing, only of an item every start gives, else 0
int32_t LostItemCount(const user::User& user, const wz::QuestAct& start_act,
                      const int32_t item_id) {
  const game::character::CharacterStat& stat =
      user.character_data().character_stat();
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || item->quest() == 0) {
    return 0;
  }
  for (const wz::QuestActItem& act_item : start_act.items) {
    if (act_item.id == item_id && act_item.count > 0 &&
        act_item.prop == kGuaranteedActItemProp &&
        game::quest::IsActItemForCharacter(act_item, stat.job, stat.gender)) {
      const int32_t held =
          game::inventory::GetItemCount(user.character_data(), item_id);
      return std::max(act_item.count - held, 0);
    }
  }
  return 0;
}

// CQuest::OnCompleteQuestFailed 0xBEC230: u16 quest, u32 n, n x u32 item
void HandleLostItem(user::User& user, net::InPacket& packet) {
  const uint16_t quest_id = packet.Decode2();
  const uint32_t count = packet.Decode4();
  const wz::QuestTemplate* quest = FindQuest(quest_id);
  if (packet.failed() || quest == nullptr ||
      count > quest->start_act().items.size() ||
      packet.remaining() != count * sizeof(uint32_t)) {
    return;
  }
  if (game::quest::GetQuestState(user.character_data(), quest_id) !=
      game::quest::QuestState::kPerform) {
    util::LogInfo("[Quest] {} lost items of quest {} refused: not started",
                  user.character_id(), quest_id);
    return;
  }
  std::array<user::ItemDelta, kMaxLostItems> gains{};
  size_t gain_count = 0;
  for (uint32_t index = 0; index < count; ++index) {
    const auto item_id = static_cast<int32_t>(packet.Decode4());
    const auto given = std::span(gains).first(gain_count);
    if (std::ranges::contains(given, item_id, &user::ItemDelta::item_id)) {
      continue;
    }
    if (const int32_t lost = LostItemCount(user, quest->start_act(), item_id);
        lost > 0 && gain_count < gains.size()) {
      gains[gain_count++] = {.item_id = item_id, .count = lost};
    }
  }
  if (gain_count == 0) {
    util::LogInfo("[Quest] {} lost items of quest {} refused: none is lost",
                  user.character_id(), quest_id);
    return;
  }
  if (const auto error = user.inventory().ExchangeItems(
          std::span(gains).first(gain_count), 0, true)) {
    util::LogInfo("[Quest] {} lost items of quest {} refused: error {}",
                  user.character_id(), quest_id, std::to_underlying(*error));
    if (*error == game::inventory::InventoryError::kInventoryFull) {
      user.socket().SendPacket(
          net::packets::quest::UserQuestResultActFailedInventory(quest_id,
                                                                 true));
    }
    return;
  }
  util::LogInfo("[Quest] {} got back {} lost items of quest {}",
                user.character_id(), gain_count, quest_id);
}

void LogNpcSpeechRefused(const user::User& user, const uint16_t quest_id,
                         const int32_t npc_template_id,
                         const std::string_view reason) {
  util::LogInfo("[Quest] {} npcSpeech of quest {} at npc {} refused: {}",
                user.character_id(), quest_id, npc_template_id, reason);
}

}  // namespace

// CheckNpcSpeechQuest 0x14ADF40: u16 quest, u32 npc, u8 order, u32 npc object
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserCompleteNpcSpeech) {
  const uint16_t quest_id = packet.Decode2();
  const auto npc_template_id = static_cast<int32_t>(packet.Decode4());
  const int32_t order = packet.Decode1();
  const uint32_t npc_object_id = packet.Decode4();
  game::field::Field* field = client.field();
  if (packet.failed() || packet.remaining() != 0 || field == nullptr) {
    return;
  }
  const wz::QuestTemplate* quest = FindQuest(quest_id);
  if (quest == nullptr) {
    return;
  }
  const auto entries = quest->complete_demand().npc_speech;
  const auto entry =
      std::ranges::find_if(entries, [&](const wz::QuestNpcSpeech& speech) {
        return speech.npc == npc_template_id && speech.order == order;
      });
  if (entry == entries.end()) {
    LogNpcSpeechRefused(client, quest_id, npc_template_id, "no such entry");
    return;
  }
  if (game::quest::GetQuestState(client.character_data(), quest_id) !=
      game::quest::QuestState::kPerform) {
    LogNpcSpeechRefused(client, quest_id, npc_template_id, "not in progress");
    return;
  }
  const game::npc::Npc* npc = field->npc_pool().Find(npc_object_id);
  if (npc == nullptr || npc->template_id() != npc_template_id) {
    LogNpcSpeechRefused(client, quest_id, npc_template_id,
                        "the npc object is not in the field");
    return;
  }
  const std::string_view talked = client.character_data().GetQuestEx(
      quest_id, game::quest::kNpcSpeechQuestExKey);
  if (!game::quest::CanTalkNpcSpeech(
          quest->complete_demand(), client.character_data(), talked,
          static_cast<size_t>(entry - entries.begin()))) {
    LogNpcSpeechRefused(client, quest_id, npc_template_id,
                        "talked already or an earlier order is open");
    return;
  }
  if (!entry->script.empty() && HasOpenConversation(server, client)) {
    LogNpcSpeechRefused(client, quest_id, npc_template_id,
                        "a conversation is open");
    return;
  }
  client.quests().CompleteNpcSpeech(*quest, *entry);
  if (!entry->script.empty()) {
    RunNpcSpeechScript(server, client, quest_id, npc_template_id,
                       entry->script);
  }
}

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
        std::ignore = client.quests().ResignQuest(*quest);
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

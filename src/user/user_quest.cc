#include <algorithm>
#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/quest/quest_demand.h"
#include "net/packets/quest_packet.h"
#include "user/user.h"
#include "wz/quest_info.h"

namespace lonems::user {

namespace {

// CUserLocal::OnQuestResult 0x14C83C0 navigates only while the quest is on.
constexpr bool kNoNavigationAfterComplete = false;
// CWvsContext::OnQuestRecordMessage 0x16E86B0 state 0 keeps the completion.
constexpr bool kKeepQuestComplete = false;
// A quest the server can start has no Act.img value, so its record is empty.
constexpr std::string_view kNewQuestRecordValue;

uint16_t NextQuestId(const wz::QuestAct& act) {
  const int32_t next = act.next_quest();
  return next > 0 &&
                 std::cmp_less_equal(next, std::numeric_limits<uint16_t>::max())
             ? static_cast<uint16_t>(next)
             : 0;
}

}  // namespace

// CQuest::StartQuest 0xBEE7C0 mode 1. Auto start refusals get no notice.
void User::StartQuest(const wz::QuestTemplate& quest,
                      const int32_t npc_template_id, const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = *character_data_,
      .npc_template_id = npc_template_id,
      .field_id = field_ != nullptr ? field_->field_id() : 0,
      .now = now};
  if (!game::quest::CheckStartDemand(quest, context) ||
      !game::quest::IsActApplicable(quest.start_act())) {
    if (quest.auto_start() == 0) {
      socket_->SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  character_data_->RemoveQuestComplete(quest_id);
  character_data_->SetQuest(quest_id, kNewQuestRecordValue);
  MarkDirty();
  socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
      quest_id, character_data_->GetQuest(quest_id)));
  socket_->SendPacket(net::packets::quest::UserQuestResultActSuccess(
      quest_id, npc_template_id, NextQuestId(quest.start_act()),
      quest.start_navi() != 0));
}

// CQuest::StartQuest 0xBEE7C0 mode 2.
void User::CompleteQuest(const wz::QuestTemplate& quest,
                         const int32_t npc_template_id, const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = *character_data_,
      .npc_template_id = npc_template_id,
      .field_id = field_ != nullptr ? field_->field_id() : 0,
      .now = now};
  if (!game::quest::CheckCompleteDemand(quest, context) ||
      !game::quest::IsActApplicable(quest.complete_act())) {
    if (quest.auto_complete() == 0) {
      socket_->SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  character_data_->SetQuestComplete(quest_id, now);
  MarkDirty();
  const auto completes = character_data_->quest_complete();
  const auto done = std::ranges::find(
      completes, quest_id, &game::character::QuestComplete::quest_id);
  socket_->SendPacket(net::packets::quest::QuestRecordMessageComplete(
      quest_id, done->completed_at));
  socket_->SendPacket(net::packets::quest::UserQuestResultActSuccess(
      quest_id, npc_template_id, NextQuestId(quest.complete_act()),
      kNoNavigationAfterComplete));
}

// CWvsContext::ResignQuest 0x16DB9F0 drops its record. A refusal resends it.
void User::ResignQuest(const wz::QuestTemplate& quest) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (game::quest::GetQuestState(*character_data_, quest_id) !=
      game::quest::QuestState::kPerform) {
    return;
  }
  if (quest.resign_blocked() != 0) {
    socket_->SendPacket(net::packets::quest::QuestRecordMessagePerform(
        quest_id, character_data_->GetQuest(quest_id)));
    return;
  }
  character_data_->RemoveQuest(quest_id);
  MarkDirty();
  socket_->SendPacket(net::packets::quest::QuestRecordMessageNone(
      quest_id, kKeepQuestComplete));
}

}  // namespace lonems::user

#include "user/quest/user_quests.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/timed_record.h"
#include "game/constants/character/timed_record_constants.h"
#include "game/constants/quest/quest_entry_constants.h"
#include "game/constants/quest/story_reset_constants.h"
#include "game/evolving/evolving_system.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item_use.h"
#include "game/quest/quest_act.h"
#include "game/quest/quest_demand.h"
#include "game/quest/quest_entry.h"
#include "game/quest/quest_progress.h"
#include "game/quest/story_reset.h"
#include "game/shop/shop.h"
#include "net/client_socket.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_inventory.h"
#include "user/script/user_conversation.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/quest_info.h"

namespace lonems::user {

namespace {

// CUserLocal::OnQuestResult 0x14C83C0 navigates only while the quest is on
constexpr bool kNoNavigationAfterComplete = false;

// CWvsContext::OnQuestRecordMessage 0x16E86B0 state 0 keeps the completion
constexpr bool kKeepQuestComplete = false;

// OnChangeSkillRecordResult 0x16FF570: a quest skill shows its chat log line
constexpr bool kShowSkillChatLog = true;

// CWvsContext::OnIncEXPMessage 0x1705170: quest EXP goes to the chat log
constexpr bool kQuestExpLastHit = true;

// Act.img quest/<n> state: 0 none, 1 started, 2 completed
constexpr int32_t kActQuestStateNone = 0;

constexpr int32_t kActQuestStatePerform = 1;

// A script that completes several quests at once shows one quest clear ring
constexpr int64_t kQuestCompleteEffectInterval = util::kMillisPerSecond;

std::optional<uint16_t> QuestIdOf(const int32_t id) {
  if (id <= 0 || std::cmp_greater(id, std::numeric_limits<uint16_t>::max())) {
    return std::nullopt;
  }
  return static_cast<uint16_t>(id);
}

// Check.img 32498 counts mob 8630038, which no field places or spawns
constexpr int32_t kKritiasAntiMagicMob = 8630038;
constexpr int32_t kKritiasBurningSolitudeMob = 8630025;
constexpr int32_t kKritiasLamentsField = 241020205;
constexpr uint16_t kKritiasChargerQuest = 32498;
constexpr int32_t kKritiasChargerItem = 2432002;

bool ChargesKritiasAntiMagic(const User& user, const int32_t mob_id) {
  if (mob_id != kKritiasBurningSolitudeMob || user.field() == nullptr ||
      user.field()->field_id() != kKritiasLamentsField) {
    return false;
  }
  const game::character::CharacterData& data = user.character_data();
  return game::quest::GetQuestState(data, kKritiasChargerQuest) ==
             game::quest::QuestState::kPerform &&
         game::inventory::GetItemCount(data, kKritiasChargerItem) > 0;
}

using game::quest::QuestRandom;

}  // namespace

void UserQuests::SetQuestEx(const uint16_t quest_id, const std::string_view key,
                            const std::string_view value) {
  const std::string_view whole =
      user_.mutable_character_data().SetQuestEx(quest_id, key, value);
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::quest::QuestRecordExMessage(quest_id, whole));
}

void UserQuests::SetPointBalance(const uint16_t point_quest,
                                 const int64_t points) {
  SetQuestEx(point_quest, game::shop::kPointQuestExKey,
             std::to_string(
                 std::clamp<int64_t>(points, 0, game::shop::kMaxPointBalance)));
}

void UserQuests::GainPoints(const uint16_t point_quest, const int32_t points,
                            const std::string_view currency) {
  if (points <= 0) {
    return;
  }
  const int32_t before =
      game::shop::GetPointBalance(user_.character_data(), point_quest);
  SetPointBalance(point_quest, int64_t{before} + points);
  const int32_t total =
      game::shop::GetPointBalance(user_.character_data(), point_quest);
  user_.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kNotice,
      std::format("You have gained {} {}. You now have {}.", total - before,
                  currency, total)));
  util::LogInfo("[Quest] character {} gained {} {} (QuestEx {}), {} held",
                user_.character_id(), total - before, currency, point_quest,
                total);
}

bool UserQuests::SetTimedRecord(
    const std::string_view key, const game::character::TimedRecordPeriod kind,
    const int64_t value, const std::chrono::system_clock::time_point now) {
  const uint8_t period_kind = std::to_underlying(kind);
  if (!game::character::IsValidTimedRecordKey(key) ||
      !game::character::IsValidTimedRecordPeriod(period_kind)) {
    util::LogError("[TimedRecord] {} refused key '{}' with period kind {}",
                   user_.character_id(), key, period_kind);
    return false;
  }
  if (kind != game::character::TimedRecordPeriod::kWindow) {
    return StoreTimedRecord(key, period_kind,
                            game::character::TimedRecordPeriodIndex(kind, now),
                            value, now);
  }
  const game::character::TimedRecord* open_window =
      game::character::FindLiveTimedRecord(user_.character_data().records(),
                                           key, kind, now);
  if (open_window == nullptr) {
    util::LogError("[TimedRecord] {} refused key '{}': no window is open",
                   user_.character_id(), key);
    return false;
  }
  return StoreTimedRecord(key, period_kind, open_window->period, value, now);
}

std::optional<int64_t> UserQuests::AddWindowTimedRecord(
    const std::string_view key, const std::chrono::minutes window,
    const int64_t delta, const std::chrono::system_clock::time_point now) {
  if (!game::character::IsValidTimedRecordKey(key) ||
      window <= std::chrono::minutes::zero()) {
    util::LogError("[TimedRecord] {} refused key '{}' with a {} minute window",
                   user_.character_id(), key, window.count());
    return std::nullopt;
  }
  constexpr auto kWindowKind = game::character::TimedRecordPeriod::kWindow;
  const game::character::TimedRecord* open_window =
      game::character::FindLiveTimedRecord(user_.character_data().records(),
                                           key, kWindowKind, now);
  const int64_t current = open_window != nullptr ? open_window->value : 0;
  if ((delta > 0 && current > std::numeric_limits<int64_t>::max() - delta) ||
      (delta < 0 && current < std::numeric_limits<int64_t>::min() - delta)) {
    util::LogError("[TimedRecord] {} refused key '{}': {} + {} overflows",
                   user_.character_id(), key, current, delta);
    return std::nullopt;
  }
  const int32_t period =
      open_window != nullptr
          ? open_window->period
          : game::character::OpenTimedRecordWindow(now, window);
  const int64_t value = current + delta;
  if (!StoreTimedRecord(key, std::to_underlying(kWindowKind), period, value,
                        now)) {
    return std::nullopt;
  }
  return value;
}

bool UserQuests::StoreTimedRecord(
    const std::string_view key, const uint8_t period_kind, const int32_t period,
    const int64_t value, const std::chrono::system_clock::time_point now) {
  std::vector<game::character::TimedRecord>& records =
      user_.mutable_character_data().mutable_records().timed_records;
  const size_t dropped =
      std::erase_if(records, [now](const game::character::TimedRecord& row) {
        return !game::character::IsLiveTimedRecord(row, now);
      });
  const auto found = std::ranges::find_if(
      records, [key](const game::character::TimedRecord& row) {
        return row.record_key.view() == key;
      });
  if (found != records.end()) {
    found->period_kind = period_kind;
    found->period = period;
    found->value = value;
  } else if (records.size() >= game::constants::kMaxTimedRecords) {
    util::LogError("[TimedRecord] {} refused key '{}': {} records already",
                   user_.character_id(), key, records.size());
    if (dropped > 0) {
      user_.MarkDirty();
    }
    return false;
  } else {
    game::character::TimedRecord& row = records.emplace_back();
    row.record_key.assign(key);
    row.period_kind = period_kind;
    row.period = period;
    row.value = value;
  }
  user_.MarkDirty();
  return true;
}

std::optional<int64_t> UserQuests::AddTimedRecord(
    const std::string_view key, const game::character::TimedRecordPeriod kind,
    const int64_t delta, const std::chrono::system_clock::time_point now) {
  const int64_t current = game::character::GetTimedRecord(
      user_.character_data().records(), key, kind, now);
  constexpr int64_t kHighest = std::numeric_limits<int64_t>::max();
  constexpr int64_t kLowest = std::numeric_limits<int64_t>::min();
  if ((delta > 0 && current > kHighest - delta) ||
      (delta < 0 && current < kLowest - delta)) {
    util::LogError("[TimedRecord] {} refused key '{}': {} + {} overflows",
                   user_.character_id(), key, current, delta);
    return std::nullopt;
  }
  const int64_t value = current + delta;
  if (!SetTimedRecord(key, kind, value, now)) {
    return std::nullopt;
  }
  return value;
}

void UserQuests::RemoveTimedRecord(const std::string_view key) {
  if (std::erase_if(
          user_.mutable_character_data().mutable_records().timed_records,
          [key](const game::character::TimedRecord& row) {
            return row.record_key.view() == key;
          }) > 0) {
    user_.MarkDirty();
  }
}

void UserQuests::ClearTimedRecords(const std::string_view prefix) {
  const size_t removed = std::erase_if(
      user_.mutable_character_data().mutable_records().timed_records,
      [prefix](const game::character::TimedRecord& row) {
        return row.record_key.view().starts_with(prefix);
      });
  if (removed > 0) {
    user_.MarkDirty();
  }
}

namespace {

void LogForcedUnsupportedQuestAct(const wz::QuestTemplate& quest,
                                  const wz::QuestAct& act,
                                  const QuestRequest& request) {
  if (request.force && !game::quest::IsActSupported(act)) {
    util::LogWarn(
        "[Quest] forced quest {} skips act keys the server does not apply",
        quest.quest_id());
  }
}

}  // namespace

void UserQuests::RefuseQuestAct(const wz::QuestTemplate& quest,
                                const game::quest::QuestActError error,
                                const bool start) {
  using net::packets::quest::QuestResultType;
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  util::LogInfo("[Quest] {} quest {} {} act refused: error {}",
                user_.character_id(), quest_id, start ? "start" : "complete",
                static_cast<int32_t>(std::to_underlying(error)));
  switch (error) {
    case game::quest::QuestActError::kInventoryFull:
      user_.socket().SendPacket(
          net::packets::quest::UserQuestResultActFailedInventory(quest_id,
                                                                 start));
      return;
    case game::quest::QuestActError::kMeso:
      user_.socket().SendPacket(net::packets::quest::UserQuestResultActFailed(
          QuestResultType::kActFailedMeso));
      return;
    case game::quest::QuestActError::kOverflowMeso:
      user_.socket().SendPacket(net::packets::quest::UserQuestResultActFailed(
          QuestResultType::kActFailedOverflowMeso));
      return;
    case game::quest::QuestActError::kOnlyItem:
      user_.socket().SendPacket(net::packets::quest::UserQuestResultActFailed(
          QuestResultType::kActFailedOnlyItem));
      return;
    case game::quest::QuestActError::kUnsupported:
      util::LogWarn("[Quest] {} act of quest {} has a key the server lacks",
                    start ? "Start" : "Complete", quest_id);
      break;
    case game::quest::QuestActError::kUnknown:
      break;
  }
  user_.socket().SendPacket(
      net::packets::quest::UserQuestResultActFailedUnknown());
}

void UserQuests::ApplyQuestAct(const wz::QuestTemplate& quest,
                               const game::quest::QuestActPlan& plan,
                               const bool start, const QuestRequest& request,
                               const int64_t now) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (!plan.inventory.empty()) {
    user_.inventory().ApplyInventoryChange(plan.inventory, false);
  }
  user_.inventory().SendItemEffect(plan.deltas());
  if (plan.money != 0 && !user_.inventory().IncMoney(plan.money, true)) {
    util::LogError("[Quest] {} money {} of quest {} failed after the plan",
                   user_.character_id(), plan.money, quest_id);
  }
  if (plan.exp > 0) {
    std::ignore = user_.stat().IncExp(
        plan.exp,
        net::packets::message::IncExpMessage{
            .is_last_hit = kQuestExpLastHit, .inc_exp = 0, .on_quest = true});
  }
  if (plan.pop != 0) {
    std::ignore = user_.stat().IncPop(plan.pop, true);
  }
  if (plan.sp != 0) {
    std::ignore = user_.stat().IncSp(plan.sp, true);
  }
  std::ignore = user_.stat().IncNonCombatStatExp(plan.trait_exp, false);
  if (!plan.skill_records().empty()) {
    for (const game::character::SkillRecord& skill : plan.skill_records()) {
      user_.mutable_character_data().SetSkillRecord(skill);
    }
    user_.MarkDirty();
    user_.stat().RecalcStats();
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), plan.skill_records(), false,
            kShowSkillChatLog));
    if (const uint64_t clamped = user_.stat().ClampHpMpToMax(); clamped != 0) {
      user_.stat().SendStatChanged(clamped);
    }
  }
  if (const wz::ItemTemplate* buff_item =
          wz::ItemInfo::Get().GetItem(plan.buff_item_id);
      buff_item != nullptr) {
    user_.buffs().ApplyItemBuff(
        game::item::GetStatChangeEffect(*buff_item).buff, plan.buff_item_id,
        std::chrono::steady_clock::now());
    user_.socket().SendPacket(
        net::packets::message::GiveBuff(plan.buff_item_id));
  }
  for (const wz::QuestActSetEx& set : plan.set_ex) {
    const std::optional<uint16_t> target = QuestIdOf(set.qr_id);
    if (!target) {
      continue;
    }
    // GetQuestRecordValue 0x16E14D0 reads a keyless setEx as the record
    if (set.key.empty()) {
      SetQuestRecord(*target, set.value);
    } else {
      SetQuestEx(*target, set.key, set.value);
    }
  }
  for (const wz::QuestRecord& other : plan.quests) {
    const std::optional<uint16_t> target = QuestIdOf(other.id);
    if (!target || *target == quest_id) {
      continue;
    }
    if (other.state == kActQuestStateNone) {
      StopQuestTimer(*target);
      user_.mutable_character_data().RemoveQuest(*target);
      user_.socket().SendPacket(
          net::packets::quest::QuestRecordMessageNone(*target, false));
    } else if (other.state == kActQuestStatePerform) {
      user_.mutable_character_data().SetQuest(
          *target, user_.character_data().GetQuest(*target));
      user_.socket().SendPacket(net::packets::quest::QuestRecordMessagePerform(
          *target, user_.character_data().GetQuest(*target)));
    } else {
      StopQuestTimer(*target);
      user_.mutable_character_data().SetQuestComplete(*target, now);
      user_.socket().SendPacket(
          net::packets::quest::QuestRecordMessageComplete(*target, now));
      user_.skills().RefreshOriginalLinkedSkill(*target);
    }
    user_.MarkDirty();
  }
  if (start) {
    const std::string value =
        plan.has_info && plan.info_quest == quest_id
            ? std::string(plan.info)
            : game::quest::InitialMobRecord(quest.complete_demand());
    SetQuestRecord(quest_id, value);
    if (quest.time_limit() > 0) {
      StartQuestTimer(quest, now);
    }
  } else {
    StopQuestTimer(quest_id);
    user_.mutable_character_data().SetQuestComplete(quest_id, now);
    const auto completes = user_.character_data().quest_complete();
    const auto done = std::ranges::find(
        completes, quest_id, &game::character::QuestComplete::quest_id);
    user_.socket().SendPacket(net::packets::quest::QuestRecordMessageComplete(
        quest_id, done->completed_at));
  }
  if (plan.has_info && plan.info_quest != quest_id) {
    user_.mutable_character_data().SetQuest(plan.info_quest, plan.info);
    user_.socket().SendPacket(net::packets::quest::QuestRecordMessagePerform(
        plan.info_quest, plan.info));
  }
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::quest::UserQuestResultActSuccess(
      quest_id, request.npc_template_id, plan.next_quest,
      start ? quest.start_navi() != 0 : kNoNavigationAfterComplete));
  if (!start) {
    user_.skills().RefreshOriginalLinkedSkill(quest_id);
    if (request.show_complete_effect) {
      ShowQuestCompleteEffect();
    }
  }
}

// CQuest::StartQuest 0xBEE7C0 mode 1. Auto start refusals get no notice
QuestActOutcome UserQuests::StartQuest(const wz::QuestTemplate& quest,
                                       const QuestRequest& request,
                                       const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = user_.character_data(),
      .npc_template_id = request.npc_template_id,
      .field_id = user_.field() != nullptr ? user_.field()->field_id() : 0,
      .now = now,
      .temporary_stats = &user_.buffs().mutable_temporary_stats()};
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const bool silent = quest.auto_start() != 0;
  if (request.force
          ? game::quest::GetQuestState(user_.character_data(), quest_id) ==
                game::quest::QuestState::kPerform
          : !game::quest::CheckStartDemand(quest, context)) {
    if (!silent && !request.force) {
      user_.socket().SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return {.result = QuestActResult::kDemandFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  if (quest.time_limit() > 0 && !HasQuestTimerRoom(quest_id)) {
    RefuseQuestAct(quest, game::quest::QuestActError::kUnknown, true);
    return {.result = QuestActResult::kActFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  LogForcedUnsupportedQuestAct(quest, quest.start_act(), request);
  auto plan = game::quest::PlanAct(
      {.quest = quest,
       .act = quest.start_act(),
       .character = user_.character_data(),
       .selection = request.selection,
       .random = QuestRandom(),
       .sns_available = user_.inventory().available_item_sns(),
       .now = now,
       .skip_unsupported_keys = request.force});
  if (!plan) {
    RefuseQuestAct(quest, plan.error(), true);
    return {.result = QuestActResult::kActFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  ApplyQuestAct(quest, *plan, true, request, now);
  return {.result = QuestActResult::kDone,
          .transfer_field = plan->transfer_field,
          .portal_name = plan->portal_name};
}

// CQuest::StartQuest 0xBEE7C0 mode 2
QuestActOutcome UserQuests::CompleteQuest(const wz::QuestTemplate& quest,
                                          const QuestRequest& request,
                                          const int64_t now) {
  const game::quest::QuestDemandContext context{
      .character = user_.character_data(),
      .npc_template_id = request.npc_template_id,
      .field_id = user_.field() != nullptr ? user_.field()->field_id() : 0,
      .now = now,
      .temporary_stats = &user_.buffs().mutable_temporary_stats()};
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (request.force
          ? game::quest::GetQuestState(user_.character_data(), quest_id) !=
                game::quest::QuestState::kPerform
          : !game::quest::CheckCompleteDemand(quest, context)) {
    if (quest.auto_complete() == 0 && quest.auto_complete_action() == 0 &&
        !request.force) {
      user_.socket().SendPacket(
          net::packets::quest::UserQuestResultActFailedUnknown());
    }
    return {.result = QuestActResult::kDemandFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  LogForcedUnsupportedQuestAct(quest, quest.complete_act(), request);
  const auto supplement = game::evolving::TrainingCourseReward(
      quest_id, user_.character_data().character_stat().level);
  auto plan = game::quest::PlanAct(
      {.quest = quest,
       .act = quest.complete_act(),
       .character = user_.character_data(),
       .selection = request.selection,
       .random = QuestRandom(),
       .sns_available = user_.inventory().available_item_sns(),
       .now = now,
       .skip_unsupported_keys = request.force,
       .supplement = supplement});
  if (!plan) {
    RefuseQuestAct(quest, plan.error(), false);
    return {.result = QuestActResult::kActFailed,
            .transfer_field = 0,
            .portal_name = {}};
  }
  ApplyQuestAct(quest, *plan, false, request, now);
  return {.result = QuestActResult::kDone,
          .transfer_field = plan->transfer_field,
          .portal_name = plan->portal_name};
}

// CWvsContext::ResignQuest 0x16DB9F0 drops its record. A refusal resends it
bool UserQuests::ResignQuest(const wz::QuestTemplate& quest) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (game::quest::GetQuestState(user_.character_data(), quest_id) !=
      game::quest::QuestState::kPerform) {
    return false;
  }
  const auto taken =
      quest.resign_blocked() == 0
          ? game::quest::PlanResign(quest, user_.character_data())
          : std::unexpected(game::quest::QuestActError::kUnknown);
  if (!taken) {
    user_.socket().SendPacket(net::packets::quest::QuestRecordMessagePerform(
        quest_id, user_.character_data().GetQuest(quest_id)));
    return false;
  }
  if (!taken->empty()) {
    user_.inventory().ApplyInventoryChange(*taken, false);
  }
  StopQuestTimer(quest_id);
  user_.mutable_character_data().RemoveQuest(quest_id);
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::quest::QuestRecordMessageNone(
      quest_id, kKeepQuestComplete));
  return true;
}

void UserQuests::SetQuestRecord(const uint16_t quest_id,
                                const std::string_view value) {
  const bool was_completed =
      user_.mutable_character_data().RemoveQuestComplete(quest_id);
  user_.mutable_character_data().SetQuest(quest_id, value);
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::quest::QuestRecordMessagePerform(
      quest_id, user_.character_data().GetQuest(quest_id)));
  if (was_completed) {
    user_.skills().RefreshOriginalLinkedSkill(quest_id);
  }
}

void UserQuests::CompleteQuestWithoutAct(const uint16_t quest_id) {
  const int64_t now = util::NowUnixMillis();
  user_.mutable_character_data().SetQuestComplete(quest_id, now);
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::quest::QuestRecordMessageComplete(quest_id, now));
  user_.skills().RefreshOriginalLinkedSkill(quest_id);
}

void UserQuests::ShowQuestCompleteEffect() {
  const int64_t now = util::NowSteadyMillis();
  if (now - last_complete_effect_at_ < kQuestCompleteEffectInterval) {
    return;
  }
  last_complete_effect_at_ = now;
  user_.socket().SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kQuestComplete));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            user_.character_id(),
            net::packets::user::UserEffectType::kQuestComplete),
        &user_);
  }
}

void UserQuests::ResetQuestWithoutAct(const uint16_t quest_id) {
  const bool active = user_.mutable_character_data().RemoveQuest(quest_id);
  const bool completed =
      user_.mutable_character_data().RemoveQuestComplete(quest_id);
  if (active || completed) {
    StopQuestTimer(quest_id);
    user_.MarkDirty();
    user_.socket().SendPacket(
        net::packets::quest::QuestRecordMessageNone(quest_id, completed));
    user_.skills().RefreshOriginalLinkedSkill(quest_id);
  }
}

bool UserQuests::RemoveQuestEx(const uint16_t quest_id,
                               const std::optional<std::string_view> key) {
  game::character::CharacterData& data = user_.mutable_character_data();
  const bool removed = key ? data.RemoveQuestExKey(quest_id, *key)
                           : data.RemoveQuestEx(quest_id);
  if (!removed) {
    return false;
  }
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::quest::QuestRecordExMessage(
      quest_id, user_.character_data().GetQuestExValue(quest_id)));
  return true;
}

bool UserQuests::ResetStory(const std::string_view key,
                            const std::chrono::system_clock::time_point now,
                            const bool ignore_period) {
  const game::quest::StoryResetGroup* group =
      game::quest::StoryResetTable::Get().Find(key);
  if (group == nullptr ||
      !game::quest::StoryResetRequirementsMet(user_.character_data(),
                                              *group) ||
      (!ignore_period &&
       game::quest::StoryResetUsedThisPeriod(user_.character_data().records(),
                                             *group, now)) ||
      !SetTimedRecord(group->record_key, group->period,
                      game::constants::kStoryResetMarkValue, now)) {
    return false;
  }
  for (const uint16_t quest_id : group->quests) {
    ResetQuestWithoutAct(quest_id);
    static_cast<void>(RemoveQuestEx(quest_id, std::nullopt));
  }
  for (const game::quest::StoryResetQuestExKeys& row : group->quest_ex_keys) {
    for (const std::string& quest_ex_key : row.keys) {
      static_cast<void>(RemoveQuestEx(row.quest_id, quest_ex_key));
    }
  }
  for (const std::string& prefix : group->clear_timed) {
    ClearTimedRecords(prefix);
  }
  util::LogInfo("[Quest] {} story {} reset ({} quests{})",
                user_.character_id(), group->key, group->quests.size(),
                ignore_period ? ", period ignored" : "");
  return true;
}

int32_t UserQuests::StoryResetsLeft(
    const std::string_view key,
    const std::chrono::system_clock::time_point now) const {
  const game::quest::StoryResetGroup* group =
      game::quest::StoryResetTable::Get().Find(key);
  constexpr int32_t kStoryResetsPerPeriod = 1;
  if (group == nullptr ||
      game::quest::StoryResetUsedThisPeriod(user_.character_data().records(),
                                            *group, now)) {
    return 0;
  }
  return kStoryResetsPerPeriod;
}

void UserQuests::OnMobKilled(const int32_t mob_id, const int32_t count) {
  CountQuestMobKills(mob_id, count);
  user_.anti_macro().CountAntiMacroKills(count);
}

void UserQuests::CountQuestMobKills(const int32_t mob_id, const int32_t count) {
  const wz::QuestInfo& quests = wz::QuestInfo::Get();
  const game::quest::QuestIndex& index = game::quest::QuestIndex::Get();
  const auto count_kills = [&](const int32_t demand_mob_id) {
    for (const uint16_t quest_id : index.QuestsByMob(demand_mob_id)) {
      if (game::quest::GetQuestState(user_.character_data(), quest_id) !=
          game::quest::QuestState::kPerform) {
        continue;
      }
      const wz::QuestTemplate* quest = quests.GetQuest(quest_id);
      if (quest == nullptr) {
        continue;
      }
      std::optional<std::string> next = game::quest::AddMobKill(
          user_.character_data().GetQuest(quest_id), quest->complete_demand(),
          demand_mob_id, count);
      if (!next) {
        continue;
      }
      user_.mutable_character_data().SetQuest(quest_id, *next);
      user_.MarkDirty();
      user_.socket().SendPacket(net::packets::quest::QuestRecordMessagePerform(
          quest_id, user_.character_data().GetQuest(quest_id)));
    }
  };
  count_kills(mob_id);
  for (const int32_t group_id : index.QuestCountGroupsOf(mob_id)) {
    count_kills(group_id);
  }
  if (ChargesKritiasAntiMagic(user_, mob_id)) {
    count_kills(kKritiasAntiMagicMob);
  }
}

void UserQuests::CompleteNpcSpeech(const wz::QuestTemplate& quest,
                                   const wz::QuestNpcSpeech& entry) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const std::string talked = game::quest::AppendNpcSpeech(
      user_.character_data().GetQuestEx(quest_id,
                                        game::quest::kNpcSpeechQuestExKey),
      entry);
  SetQuestEx(quest_id, game::quest::kNpcSpeechQuestExKey, talked);
  user_.socket().SendPacket(net::packets::quest::CompleteNpcSpeechSuccess());
  util::LogInfo("[Quest] {} talked to npc {} (order {}) for quest {}",
                user_.character_id(), entry.npc, entry.order, quest_id);
}

void UserQuests::LoadQuestTimers() {
  quest_timers_loaded_ = true;
  quest_timer_count_ = 0;
  const wz::QuestInfo& quests = wz::QuestInfo::Get();
  for (const game::character::QuestRecord& record :
       user_.character_data().quest_records()) {
    const wz::QuestTemplate* quest = quests.GetQuest(record.quest_id);
    if (quest == nullptr || quest->time_limit() <= 0 ||
        quest_timer_count_ == quest_timers_.size()) {
      continue;
    }
    const std::optional<int64_t> deadline =
        util::ParseInt64(user_.character_data().GetQuestEx(
            record.quest_id, game::quest::kQuestTimerEndQuestExKey));
    if (deadline) {
      quest_timers_[quest_timer_count_++] = {.quest_id = record.quest_id,
                                             .deadline = *deadline};
    }
  }
}

bool UserQuests::HasQuestTimerRoom(const uint16_t quest_id) const {
  const auto running = std::span(quest_timers_).first(quest_timer_count_);
  return quest_timer_count_ < quest_timers_.size() ||
         std::ranges::contains(running, quest_id, &QuestTimer::quest_id);
}

void UserQuests::StartQuestTimer(const wz::QuestTemplate& quest,
                                 const int64_t now) {
  if (!quest_timers_loaded_) {
    LoadQuestTimers();
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const int64_t limit_ms =
      static_cast<int64_t>(quest.time_limit()) * util::kMillisPerSecond;
  const int64_t deadline = now + limit_ms;
  const auto running = std::span(quest_timers_).first(quest_timer_count_);
  if (const auto found =
          std::ranges::find(running, quest_id, &QuestTimer::quest_id);
      found != running.end()) {
    found->deadline = deadline;
  } else if (quest_timer_count_ < quest_timers_.size()) {
    quest_timers_[quest_timer_count_++] = {.quest_id = quest_id,
                                           .deadline = deadline};
  } else {
    return;
  }
  std::ignore = user_.mutable_character_data().SetQuestEx(
      quest_id, game::quest::kQuestTimerEndQuestExKey,
      std::format("{}", deadline));
  user_.MarkDirty();
  const net::packets::quest::QuestTimer timer{
      .quest_id = quest_id,
      .remaining_ms = static_cast<uint32_t>(util::ClampToInt32(limit_ms))};
  user_.socket().SendPacket(net::packets::quest::UserQuestResultStartQuestTimer(
      std::span(&timer, 1)));
}

bool UserQuests::StopQuestTimer(const uint16_t quest_id) {
  if (!quest_timers_loaded_) {
    LoadQuestTimers();
  }
  const auto running = std::span(quest_timers_).first(quest_timer_count_);
  const auto found =
      std::ranges::find(running, quest_id, &QuestTimer::quest_id);
  if (found == running.end()) {
    return false;
  }
  quest_timers_[static_cast<size_t>(found - running.begin())] =
      quest_timers_[--quest_timer_count_];
  std::ignore = user_.mutable_character_data().SetQuestEx(
      quest_id, game::quest::kQuestTimerEndQuestExKey, {});
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::quest::UserQuestResultEndQuestTimer(quest_id));
  return true;
}

void UserQuests::SendQuestTimers(const int64_t now) {
  if (std::exchange(quest_timers_shown_, true)) {
    return;
  }
  if (!quest_timers_loaded_) {
    LoadQuestTimers();
  }
  if (quest_timer_count_ == 0) {
    return;
  }
  std::array<net::packets::quest::QuestTimer, kMaxQuestTimers> timers{};
  for (size_t index = 0; index < quest_timer_count_; ++index) {
    timers[index] = {
        .quest_id = quest_timers_[index].quest_id,
        .remaining_ms = static_cast<uint32_t>(util::ClampToInt32(
            std::max<int64_t>(quest_timers_[index].deadline - now, 0)))};
  }
  user_.socket().SendPacket(net::packets::quest::UserQuestResultStartQuestTimer(
      std::span(timers).first(quest_timer_count_)));
}

void UserQuests::UpdateQuestTimers(const int64_t now) {
  size_t index = 0;
  while (index < quest_timer_count_) {
    const QuestTimer timer = quest_timers_[index];
    if (timer.deadline > now) {
      ++index;
      continue;
    }
    quest_timers_[index] = quest_timers_[--quest_timer_count_];
    user_.socket().SendPacket(
        net::packets::quest::UserQuestResultActFailedTimeOver(timer.quest_id));
    std::ignore = user_.mutable_character_data().SetQuestEx(
        timer.quest_id, game::quest::kQuestTimerEndQuestExKey, {});
    if (game::quest::GetQuestState(user_.character_data(), timer.quest_id) ==
        game::quest::QuestState::kPerform) {
      user_.mutable_character_data().RemoveQuest(timer.quest_id);
      user_.socket().SendPacket(net::packets::quest::QuestRecordMessageNone(
          timer.quest_id, kKeepQuestComplete));
    }
    user_.MarkDirty();
    util::LogInfo("[Quest] {} quest {} ran out of time", user_.character_id(),
                  timer.quest_id);
  }
}

void UserQuests::UpdateQuestEntries(const int64_t now) {
  if (now < next_quest_entry_reset_) {
    return;
  }
  const std::chrono::system_clock::time_point at =
      util::SystemTimeFromUnixMillis(now);
  int64_t next = std::numeric_limits<int64_t>::max();
  for (const game::quest::QuestEntryGroup& group :
       game::quest::QuestEntryInfo::Get().groups()) {
    if (game::quest::QuestEntryResetDue(user_.character_data().records(), group,
                                        at)) {
      ResetQuestEntry(group, at);
    }
    next =
        std::min(next, util::UnixMillis(game::character::NextTimedRecordReset(
                           group.period, at)));
  }
  next_quest_entry_reset_ = next;
}

void UserQuests::ResetQuestEntry(
    const game::quest::QuestEntryGroup& group,
    const std::chrono::system_clock::time_point now) {
  // Marked first, or an unrecorded reset would repeat on every login
  if (!SetTimedRecord(group.record_key, group.period, 1, now)) {
    return;
  }
  const bool sent = user_.character_data_sent();
  game::character::CharacterData& data = user_.mutable_character_data();
  for (const uint16_t quest_id : group.quests) {
    if (sent) {
      ResetQuestWithoutAct(quest_id);
      continue;
    }
    const bool performed = data.RemoveQuest(quest_id);
    if (data.RemoveQuestComplete(quest_id) || performed) {
      user_.MarkDirty();
    }
  }
  for (const game::quest::QuestEntryCounter& counter : group.counters) {
    for (const std::string& key : counter.keys) {
      const std::string_view value = data.GetQuestEx(counter.quest_id, key);
      if (value.empty() || value == game::constants::kQuestEntryCounterReset) {
        continue;
      }
      if (sent) {
        SetQuestEx(counter.quest_id, key,
                   game::constants::kQuestEntryCounterReset);
      } else {
        std::ignore = data.SetQuestEx(counter.quest_id, key,
                                      game::constants::kQuestEntryCounterReset);
        user_.MarkDirty();
      }
    }
  }
  util::LogInfo("[Quest] {} quest entry {} reset ({} quests, {} counters)",
                user_.character_id(), group.key, group.quests.size(),
                group.counters.size());
}

UserQuests::UserQuests(User& user) : user_(user) {}

}  // namespace lonems::user

#include "server/channel/wait_queue.h"

#include <algorithm>
#include <asio/error_code.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "game/boss/boss_entry.h"
#include "game/character/character_data.h"
#include "game/constants/wait_queue_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/quest/quest_demand.h"
#include "net/packet.h"
#include "net/packets/user/wait_queue_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "world/party/party.h"
#include "wz/field_info.h"
#include "wz/waiting_lines_boss_info.h"

namespace lonems::server {

namespace {

namespace wait_queue_packets = net::packets::wait_queue;
using wait_queue_packets::BossPartyCheckResult;
using wait_queue_packets::WaitQueueNotice;
using wait_queue_packets::WaitQueueRefuseReason;
using wait_queue_packets::WaitQueueReponseType;

constexpr size_t kMaxGroupSize = world::party::kMaxPartyMembers;
// A type 8 without a field clears CWvsContext+30480, closing CUIWaitQueue
constexpr uint32_t kNoWaitQueueField = 0;

const game::constants::WaitQueueDestination* FindDestination(
    const uint32_t waiting_queue_id) {
  for (const game::constants::WaitQueueDestination& destination :
       game::constants::kWaitQueueDestinations) {
    if (destination.waiting_queue_id == waiting_queue_id) {
      return &destination;
    }
  }
  return nullptr;
}

bool IsGradeOfType(const wz::WaitingLinesBossGradeInfo& grade,
                   const uint32_t queue_type) {
  return grade.waiting_queue_type.has_value() &&
         std::to_underlying(*grade.waiting_queue_type) == queue_type;
}

constexpr user::UserActivities kMoveBlockers{
    user::UserActivity::kConversation,
    user::UserActivity::kShop,
    user::UserActivity::kTrunkMove,
    user::UserActivity::kMiniRoom,
    user::UserActivity::kMiniRoomSave,
    user::UserActivity::kRewardBoxClaim,
    user::UserActivity::kDirectionMode,
    user::UserActivity::kInGameDirectionMode};

bool CanMove(const user::User& user) {
  const game::field::Field* field = user.field();
  return field != nullptr && user.state() == user::UserState::kInField &&
         field->instance() == nullptr &&
         user.character_data().character_stat().hp > 0 &&
         !user.Busy(kMoveBlockers);
}

// CTabBoss::SetAllowedBoss 0x132C230: IsAllowedLevel and GetAllowedQuest
bool MeetsGrade(const user::User& user,
                const wz::WaitingLinesBossGradeInfo& grade) {
  const game::character::CharacterData& character = user.character_data();
  const game::character::CharacterStat& stat = character.character_stat();
  if (!grade.IsAllowedLevel(stat.level)) {
    return false;
  }
  return std::ranges::all_of(
      grade.DemandQuestsFor(stat.job),
      [&character](const wz::WaitingLinesQuestIdState& quest) {
        return quest.state == wz::kQuestDemandComplete
                   ? game::quest::GetQuestState(character, quest.quest_id) ==
                         game::quest::QuestState::kComplete
                   : character.GetQuest(quest.quest_id) == quest.state;
      });
}

BossPartyCheckResult ToCheckResult(const WaitQueueCheck check) {
  switch (check) {
    case WaitQueueCheck::kAllowed:
    // LP 710 has no text for these. CP 430 refuses them with its own
    case WaitQueueCheck::kFullParty:
    case WaitQueueCheck::kNoDestination:
      return BossPartyCheckResult::kAllowed;
    case WaitQueueCheck::kNotHere:
      return BossPartyCheckResult::kQueueUnavailableHere;
    case WaitQueueCheck::kCannotMove:
      return BossPartyCheckResult::kMemberCannotMove;
    case WaitQueueCheck::kLevelOrQuest:
      return BossPartyCheckResult::kMemberRequirement;
    case WaitQueueCheck::kMemberOffline:
      return BossPartyCheckResult::kMemberOffline;
    case WaitQueueCheck::kEntryLimit:
      return BossPartyCheckResult::kEntryLimit;
    case WaitQueueCheck::kInvalid:
    case WaitQueueCheck::kPartyMember:
    case WaitQueueCheck::kAlreadyWaiting:
      return BossPartyCheckResult::kFailed;
  }
  return BossPartyCheckResult::kFailed;
}

WaitQueueRefuseReason ToRefuseReason(const WaitQueueCheck check) {
  switch (check) {
    case WaitQueueCheck::kAllowed:
      return WaitQueueRefuseReason::kNone;
    case WaitQueueCheck::kInvalid:
      return WaitQueueRefuseReason::kInvalidRequest;
    case WaitQueueCheck::kNotHere:
      return WaitQueueRefuseReason::kQueueUnavailableHere;
    case WaitQueueCheck::kCannotMove:
      return WaitQueueRefuseReason::kTryLater;
    case WaitQueueCheck::kLevelOrQuest:
      return WaitQueueRefuseReason::kLevel;
    case WaitQueueCheck::kMemberOffline:
      return WaitQueueRefuseReason::kNotSameChannel;
    case WaitQueueCheck::kPartyMember:
      return WaitQueueRefuseReason::kPartyMember;
    case WaitQueueCheck::kFullParty:
      return WaitQueueRefuseReason::kFullParty;
    case WaitQueueCheck::kAlreadyWaiting:
      return WaitQueueRefuseReason::kRequestInProgress;
    case WaitQueueCheck::kNoDestination:
    case WaitQueueCheck::kEntryLimit:
      return WaitQueueRefuseReason::kContentUnavailable;
  }
  return WaitQueueRefuseReason::kInvalidRequest;
}

void SendRefuse(const user::User& user, const uint32_t queue_type,
                const uint32_t queue_id, const WaitQueueCheck check) {
  user.socket().SendPacket(wait_queue_packets::WaitQueueReponse(
      user.character_id(), WaitQueueReponseType::kRefuse, queue_type, queue_id,
      WaitQueueNotice::kNone, ToRefuseReason(check), kNoWaitQueueField));
}

}  // namespace

bool WaitQueue::Entry::Has(const uint32_t character_id) const {
  return std::ranges::find(character_ids.begin(), character_ids.begin() + count,
                           character_id) != character_ids.begin() + count;
}

bool WaitQueue::ReadyCheck::IsReady(const uint32_t character_id) const {
  return std::ranges::find(ready_ids, character_id) != ready_ids.end();
}

bool WaitQueue::ReadyCheck::IsReady(const Entry& entry) const {
  for (size_t index = 0; index < entry.count; ++index) {
    if (!IsReady(entry.character_ids[index])) {
      return false;
    }
  }
  return true;
}

bool WaitQueue::ReadyCheck::AllReady() const {
  return std::ranges::all_of(
      matched, [this](const Entry& entry) { return IsReady(entry); });
}

WaitQueue::WaitQueue(ChannelServer& server)
    : server_(server), timer_(server.game_context()) {}

WaitQueueCheck WaitQueue::CheckGroup(const user::User& user,
                                     const wz::WaitingLinesBossGradeInfo& grade,
                                     Group& group) const {
  const game::field::Field* field = user.field();
  if (field == nullptr || field->instance() != nullptr) {
    return WaitQueueCheck::kNotHere;
  }
  const world::party::PartyMembers& party = user.party_members();
  if (party.party_id == 0) {
    group.users[group.count++] = server_.FindUser(user.character_id());
  } else {
    if (party.leader_id != user.character_id()) {
      return WaitQueueCheck::kPartyMember;
    }
    group.party = true;
    for (const uint32_t member_id : party.character_ids) {
      if (member_id == 0) {
        continue;
      }
      user::User* member = server_.FindUser(member_id);
      if (member == nullptr) {
        return WaitQueueCheck::kMemberOffline;
      }
      group.users[group.count++] = member;
    }
  }
  if (group.count == 0 || group.users[0] == nullptr) {
    return WaitQueueCheck::kInvalid;
  }
  const game::boss::BossEntryGroup* boss_entry =
      game::boss::BossEntryInfo::Get().FindByGrade(grade.boss_index,
                                                   grade.difficulty);
  const std::chrono::system_clock::time_point now =
      std::chrono::system_clock::now();
  for (size_t index = 0; index < group.count; ++index) {
    const user::User& member = *group.users[index];
    if (line_of_.contains(member.character_id())) {
      return WaitQueueCheck::kAlreadyWaiting;
    }
    if (!CanMove(member)) {
      return WaitQueueCheck::kCannotMove;
    }
    if (!MeetsGrade(member, grade)) {
      return WaitQueueCheck::kLevelOrQuest;
    }
    if (boss_entry != nullptr &&
        game::boss::BossEntriesLeft(member.character_data().records(),
                                    *boss_entry, now) == 0) {
      return WaitQueueCheck::kEntryLimit;
    }
  }
  if (group.count >= kMaxGroupSize) {
    return WaitQueueCheck::kFullParty;
  }
  return WaitQueueCheck::kAllowed;
}

void WaitQueue::CheckBossParty(user::User& user, const uint32_t queue_type,
                               const uint32_t queue_id,
                               const int32_t boss_index,
                               const int32_t difficulty) {
  const wz::WaitingLinesBossGradeInfo* grade =
      wz::WaitingLinesBossInfo::Get().GetBossCon(boss_index, difficulty);
  WaitQueueCheck check = WaitQueueCheck::kInvalid;
  if (grade != nullptr && grade->waiting_queue_id == queue_id &&
      IsGradeOfType(*grade, queue_type)) {
    Group group;
    check = CheckGroup(user, *grade, group);
  }
  user.socket().SendPacket(
      wait_queue_packets::BossPartyCheckDone(ToCheckResult(check)));
}

void WaitQueue::Register(user::User& user, const uint32_t queue_type,
                         const uint32_t queue_id) {
  const wz::WaitingLinesBossGradeInfo* grade =
      wz::WaitingLinesBossInfo::Get().GetBossGradeInfoByWaitingQueueID(
          queue_id);
  if (grade == nullptr || !IsGradeOfType(*grade, queue_type)) {
    SendRefuse(user, queue_type, queue_id, WaitQueueCheck::kInvalid);
    return;
  }
  const game::constants::WaitQueueDestination* destination =
      FindDestination(queue_id);
  if (destination == nullptr ||
      wz::FieldInfo::Get().GetField(destination->field_id) == nullptr) {
    SendRefuse(user, queue_type, queue_id, WaitQueueCheck::kNoDestination);
    return;
  }
  Group group;
  const WaitQueueCheck check = CheckGroup(user, *grade, group);
  if (check != WaitQueueCheck::kAllowed) {
    SendRefuse(user, queue_type, queue_id, check);
    return;
  }
  Line* line = FindLine(queue_id);
  if (line == nullptr) {
    lines_.push_back(Line{.grade = grade,
                          .queue_type = queue_type,
                          .field_id = destination->field_id,
                          .portal = destination->portal,
                          .waiting = {},
                          .ready_check = std::nullopt});
    line = &lines_.back();
  }
  const WaitQueueClock::time_point now = WaitQueueClock::now();
  Entry entry{.character_ids = {},
              .count = group.count,
              .party = group.party,
              .registered = now};
  for (size_t index = 0; index < group.count; ++index) {
    const uint32_t character_id = group.users[index]->character_id();
    entry.character_ids[index] = character_id;
    line_of_.insert_or_assign(character_id, queue_id);
    Send(character_id, *line, WaitQueueReponseType::kRegister,
         WaitQueueNotice::kRegistered, static_cast<uint32_t>(line->field_id));
  }
  line->waiting.push_back(entry);
  util::LogInfo(
      "[WaitQueue] {} joins line {} ({} {}) with {} on {}.",
      user.character_id(), queue_id,
      wz::WaitingLinesBossInfo::Get().GetBossInfo(grade->boss_index)->name,
      grade->difficulty, group.count, server_.name());
  TryMatch(*line, now);
  ScheduleTick();
}

void WaitQueue::Cancel(const user::User& user, const uint32_t queue_type,
                       const uint32_t queue_id) {
  if (!line_of_.contains(user.character_id())) {
    user.socket().SendPacket(wait_queue_packets::WaitQueueReponse(
        user.character_id(), WaitQueueReponseType::kClear, queue_type, queue_id,
        WaitQueueNotice::kNone, WaitQueueRefuseReason::kNone,
        kNoWaitQueueField));
    return;
  }
  Remove(user.character_id(), WaitQueueNotice::kDeleted,
         WaitQueueNotice::kDeleted, true);
}

void WaitQueue::AnswerReady(const user::User& user, const bool ready) {
  const uint32_t character_id = user.character_id();
  const auto found = line_of_.find(character_id);
  if (found == line_of_.end()) {
    return;
  }
  Line* line = FindLine(found->second);
  if (line == nullptr || !line->ready_check ||
      std::ranges::none_of(line->ready_check->matched,
                           [character_id](const Entry& entry) {
                             return entry.Has(character_id);
                           })) {
    return;
  }
  if (!ready) {
    Remove(character_id, WaitQueueNotice::kDeleted, WaitQueueNotice::kDeleted,
           true);
    return;
  }
  ReadyCheck& check = *line->ready_check;
  if (!check.IsReady(character_id)) {
    check.ready_ids.push_back(character_id);
  }
  if (check.AllReady()) {
    Enter(*line);
  }
}

void WaitQueue::OnUserLeave(const uint32_t character_id) {
  if (line_of_.contains(character_id)) {
    Remove(character_id, WaitQueueNotice::kNone, WaitQueueNotice::kFailed,
           false);
  }
}

void WaitQueue::Stop() {
  stopped_ = true;
  timer_.cancel();
}

WaitQueue::Line* WaitQueue::FindLine(const uint32_t queue_id) {
  const auto found = std::ranges::find_if(lines_, [queue_id](const Line& line) {
    return line.grade->waiting_queue_id == queue_id;
  });
  return found != lines_.end() ? &*found : nullptr;
}

void WaitQueue::Remove(const uint32_t character_id, const WaitQueueNotice self,
                       const WaitQueueNotice members, const bool tell_self) {
  const auto found = line_of_.find(character_id);
  if (found == line_of_.end()) {
    return;
  }
  Line* line = FindLine(found->second);
  if (line == nullptr) {
    line_of_.erase(found);
    return;
  }
  const auto has = [character_id](const Entry& entry) {
    return entry.Has(character_id);
  };
  bool matched = false;
  auto entry = std::ranges::find_if(line->waiting, has);
  if (entry == line->waiting.end()) {
    if (line->ready_check) {
      entry = std::ranges::find_if(line->ready_check->matched, has);
      matched = entry != line->ready_check->matched.end();
    }
    if (!matched) {
      line_of_.erase(found);
      return;
    }
  }
  for (size_t index = 0; index < entry->count; ++index) {
    const uint32_t id = entry->character_ids[index];
    line_of_.erase(id);
    if (line->ready_check) {
      std::erase(line->ready_check->ready_ids, id);
    }
    if (id != character_id) {
      Send(id, *line, WaitQueueReponseType::kRegister, members,
           kNoWaitQueueField);
    } else if (tell_self) {
      Send(id, *line, WaitQueueReponseType::kRegister, self, kNoWaitQueueField);
    }
  }
  util::LogInfo("[WaitQueue] {} leaves line {} with {} on {}.", character_id,
                line->grade->waiting_queue_id, entry->count, server_.name());
  if (matched) {
    line->ready_check->matched.erase(entry);
    AfterMatchedLeft(*line, WaitQueueClock::now());
  } else {
    line->waiting.erase(entry);
  }
}

void WaitQueue::AfterMatchedLeft(Line& line,
                                 const WaitQueueClock::time_point now) {
  if (!line.ready_check) {
    return;
  }
  if (line.ready_check->matched.empty()) {
    line.ready_check.reset();
    TryMatch(line, now);
    return;
  }
  for (const Entry& entry : line.ready_check->matched) {
    for (size_t index = 0; index < entry.count; ++index) {
      Send(entry.character_ids[index], line, WaitQueueReponseType::kRegister,
           WaitQueueNotice::kOtherCanceled,
           static_cast<uint32_t>(line.field_id));
    }
  }
  if (line.ready_check->AllReady()) {
    Enter(line);
  }
}

void WaitQueue::TryMatch(Line& line, const WaitQueueClock::time_point now) {
  if (line.ready_check || line.waiting.empty()) {
    return;
  }
  std::vector<Entry> group;
  size_t total = 0;
  bool has_party = false;
  for (const Entry& entry : line.waiting) {
    if (total + entry.count > kMaxGroupSize || (entry.party && has_party)) {
      continue;
    }
    group.push_back(entry);
    total += entry.count;
    has_party = has_party || entry.party;
  }
  if (total < kMaxGroupSize && now - line.waiting.front().registered <
                                   game::constants::kWaitQueueMatchTime) {
    return;
  }
  for (const Entry& entry : group) {
    std::erase_if(line.waiting, [&entry](const Entry& waiting) {
      return waiting.character_ids == entry.character_ids;
    });
  }
  line.ready_check =
      ReadyCheck{.matched = std::move(group),
                 .ready_ids = {},
                 .deadline = now + game::constants::kWaitQueueReadyTime};
  for (const Entry& entry : line.ready_check->matched) {
    for (size_t index = 0; index < entry.count; ++index) {
      Send(entry.character_ids[index], line, WaitQueueReponseType::kReadyCheck,
           WaitQueueNotice::kNone, kNoWaitQueueField);
    }
  }
  util::LogInfo("[WaitQueue] Line {} matched {} on {}.",
                line.grade->waiting_queue_id, total, server_.name());
}

void WaitQueue::EndReadyCheck(Line& line,
                              const WaitQueueClock::time_point now) {
  if (!line.ready_check) {
    return;
  }
  ReadyCheck& check = *line.ready_check;
  std::erase_if(check.matched, [this, &line, &check](const Entry& entry) {
    if (check.IsReady(entry)) {
      return false;
    }
    for (size_t index = 0; index < entry.count; ++index) {
      line_of_.erase(entry.character_ids[index]);
      Send(entry.character_ids[index], line, WaitQueueReponseType::kRegister,
           WaitQueueNotice::kTimedOut, kNoWaitQueueField);
    }
    return true;
  });
  if (check.matched.empty()) {
    line.ready_check.reset();
    TryMatch(line, now);
    return;
  }
  Enter(line);
}

void WaitQueue::Enter(Line& line) {
  if (!line.ready_check) {
    return;
  }
  const std::vector<Entry> matched = std::move(line.ready_check->matched);
  line.ready_check.reset();
  std::vector<user::User*> users;
  for (const Entry& entry : matched) {
    for (size_t index = 0; index < entry.count; ++index) {
      const uint32_t character_id = entry.character_ids[index];
      line_of_.erase(character_id);
      user::User* user = server_.FindUser(character_id);
      if (user == nullptr) {
        continue;
      }
      if (!CanMove(*user)) {
        Send(character_id, line, WaitQueueReponseType::kRegister,
             WaitQueueNotice::kFailed, kNoWaitQueueField);
        continue;
      }
      users.push_back(user);
    }
  }
  if (users.empty()) {
    return;
  }
  const auto leader = std::ranges::find_if(users, [](const user::User* user) {
    const world::party::PartyMembers& party = user->party_members();
    return party.party_id != 0 && party.leader_id == user->character_id();
  });
  const user::User* party_leader =
      leader != users.end() ? *leader : users.front();
  std::vector<uint32_t> member_ids;
  for (const user::User* user : users) {
    if (user != party_leader) {
      member_ids.push_back(user->character_id());
    }
  }
  if (!member_ids.empty()) {
    server_.party_service().FormParty(party_leader->character_id(),
                                      std::move(member_ids));
  }
  util::LogInfo("[WaitQueue] Line {} sends {} to field {} on {}.",
                line.grade->waiting_queue_id, users.size(), line.field_id,
                server_.name());
  const game::field::TransferTarget target{
      .field_id = line.field_id,
      .instance = game::field::kSharedInstance,
      .portal = line.portal,
      .spawn_position = std::nullopt,
      .revive = false,
      .white_fade_in_out = false,
      .overlap_screen = false};
  for (user::User* user : users) {
    Send(user->character_id(), line, WaitQueueReponseType::kClearOnEntry,
         WaitQueueNotice::kNone, kNoWaitQueueField);
    server_.field_manager().TransferUser(*user, target,
                                         game::field::FieldClock::now());
  }
}

void WaitQueue::Tick() {
  const WaitQueueClock::time_point now = WaitQueueClock::now();
  for (Line& line : lines_) {
    if (!line.ready_check) {
      TryMatch(line, now);
    } else if (now >= line.ready_check->deadline) {
      EndReadyCheck(line, now);
    }
  }
  std::erase_if(lines_, [](const Line& line) {
    return !line.ready_check && line.waiting.empty();
  });
  ScheduleTick();
}

void WaitQueue::ScheduleTick() {
  if (ticking_ || stopped_ || lines_.empty()) {
    return;
  }
  ticking_ = true;
  timer_.expires_after(game::constants::kWaitQueueTickInterval);
  timer_.async_wait([this](const asio::error_code& error) {
    ticking_ = false;
    if (error || stopped_) {
      return;
    }
    Tick();
  });
}

void WaitQueue::Send(const uint32_t character_id, const Line& line,
                     const WaitQueueReponseType type,
                     const WaitQueueNotice notice,
                     const uint32_t field_id) const {
  const user::User* user = server_.FindUser(character_id);
  if (user == nullptr) {
    return;
  }
  user->socket().SendPacket(wait_queue_packets::WaitQueueReponse(
      character_id, type, line.queue_type, line.grade->waiting_queue_id, notice,
      WaitQueueRefuseReason::kNone, field_id));
}

}  // namespace lonems::server

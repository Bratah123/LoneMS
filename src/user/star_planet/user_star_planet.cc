#include "user/star_planet/user_star_planet.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <string_view>
#include <utility>

#include "account/account.h"
#include "db/account_repository.h"
#include "db/star_planet_repository.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "net/client_socket.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/user/star_planet_rank_packet.h"
#include "server/server_settings.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"

namespace lonems::user {

namespace {

namespace sp = game::star_planet;
namespace spc = game::constants;
using net::packets::star_planet::StarPlanetGradeChange;

[[nodiscard]] StarPlanetGradeChange GradeChangeOf(const int32_t before,
                                                  const int32_t after) {
  if (after > before) {
    return StarPlanetGradeChange::kUp;
  }
  return after < before ? StarPlanetGradeChange::kDown
                        : StarPlanetGradeChange::kNone;
}

constexpr std::chrono::seconds kStarPlanetRankRequestInterval{5};
constexpr std::chrono::seconds kStarPlanetSearchRequestInterval{10};

// The others sum placement points over the round
[[nodiscard]] bool IsBestScoreGame(const sp::StarPlanetMiniGame game) {
  return game == sp::StarPlanetMiniGame::kSpeedRps ||
         game == sp::StarPlanetMiniGame::kAttackTyping;
}

}  // namespace

UserStarPlanet::UserStarPlanet(User& user) : user_(user) {}

void UserStarPlanet::SetBoard(sp::StarPlanetBoardPtr board) {
  board_ = std::move(board);
}

const game::character::StarPlanetRecord& UserStarPlanet::record() const {
  return sp::StarPlanetRecordOf(user_.character_data().records());
}

game::character::StarPlanetRecord& UserStarPlanet::mutable_record() {
  return sp::MutableStarPlanetRecord(
      user_.mutable_character_data().mutable_records());
}

int32_t UserStarPlanet::grade(const int64_t now) const {
  return sp::GradeOf(record(), now);
}

sp::StarPlanetRank UserStarPlanet::MakeRank(const int64_t now,
                                            const uint8_t index) const {
  return sp::MakeStarPlanetRank(user_.character_data().records(), board_.get(),
                                user_.character_id(), now, index);
}

void UserStarPlanet::OnSetField(const bool character_data) {
  SendTrendShopLook();
  if (!character_data || board_ == nullptr) {
    return;
  }
  if (const game::field::Field* field = user_.field();
      field != nullptr && spc::IsStarPlanetField(field->field_id())) {
    RefreshDay();
  }
  SendPointQuestEx();
  SendShiningStarQuestEx();
  SendHighScoreQuestEx();
  if (record().matching_penalty_until > util::NowUnixMillis()) {
    SendPenaltyQuestEx();
  }
}

void UserStarPlanet::SendPointQuestEx() const {
  user_.socket().SendPacket(net::packets::quest::QuestRecordExMessage(
      spc::kStarPlanetPointQuestEx,
      sp::StarPlanetPointQuestEx(user_.character_data().records())));
}

void UserStarPlanet::SendShiningStarQuestEx() const {
  user_.socket().SendPacket(net::packets::quest::QuestRecordExMessage(
      spc::kStarPlanetShiningStarQuestEx, sp::ShiningStarQuestEx(record())));
}

void UserStarPlanet::SendPenaltyQuestEx() const {
  user_.socket().SendPacket(net::packets::quest::QuestRecordExMessage(
      spc::kStarPlanetPenaltyQuestEx, sp::MatchingPenaltyQuestEx(record())));
}

void UserStarPlanet::SendHighScoreQuestEx() const {
  user_.socket().SendPacket(net::packets::quest::QuestRecordExMessage(
      spc::kStarPlanetHighScoreQuestEx,
      sp::HighScoreQuestEx(user_.character_data().records())));
}

void UserStarPlanet::BroadcastPointInfo(const int32_t grade_before,
                                        const int64_t now,
                                        const uint8_t index) {
  if (board_ == nullptr) {
    return;
  }
  const net::OutPacket packet =
      net::packets::star_planet::UserStarPlanetPointInfo(
          user_.character_id(), MakeRank(now, index),
          GradeChangeOf(grade_before, grade(now)));
  if (game::field::Field* field = user_.field(); field != nullptr) {
    field->user_pool().Broadcast(packet, nullptr);
  } else {
    user_.socket().SendPacket(packet);
  }
}

void UserStarPlanet::SendPointInfo(const uint8_t index,
                                   const int64_t now) const {
  if (board_ == nullptr) {
    return;
  }
  user_.socket().SendPacket(net::packets::star_planet::UserStarPlanetPointInfo(
      user_.character_id(), MakeRank(now, index),
      StarPlanetGradeChange::kNone));
}

void UserStarPlanet::ResetDayIfNeeded(const int64_t now) {
  user_.quests().UpdateQuestEntries(now);
  StartDailyGoals();
  const int32_t today = sp::StarPlanetDay(now);
  if (record().daily_day == today) {
    return;
  }
  game::character::StarPlanetRecord& saved = mutable_record();
  saved.daily_day = today;
  saved.daily_star_point = 0;
  OnNewDay();
}

void UserStarPlanet::AddStarPoint(const int32_t amount,
                                  const std::string_view reason) {
  if (amount == 0) {
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const int32_t grade_before = grade(now);
  ResetDayIfNeeded(now);
  game::character::StarPlanetRecord& saved = mutable_record();
  saved.star_point = std::max(0, saved.star_point + amount);
  if (amount > 0) {
    saved.round_star_point += amount;
    saved.daily_star_point += amount;
  }
  user_.MarkDirty();
  util::LogInfo("[StarPlanet] character {} star point {:+} ({}) -> {}",
                user_.character_id(), amount, reason, saved.star_point);
  BroadcastPointInfo(grade_before, now);
  OnGradeChanged(grade_before, now);
  SendPointQuestEx();
  Report();
}

void UserStarPlanet::ApplyResult(const StarPlanetOutcome& outcome) {
  const int64_t now = util::NowUnixMillis();
  PendingStarPlanetResult pending{.game = outcome.game,
                                  .matching_type = outcome.matching_type,
                                  .result = outcome.result};
  if (outcome.matching_type == StarPlanetMatchingType::kPartyPlay) {
    pending_result_ = pending;
    return;
  }
  const int32_t grade_before = grade(now);
  ResetDayIfNeeded(now);
  game::character::StarPlanetGameRecord& game = sp::MutableStarPlanetGame(
      user_.mutable_character_data().mutable_records(), outcome.game);
  if (outcome.played) {
    ++game.play_count;
    game.rank_sum += outcome.placement;
    game.win_count += outcome.win ? 1 : 0;
    game.lose_count += outcome.lose ? 1 : 0;
    game.draw_count += outcome.draw ? 1 : 0;
    game.high_score = std::max(game.high_score, outcome.score);
    if (IsBestScoreGame(outcome.game)) {
      game.rank_score = std::max(game.rank_score, outcome.rank_points);
    } else {
      game.rank_score += outcome.rank_points;
    }
  }
  if (!outcome.forfeit) {
    CountDailyGoal(outcome);
  }
  const bool matched = !outcome.forfeit && outcome.matching_type ==
                                               StarPlanetMatchingType::kMatched;
  game::character::StarPlanetRecord& saved = mutable_record();
  const int32_t star_points = std::max(0, outcome.star_points) +
                              (matched ? FortuneStarPointBonus(now) : 0);
  saved.star_point += star_points;
  saved.round_star_point += star_points;
  saved.daily_star_point += star_points;
  pending.star_points = star_points;
  pending.reward_points = GrantRewardPoints(
      outcome.reward_points + (matched ? FortuneRewardPointBonus(now) : 0),
      now);
  if (!outcome.forfeit) {
    pending_result_ = pending;
  }
  user_.MarkDirty();
  util::LogInfo(
      "[StarPlanet] character {} game {} result {} star point +{} reward "
      "point +{}",
      user_.character_id(), std::to_underlying(outcome.game), outcome.result,
      pending.star_points, pending.reward_points);
  BroadcastPointInfo(grade_before, now);
  OnGradeChanged(grade_before, now);
  SendPointQuestEx();
  SendHighScoreQuestEx();
  Report();
}

bool UserStarPlanet::SettleRound() {
  if (board_ == nullptr || record().settled_round >= board_->round_id) {
    return false;
  }
  game::character::StarPlanetRecord& saved = mutable_record();
  const int32_t missed = board_->round_id - saved.settled_round;
  const bool first_round = saved.settled_round == 0;
  for (int32_t step = 0; !first_round && step < missed; ++step) {
    if (sp::GradeOfStarPoint(saved.star_point) <
            spc::kStarPlanetRetentionMinGrade &&
        saved.round_star_point == 0) {
      break;
    }
    saved.star_point =
        sp::SettleStarPoint(saved.star_point, saved.round_star_point);
    saved.round_star_point = 0;
  }
  if (!first_round) {
    for (game::character::StarPlanetGameRecord& game :
         user_.mutable_character_data().mutable_records().star_planet_games) {
      game.rank_score = 0;
    }
  }
  saved.settled_round = board_->round_id;
  if (const sp::StarPlanetShiningStar* star =
          board_->FindShiningStar(user_.character_id());
      star != nullptr && !first_round) {
    saved.shining_star_expire = board_->round_end;
    ++saved.shining_star_count;
    saved.notice_pending = 1;
    saved.notice_type = star->notice_type;
    saved.notice_rank = star->notice_rank;
  }
  user_.MarkDirty();
  OnRoundSettled();
  return true;
}

int32_t UserStarPlanet::GrantRewardPoints(const int32_t amount,
                                          const int64_t now) {
  if (amount <= 0 || data_ == nullptr) {
    return 0;
  }
  account::Account& account = user_.mutable_account();
  db::AccountStarPlanetRow rewards = account.star_planet_rewards();
  if (const int32_t today = sp::StarPlanetDay(now);
      rewards.reward_day != today) {
    rewards = {.reward_day = today, .reward_point = 0};
  }
  const int32_t given = std::min(
      amount,
      std::max(0, data_->reward_point_daily_cap - rewards.reward_point));
  if (given == 0) {
    return 0;
  }
  int64_t request_id = 0;
  if (!account.CanAppendCharge(db::CashCurrency::kRewardPoint,
                               account::kRewardPointChargeWorld, given)) {
    const std::optional<int64_t> serial = user_.inventory().TakeSerialNumber();
    if (!serial) {
      util::LogWarn(
          "[StarPlanet] character {} lost {} Reward Points: no serial number",
          user_.character_id(), given);
      return 0;
    }
    request_id = *serial;
  }
  account.AddRewardPoint(given, request_id);
  rewards.reward_point += given;
  account.set_star_planet_rewards(rewards);
  user_.MarkDirty();
  return given;
}

std::optional<PendingStarPlanetResult> UserStarPlanet::TakePendingResult() {
  return std::exchange(pending_result_, std::nullopt);
}

bool UserStarPlanet::TryMatchingRequest(
    const std::chrono::steady_clock::time_point now) {
  // Under the 500 ms the client's own button timer waits, for jitter
  constexpr std::chrono::milliseconds kMatchingRequestInterval{250};
  if (now - last_matching_request_ < kMatchingRequestInterval) {
    return false;
  }
  last_matching_request_ = now;
  return true;
}

bool UserStarPlanet::TryRankerListRequest(
    const uint8_t index, const std::chrono::steady_clock::time_point now) {
  if (index >= last_ranker_list_request_.size() ||
      now - last_ranker_list_request_[index] < kStarPlanetRankRequestInterval) {
    return false;
  }
  last_ranker_list_request_[index] = now;
  return true;
}

bool UserStarPlanet::TryRankInfoRequest(
    const uint8_t index, const std::chrono::steady_clock::time_point now) {
  if (index >= last_rank_info_request_.size() ||
      now - last_rank_info_request_[index] < kStarPlanetRankRequestInterval) {
    return false;
  }
  last_rank_info_request_[index] = now;
  return true;
}

bool UserStarPlanet::TrySearchRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_search_request_ < kStarPlanetSearchRequestInterval) {
    return false;
  }
  last_search_request_ = now;
  return true;
}

std::expected<game::field::TransferTarget, std::string_view>
UserStarPlanet::EnterStarPlanet(const bool in_script) {
  constexpr UserActivities kEnterBlockers{
      UserActivity::kShop,          UserActivity::kTrunk,
      UserActivity::kTrunkMove,     UserActivity::kMiniRoom,
      UserActivity::kMiniRoomSave,  UserActivity::kRewardBoxClaim,
      UserActivity::kDirectionMode, UserActivity::kInGameDirectionMode,
      UserActivity::kStoreBank,     UserActivity::kGachapon};
  game::field::Field* field = user_.field();
  if (!server::GetServerSettings().IsStarPlanetOpen()) {
    return std::unexpected("Star Planet is closed on this server.");
  }
  if (field == nullptr || spc::IsStarPlanetField(field->field_id()) ||
      spc::IsStarPlanetWaitingAndGatewayField(field->field_id())) {
    return std::unexpected("You are already in Star Planet.");
  }
  if (user_.dead()) {
    return std::unexpected("You cannot go to Star Planet while dead.");
  }
  if (field->instance() != nullptr || user_.mini_room().mini_room_sn() != 0 ||
      user_.Busy(kEnterBlockers) ||
      (!in_script && user_.Busy({UserActivity::kConversation}))) {
    return std::unexpected("You cannot go to Star Planet right now.");
  }
  if (user_.character_data().character_stat().level <
      spc::kStarPlanetMinLevel) {
    return std::unexpected(
        "You must be level 33 or higher to enter Star Planet.");
  }
  game::character::StarPlanetRecord& saved = mutable_record();
  saved.return_field = field->field_id();
  saved.return_portal = static_cast<uint8_t>(field->NearestStartPoint(
      user_.position(), user_.character_data().character_stat().portal));
  user_.MarkDirty();
  util::LogInfo("[StarPlanet] character {} enters from field {} portal {}",
                user_.character_id(), saved.return_field, saved.return_portal);
  game::field::TransferTarget lobby;
  lobby.field_id = spc::kStarPlanetLobbyFirst;
  return lobby;
}

bool UserStarPlanet::TryUserCountRequest(const int64_t steady_now) {
  if (steady_now < next_user_count_request_) {
    return false;
  }
  next_user_count_request_ =
      steady_now + spc::kStarPlanetUserCountRequestMillis;
  return true;
}

game::field::TransferTarget UserStarPlanet::LeaveStarPlanet() const {
  const game::character::StarPlanetRecord& saved = record();
  const int32_t field_id = saved.return_field;
  game::field::TransferTarget back;
  if (field_id == 0 || spc::IsStarPlanetField(field_id) ||
      spc::IsStarPlanetWaitingAndGatewayField(field_id) ||
      wz::FieldInfo::Get().GetField(field_id) == nullptr) {
    back.field_id = spc::kStarPlanetFallbackReturnField;
    return back;
  }
  back.field_id = field_id;
  back.portal = saved.return_portal;
  return back;
}

void UserStarPlanet::Report() const {
  if (WorldNotifier* notifier = user_.world_notifier(); notifier != nullptr) {
    notifier->OnStarPlanetRecordChanged(user_);
  }
}

}  // namespace lonems::user

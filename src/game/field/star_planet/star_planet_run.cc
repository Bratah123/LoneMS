#include "game/field/star_planet/star_planet_run.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_records.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_data.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/star_planet_result_packet.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"

namespace lonems::game::field::star_planet {

namespace {

using constants::StarPlanetMiniGame;
using user::StarPlanetMatchingType;
using user::StarPlanetOutcome;

constexpr std::string_view kStarPlanetEnterGraceTimer = "starPlanetEnterGrace";
// get_starplanet_game_name 0xD42530 knows no id above 9
constexpr size_t kStarPlanetRunSlots = 10;

// CUIStarPlanetMiniGameResult::DrawResult 0x12A2B10 Yut banners
enum class StarPlanetYutResult : int32_t {
  kWin = 1,
  kDraw = 2,
  kLose = 3,
};

std::array<StarPlanetRunFactory, kStarPlanetRunSlots>&
StarPlanetRunFactories() {
  static std::array<StarPlanetRunFactory, kStarPlanetRunSlots> factories{};
  return factories;
}

bool IsStarPlanetScoreGame(const StarPlanetMiniGame game) {
  return game == StarPlanetMiniGame::kSpeedRps ||
         game == StarPlanetMiniGame::kAttackTyping;
}

template <typename T, size_t N>
T StarPlanetAtPlacement(const std::array<T, N>& table,
                        const int32_t placement) {
  if (placement < 1 || std::cmp_greater(placement, N)) {
    return T{};
  }
  return table[static_cast<size_t>(placement - 1)];
}

}  // namespace

StarPlanetRun::StarPlanetRun(StarPlanetRunStart start)
    : start_(std::move(start)) {
  if (start_.data == nullptr) {
    start_.data = std::make_shared<const game::star_planet::StarPlanetData>(
        game::star_planet::DefaultStarPlanetData());
  }
  rule_ = start_.data->FindGame(start_.game);
  members_.reserve(start_.members.size());
  for (const uint32_t character_id : start_.members) {
    members_.push_back({.character_id = character_id});
  }
}

void StarPlanetRun::OnStart(FieldInstance& instance) {
  instance.SetTimer(kStarPlanetEnterGraceTimer,
                    std::chrono::seconds(data().enter_grace_seconds),
                    FieldClock::now());
  OnRunStart(instance);
}

void StarPlanetRun::OnEnter(FieldInstance& instance, user::User& user,
                            const int32_t) {
  StarPlanetRunMember* member = FindMember(user.character_id());
  if (member == nullptr || member->entered || ended_) {
    return;
  }
  member->entered = true;
  OnMemberEnter(instance, user);
  CheckAllEntered(instance);
}

void StarPlanetRun::OnLeave(FieldInstance& instance,
                            const uint32_t character_id, const int32_t) {
  if (ended_) {
    return;
  }
  if (StarPlanetRunMember* member = FindMember(character_id);
      member != nullptr && !member->gone) {
    member->gone = true;
    OnMemberGone(instance, character_id);
  }
  if (!ended_ && present_count() == 0 && instance.user_count() == 0) {
    AbortGame(instance);
  }
}

void StarPlanetRun::OnMemberLeaving(FieldInstance& instance, user::User& user) {
  StarPlanetRunMember* member = FindMember(user.character_id());
  if (ended_ || settled_ || member == nullptr || member->gone) {
    return;
  }
  member->gone = true;
  if (!member->settled) {
    RecordForfeit(user, *member);
  }
  OnMemberGone(instance, user.character_id());
}

void StarPlanetRun::OnTimer(FieldInstance& instance,
                            const std::string_view name) {
  if (ended_) {
    return;
  }
  if (name != kStarPlanetEnterGraceTimer) {
    OnGameTimer(instance, name);
    return;
  }
  for (StarPlanetRunMember& member : members_) {
    if (!member.entered && !member.gone) {
      member.gone = true;
      util::LogInfo("[StarPlanet] instance {}: {} never entered", instance.id(),
                    member.character_id);
    }
  }
  if (present_count() == 0) {
    AbortGame(instance);
    return;
  }
  CheckAllEntered(instance);
}

void StarPlanetRun::OnEnd(FieldInstance& instance,
                          const FieldInstanceEndReason reason) {
  if (!ended_ && reason == FieldInstanceEndReason::kTimeLimit) {
    OnTimeLimit(instance);
  }
  if (!ended_) {
    ended_ = true;
    util::LogInfo("[StarPlanet] instance {} game {} ended ({}), no result",
                  instance.id(), std::to_underlying(start_.game),
                  FieldInstanceEndReasonName(reason));
  }
}

void StarPlanetRun::OnTimeLimit(FieldInstance& instance) { EndGame(instance); }

StarPlanetRunMember* StarPlanetRun::FindMember(const uint32_t character_id) {
  const auto found = std::ranges::find(members_, character_id,
                                       &StarPlanetRunMember::character_id);
  return found != members_.end() ? &*found : nullptr;
}

size_t StarPlanetRun::present_count() const {
  return static_cast<size_t>(
      std::ranges::count_if(members_, [](const StarPlanetRunMember& member) {
        return member.entered && !member.gone;
      }));
}

void StarPlanetRun::SetScore(const uint32_t character_id, const int64_t score) {
  if (StarPlanetRunMember* member = FindMember(character_id)) {
    member->score = score;
  }
}

void StarPlanetRun::SetPlacement(const uint32_t character_id,
                                 const int32_t placement, const bool draw) {
  if (StarPlanetRunMember* member = FindMember(character_id)) {
    member->placement = placement;
    member->draw = draw;
  }
}

void StarPlanetRun::PlaceByScore() {
  for (size_t seat = 0; seat < members_.size(); ++seat) {
    const int64_t score = members_[seat].score;
    int32_t ahead = 0;
    for (size_t other = 0; other < members_.size(); ++other) {
      const int64_t other_score = members_[other].score;
      if (other_score > score || (other_score == score && other < seat)) {
        ++ahead;
      }
    }
    members_[seat].placement = ahead + 1;
  }
}

void StarPlanetRun::SettleResults(FieldInstance& instance) {
  if (ended_ || settled_) {
    return;
  }
  settled_ = true;
  ReportResults(instance);
}

void StarPlanetRun::SettleMember(FieldInstance& instance,
                                 const uint32_t character_id,
                                 const int32_t placement) {
  StarPlanetRunMember* member = FindMember(character_id);
  if (ended_ || settled_ || member == nullptr || !member->entered ||
      member->gone || member->settled) {
    return;
  }
  user::User* user = instance.FindUser(character_id);
  if (user == nullptr) {
    return;
  }
  member->placement = placement;
  member->draw = false;
  member->settled = true;
  const StarPlanetOutcome outcome = MakeOutcome(*member);
  util::LogInfo("[StarPlanet] instance {} game {}: {} out at placement {}",
                instance.id(), std::to_underlying(start_.game), character_id,
                placement);
  user->star_planet().ApplyResult(outcome);
}

void StarPlanetRun::EndGame(FieldInstance& instance) {
  if (ended_) {
    return;
  }
  SettleResults(instance);
  ended_ = true;
  instance.Finish(FieldInstanceEndReason::kFinished);
}

void StarPlanetRun::AbortGame(FieldInstance& instance) {
  if (ended_) {
    return;
  }
  ended_ = true;
  util::LogInfo("[StarPlanet] instance {} game {} closes with no result",
                instance.id(), std::to_underlying(start_.game));
  instance.Finish(FieldInstanceEndReason::kFinished);
}

StarPlanetOutcome StarPlanetRun::MakeOutcome(
    const StarPlanetRunMember& member) const {
  const bool score_game = IsStarPlanetScoreGame(start_.game);
  const bool table = members_.size() > 1;
  StarPlanetOutcome outcome{
      .game = start_.game,
      .matching_type = start_.matching_type,
      .placement = score_game ? 0 : member.placement,
      .score = member.score,
      .win = table && !member.draw && member.placement == 1,
      .lose = table && !member.draw && member.placement > 1,
      .draw = member.draw,
      .played = !score_game || member.score >= 1};
  if (score_game) {
    outcome.result = util::ClampToInt32(member.score);
    outcome.rank_points = util::ClampToInt32(member.score);
  } else if (start_.game == StarPlanetMiniGame::kYut) {
    StarPlanetYutResult yut = StarPlanetYutResult::kLose;
    if (member.draw) {
      yut = StarPlanetYutResult::kDraw;
    } else if (outcome.win) {
      yut = StarPlanetYutResult::kWin;
    }
    outcome.result = std::to_underlying(yut);
  } else {
    outcome.result = member.placement;
  }
  if (rule_ == nullptr || !outcome.played ||
      start_.matching_type == StarPlanetMatchingType::kPartyPlay) {
    return outcome;
  }
  if (score_game) {
    if (rule_->score_reward_threshold > 0 &&
        member.score >= rule_->score_reward_threshold) {
      outcome.reward_points = rule_->score_reward_points;
    }
    if (member.score > rule_->score_star_point_base) {
      const int64_t above = member.score - rule_->score_star_point_base;
      outcome.star_points =
          rule_->score_star_point_step > 0
              ? util::ClampToInt32(above / rule_->score_star_point_step)
              : 1;
    }
  } else {
    // A draw pays the row below its placement, never the winner's row
    const int32_t paid = member.draw ? member.placement + 1 : member.placement;
    outcome.reward_points = StarPlanetAtPlacement(rule_->reward_points, paid);
    outcome.star_points = StarPlanetAtPlacement(rule_->star_points, paid);
    outcome.rank_points = StarPlanetAtPlacement(rule_->rank_points, paid);
  }
  return outcome;
}

void StarPlanetRun::ReportResults(FieldInstance& instance) {
  for (const StarPlanetRunMember& member : members_) {
    if (!member.entered || member.gone || member.settled) {
      continue;
    }
    user::User* user = instance.FindUser(member.character_id);
    if (user == nullptr) {
      continue;
    }
    const StarPlanetOutcome outcome = MakeOutcome(member);
    util::LogInfo(
        "[StarPlanet] instance {} game {}: {} placement {} score {} SP {} "
        "RP {}",
        instance.id(), std::to_underlying(start_.game), member.character_id,
        outcome.placement, outcome.score, outcome.star_points,
        outcome.reward_points);
    user->star_planet().ApplyResult(outcome);
  }
}

void StarPlanetRun::RecordForfeit(user::User& user,
                                  StarPlanetRunMember& member) const {
  const bool ranked_table =
      rule_ != nullptr && rule_->max_users > 1 &&
      start_.matching_type != StarPlanetMatchingType::kPartyPlay;
  util::LogInfo("[StarPlanet] game {}: {} left before the end",
                std::to_underlying(start_.game), user.character_id());
  if (!ranked_table || !member.entered) {
    return;
  }
  member.placement = static_cast<int32_t>(members_.size());
  member.draw = false;
  StarPlanetOutcome outcome{.game = start_.game,
                            .matching_type = start_.matching_type,
                            .placement = member.placement,
                            .score = member.score,
                            .lose = true,
                            .forfeit = true};
  outcome.result = start_.game == StarPlanetMiniGame::kYut
                       ? std::to_underlying(StarPlanetYutResult::kLose)
                       : member.placement;
  user.star_planet().ApplyResult(outcome);
  ApplyMatchingPenalty(user, data().matching_penalty_seconds);
}

void StarPlanetRun::CheckAllEntered(FieldInstance& instance) {
  if (all_entered_ || ended_) {
    return;
  }
  const bool waiting =
      std::ranges::any_of(members_, [](const StarPlanetRunMember& member) {
        return !member.entered && !member.gone;
      });
  if (waiting || present_count() == 0) {
    return;
  }
  all_entered_ = true;
  instance.CancelTimer(kStarPlanetEnterGraceTimer);
  OnAllEntered(instance);
}

bool RegisterStarPlanetRun(const StarPlanetMiniGame game,
                           const StarPlanetRunFactory factory) {
  const auto slot = static_cast<size_t>(std::to_underlying(game));
  if (slot >= kStarPlanetRunSlots) {
    return false;
  }
  StarPlanetRunFactories()[slot] = factory;
  return true;
}

bool HasStarPlanetRun(const StarPlanetMiniGame game) {
  const auto slot = static_cast<size_t>(std::to_underlying(game));
  return slot < kStarPlanetRunSlots &&
         StarPlanetRunFactories()[slot] != nullptr;
}

size_t CountStarPlanetRuns(const FieldManager& manager) {
  return static_cast<size_t>(std::ranges::count_if(
      manager.instances(), [](const std::unique_ptr<FieldInstance>& instance) {
        return instance->open() && instance->name() == kStarPlanetRunName;
      }));
}

FieldInstance* StartStarPlanetRun(FieldManager& manager,
                                  StarPlanetRunStart start,
                                  const std::span<user::User* const> users,
                                  const FieldClock::time_point now) {
  if (!HasStarPlanetRun(start.game) || users.empty()) {
    return nullptr;
  }
  const constants::StarPlanetGameMaps& maps =
      constants::StarPlanetMapsOf(start.game);
  FieldInstanceConfig config;
  config.field_ids = {maps.arena};
  config.return_field = maps.exit;
  config.exit_portals_return = true;
  config.name = std::string(kStarPlanetRunName);
  const StarPlanetMiniGame game = start.game;
  const auto factory =
      StarPlanetRunFactories()[static_cast<size_t>(std::to_underlying(game))];
  auto created = manager.CreateInstance(std::move(config),
                                        factory(std::move(start)), 0, now);
  if (!created) {
    util::LogWarn("[StarPlanet] game {} instance refused: {}",
                  std::to_underlying(game),
                  InstanceCreateErrorName(created.error()));
    return nullptr;
  }
  FieldInstance& instance = **created;
  size_t entered = 0;
  for (user::User* user : users) {
    if (manager.EnterInstance(*user, instance, std::nullopt, now)) {
      ++entered;
    } else {
      util::LogWarn("[StarPlanet] instance {}: {} could not enter",
                    instance.id(), user->character_id());
    }
  }
  util::LogInfo("[StarPlanet] instance {} game {} started with {} of {}",
                instance.id(), std::to_underlying(game), entered, users.size());
  if (entered == 0) {
    instance.Finish(FieldInstanceEndReason::kFinished);
    return nullptr;
  }
  return &instance;
}

StarPlanetRun* StarPlanetRunOf(const user::User& user) {
  const Field* field = user.field();
  FieldInstance* instance = field != nullptr ? field->instance() : nullptr;
  if (instance == nullptr || !instance->open() ||
      instance->name() != kStarPlanetRunName) {
    return nullptr;
  }
  return dynamic_cast<StarPlanetRun*>(instance->owner());
}

bool SendStarPlanetResult(user::User& user) {
  const std::optional<user::PendingStarPlanetResult> pending =
      user.star_planet().TakePendingResult();
  if (!pending) {
    return false;
  }
  const character::CharacterRecords& records = user.character_data().records();
  const character::StarPlanetGameRecord* game =
      game::star_planet::FindStarPlanetGame(records, pending->game);
  const game::star_planet::StarPlanetBoard* board = user.star_planet().board();
  const auto index = static_cast<size_t>(std::to_underlying(pending->game));
  net::packets::star_planet_result::StarPlanetMiniGameResult result{
      .mini_game_id = std::to_underlying(pending->game),
      .matching_type = std::to_underlying(pending->matching_type),
      .result = pending->result,
      .star_point = pending->star_points,
      .mileage = pending->reward_points,
      .total_rank = board != nullptr ? board->RankedCount(index) : 0,
      .rank = board != nullptr ? board->RankOf(index, user.character_id()) : 0};
  if (game != nullptr) {
    result.rank_score = game->rank_score;
    result.high_score = game->high_score;
    result.play_count = game->play_count;
    result.play_rank_sum = game->rank_sum;
    result.win_count = game->win_count;
    result.lose_count = game->lose_count;
    result.draw_count = game->draw_count;
  }
  user.socket().SendPacket(
      net::packets::star_planet_result::UIStarPlanetMiniGameResult(result));
  return true;
}

void ApplyMatchingPenalty(user::User& user, const int32_t seconds) {
  if (seconds <= 0) {
    return;
  }
  character::StarPlanetRecord& record = user.star_planet().mutable_record();
  record.matching_penalty_until =
      util::NowUnixMillis() + int64_t{seconds} * util::kMillisPerSecond;
  record.matching_penalty_seconds = seconds;
  user.MarkDirty();
  user.star_planet().SendPenaltyQuestEx();
  util::LogInfo("[StarPlanet] {} may not match for {} s", user.character_id(),
                seconds);
}

}  // namespace lonems::game::field::star_planet

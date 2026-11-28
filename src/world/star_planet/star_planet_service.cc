#include "world/star_planet/star_planet_service.h"

#include <algorithm>
#include <asio/post.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "db/star_planet_repository.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::world::star_planet {

namespace {

namespace sp = game::star_planet;
namespace spc = game::constants;

constexpr size_t kMaxQueuedStarPlanetRequests = 4096;
constexpr size_t kMaxPostedStarPlanetRequests = 4096;
constexpr std::chrono::seconds kStarPlanetWriteRetry{5};
constexpr int64_t kDaysPerWeek = 7;

struct StarPlanetMemberUpsertRow {
  uint32_t character_id = 0;
  uint8_t world_id = 0;
  int32_t star_point = 0;
  int32_t round_star_point = 0;
  db::FixedBytes<sp::kPackedLookLength> packed_look;

  LONEMS_COLUMNS(character_id, world_id, star_point, round_star_point,
                 packed_look)
};

struct StarPlanetGameScoreUpsertRow {
  uint32_t character_id = 0;
  uint8_t game_id = 0;
  uint8_t world_id = 0;
  int32_t score = 0;

  LONEMS_COLUMNS(character_id, game_id, world_id, score)
};

[[nodiscard]] std::tm StarPlanetLocalTime(const std::time_t seconds) {
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &seconds);
#else
  localtime_r(&seconds, &local);
#endif
  return local;
}

[[nodiscard]] std::string_view MemberName(
    const std::array<char, sp::kStarPlanetNameLength>& name) {
  const auto* const end = std::ranges::find(name, '\0');
  return {name.data(), static_cast<size_t>(end - name.begin())};
}

// A rank list of one index: the character ids by point, highest first
[[nodiscard]] std::vector<std::pair<int32_t, uint32_t>> SortedByPoint(
    std::vector<std::pair<int32_t, uint32_t>> list) {
  std::ranges::sort(list, [](const auto& a, const auto& b) {
    if (a.first != b.first) {
      return a.first > b.first;
    }
    return a.second < b.second;
  });
  return list;
}

}  // namespace

int64_t NextStarPlanetRoundEnd(const int64_t after_millis,
                               const sp::StarPlanetData& data) {
  const auto after_seconds =
      static_cast<std::time_t>(after_millis / util::kMillisPerSecond);
  const std::tm local = StarPlanetLocalTime(after_seconds);
  const int32_t days_ahead = static_cast<int32_t>(
      (data.round_weekday - local.tm_wday + kDaysPerWeek) % kDaysPerWeek);
  for (int32_t week = 0; week < 2; ++week) {
    std::tm end = local;
    end.tm_mday += days_ahead + week * static_cast<int32_t>(kDaysPerWeek);
    end.tm_hour = data.round_hour;
    end.tm_min = 0;
    end.tm_sec = 0;
    end.tm_isdst = -1;
    const std::time_t at = std::mktime(&end);
    if (at != static_cast<std::time_t>(-1) &&
        int64_t{at} * util::kMillisPerSecond > after_millis) {
      return int64_t{at} * util::kMillisPerSecond;
    }
  }
  return after_millis + kDaysPerWeek * util::kMillisPerDay;
}

size_t StarPlanetService::ScoreKeyHash::operator()(const ScoreKey& key) const {
  return std::hash<uint64_t>{}((uint64_t{key.character_id} << 8U) |
                               key.game_id);
}

StarPlanetService::StarPlanetService(asio::io_context& context,
                                     db::Database& database,
                                     const uint8_t world_id)
    : context_(context),
      database_(database),
      world_id_(world_id),
      gate_(context, "[StarPlanet]", world_id, kMaxQueuedStarPlanetRequests,
            kMaxPostedStarPlanetRequests),
      data_(std::make_shared<const sp::StarPlanetData>(
          sp::DefaultStarPlanetData())),
      round_timer_(context),
      publish_timer_(context),
      flush_timer_(context) {}

void StarPlanetService::RegisterChannel(const uint8_t channel_id,
                                        StarPlanetMailbox& channel) {
  channels_.Register(channel_id, channel);
  channel_ids_.push_back(channel_id);
}

void StarPlanetService::SetData(
    std::shared_ptr<const sp::StarPlanetData> data) {
  asio::post(context_, [this, data = std::move(data)] mutable {
    data_ = std::move(data);
  });
}

void StarPlanetService::Start() {
  database_.Run(
      uint64_t{world_id_} + 3, context_.get_executor(),
      [world = world_id_](db::Connection& connection) {
        return db::LoadStarPlanetBoard(connection, world);
      },
      [this](db::Result<db::StarPlanetBoardRows> rows) {
        if (!rows) {
          util::LogError(
              "[StarPlanet] World {} board load failed, Star Planet is closed "
              "until a restart: {}",
              world_id_, rows.error().message);
          gate_.Fail();
          MarkReady();
          return;
        }
        OnLoaded(std::move(*rows));
      });
}

void StarPlanetService::OnLoaded(db::StarPlanetBoardRows rows) {
  for (const db::StarPlanetMemberRow& row : rows.members) {
    Member& member = members_[row.character_id];
    std::ranges::copy(row.name.view(), member.name.begin());
    member.star_point = row.star_point;
    member.round_star_point = row.round_star_point;
    std::ranges::copy(row.packed_look.view(), member.packed_look.begin());
  }
  for (const db::StarPlanetGameScoreRow& row : rows.scores) {
    const auto member = members_.find(row.character_id);
    if (member != members_.end() &&
        row.game_id < member->second.scores.size()) {
      member->second.scores[row.game_id] = row.score;
    }
  }
  for (const db::StarPlanetShiningStarRow& row : rows.shining_stars) {
    shining_stars_.push_back({.character_id = row.character_id,
                              .notice_type = row.notice_type,
                              .notice_rank = row.notice_rank});
  }
  const int64_t now = util::NowUnixMillis();
  round_id_ = rows.round ? std::max(rows.round->round_id, 1) : 1;
  round_end_ = rows.round ? rows.round->ends_at : 0;
  if (round_end_ == 0) {
    round_end_ = NextStarPlanetRoundEnd(now, *data_);
    pending_round_ =
        db::StarPlanetRoundRow{.round_id = round_id_, .ends_at = round_end_};
  }
  util::LogInfo(
      "[StarPlanet] World {} loaded {} members, round {} ends at {} (unix "
      "ms).",
      world_id_, members_.size(), round_id_, round_end_);
  EndRoundsUntil(now);
  gate_.Open();
  Publish();
  ScheduleRoundEnd();
  FlushWrites();
  MarkReady();
}

void StarPlanetService::MarkReady() {
  if (!ready_set_) {
    ready_set_ = true;
    ready_.set_value();
  }
}

void StarPlanetService::WaitUntilReady() { ready_.get_future().wait(); }

void StarPlanetService::EndRoundsUntil(const int64_t now) {
  while (round_end_ <= now) {
    EndRound(NextStarPlanetRoundEnd(round_end_, *data_));
  }
}

std::vector<db::StarPlanetShiningStarRow> StarPlanetService::PickShiningStars()
    const {
  std::vector<db::StarPlanetShiningStarRow> picked;
  std::unordered_map<uint32_t, size_t> index_of;
  const auto pick = [&](const std::vector<std::pair<int32_t, uint32_t>>& list,
                        const int32_t count, const int32_t notice_type) {
    for (size_t place = 0; place < list.size() && std::cmp_less(place, count);
         ++place) {
      const uint32_t character_id = list[place].second;
      const auto found = index_of.find(character_id);
      if (found != index_of.end()) {
        db::StarPlanetShiningStarRow& row = picked[found->second];
        if (row.notice_type < spc::kShiningStarNoticeOtherLists) {
          row.notice_type += spc::kShiningStarNoticeOtherLists;
        }
        continue;
      }
      index_of.emplace(character_id, picked.size());
      picked.push_back({.character_id = character_id,
                        .round_id = round_id_,
                        .notice_type = notice_type,
                        .notice_rank = static_cast<int32_t>(place + 1)});
    }
  };
  std::vector<std::pair<int32_t, uint32_t>> list;
  for (const auto& [id, member] : members_) {
    if (member.star_point > 0) {
      list.emplace_back(member.star_point, id);
    }
  }
  pick(SortedByPoint(std::move(list)), data_->shining_star_star_point_ranks,
       spc::kStarPlanetRankIndexTotal);
  for (const spc::StarPlanetMiniGame game : spc::kStarPlanetMiniGames) {
    const auto index = size_t{std::to_underlying(game)};
    std::vector<std::pair<int32_t, uint32_t>> scores;
    for (const auto& [id, member] : members_) {
      if (member.scores[index] > 0) {
        scores.emplace_back(member.scores[index], id);
      }
    }
    pick(SortedByPoint(std::move(scores)), data_->shining_star_game_ranks,
         static_cast<int32_t>(index));
  }
  return picked;
}

// One round ends: pick the stars, settle every member, clear the scores
void StarPlanetService::EndRound(const int64_t next_end) {
  std::vector<db::StarPlanetShiningStarRow> stars = PickShiningStars();
  ++round_id_;
  round_end_ = next_end;
  for (db::StarPlanetShiningStarRow& star : stars) {
    star.round_id = round_id_;
  }
  RoundChange change{.round = {.round_id = round_id_, .ends_at = round_end_},
                     .members = {},
                     .shining_stars = stars};
  change.members.reserve(members_.size());
  for (auto& [id, member] : members_) {
    member.star_point =
        sp::SettleStarPoint(member.star_point, member.round_star_point);
    member.round_star_point = 0;
    member.scores.fill(0);
    change.members.push_back(
        {.character_id = id, .star_point = member.star_point});
  }
  shining_stars_.clear();
  for (const db::StarPlanetShiningStarRow& star : stars) {
    shining_stars_.push_back({.character_id = star.character_id,
                              .notice_type = star.notice_type,
                              .notice_rank = star.notice_rank});
  }
  dirty_scores_.clear();
  pending_round_.reset();
  pending_round_change_ = std::move(change);
  changed_ = true;
  util::LogInfo(
      "[StarPlanet] World {} round {} started, {} members settled, {} Shining "
      "Stars, next end at {} (unix ms).",
      world_id_, round_id_, members_.size(), stars.size(), round_end_);
}

void StarPlanetService::ScheduleRoundEnd() {
  if (stopping_) {
    return;
  }
  round_timer_.expires_at(std::chrono::system_clock::time_point(
      std::chrono::milliseconds(round_end_)));
  round_timer_.async_wait([this](const asio::error_code& error) {
    if (error || stopping_) {
      return;
    }
    EndRoundsUntil(util::NowUnixMillis());
    Publish();
    FlushWrites();
    ScheduleRoundEnd();
  });
}

void StarPlanetService::ForceRoundEnd() {
  gate_.Submit([this] {
    round_timer_.cancel();
    EndRound(NextStarPlanetRoundEnd(util::NowUnixMillis(), *data_));
    Publish();
    FlushWrites();
    ScheduleRoundEnd();
  });
}

void StarPlanetService::Apply(const StarPlanetMemberReport& report) {
  if (report.settled_round < round_id_) {
    return;
  }
  const bool scored =
      report.star_point != 0 || report.round_star_point != 0 ||
      std::ranges::any_of(report.scores,
                          [](const int32_t score) { return score != 0; });
  if (!scored && !members_.contains(report.character_id)) {
    return;
  }
  Member& member = members_[report.character_id];
  bool changed = member.name != report.name ||
                 member.star_point != report.star_point ||
                 member.round_star_point != report.round_star_point ||
                 member.packed_look != report.packed_look;
  member.name = report.name;
  member.star_point = report.star_point;
  member.round_star_point = report.round_star_point;
  member.packed_look = report.packed_look;
  if (changed) {
    dirty_members_.insert(report.character_id);
  }
  for (const spc::StarPlanetMiniGame game : spc::kStarPlanetMiniGames) {
    const auto index = size_t{std::to_underlying(game)};
    if (member.scores[index] != report.scores[index]) {
      member.scores[index] = report.scores[index];
      dirty_scores_.insert({.character_id = report.character_id,
                            .game_id = static_cast<uint8_t>(index)});
      dirty_members_.insert(report.character_id);
      changed = true;
    }
  }
  if (changed) {
    MarkChanged();
    ScheduleFlush();
  }
}

void StarPlanetService::OnUserEnter(const uint8_t channel_id,
                                    StarPlanetMemberReport report) {
  gate_.Submit([this, channel_id, report] {
    online_[report.character_id] = channel_id;
    Apply(report);
  });
}

void StarPlanetService::ReportResult(StarPlanetMemberReport report) {
  gate_.Submit([this, report] { Apply(report); });
}

void StarPlanetService::OnUserLeave(const uint8_t channel_id,
                                    const uint32_t character_id) {
  gate_.Submit([this, channel_id, character_id] {
    if (const auto found = online_.find(character_id);
        found != online_.end() && found->second == channel_id) {
      online_.erase(found);
    }
  });
}

void StarPlanetService::OnCharacterDeleted(const uint32_t character_id) {
  gate_.Submit([this, character_id] {
    online_.erase(character_id);
    dirty_members_.erase(character_id);
    std::erase_if(dirty_scores_, [character_id](const ScoreKey& key) {
      return key.character_id == character_id;
    });
    if (pending_round_change_) {
      std::erase_if(pending_round_change_->shining_stars,
                    [character_id](const db::StarPlanetShiningStarRow& star) {
                      return star.character_id == character_id;
                    });
    }
    const bool removed = members_.erase(character_id) != 0;
    const size_t stars = std::erase_if(
        shining_stars_, [character_id](const sp::StarPlanetShiningStar& star) {
          return star.character_id == character_id;
        });
    if (removed || stars != 0) {
      MarkChanged();
    }
  });
}

void StarPlanetService::MarkChanged() {
  changed_ = true;
  SchedulePublish();
}

void StarPlanetService::SchedulePublish() {
  if (publish_scheduled_ || stopping_) {
    return;
  }
  publish_scheduled_ = true;
  publish_timer_.expires_at(last_publish_ +
                            std::chrono::seconds(data_->board_publish_seconds));
  publish_timer_.async_wait([this](const asio::error_code& error) {
    publish_scheduled_ = false;
    if (!error && changed_) {
      Publish();
    }
  });
}

void StarPlanetService::Publish() {
  changed_ = false;
  last_publish_ = std::chrono::steady_clock::now();
  auto board = std::make_shared<sp::StarPlanetBoard>();
  board->round_id = round_id_;
  board->round_end = round_end_;
  board->published_at = util::NowUnixMillis();
  board->version = ++version_;
  for (const auto& [id, member] : members_) {
    const auto row = [&](const int32_t point) {
      sp::StarPlanetBoardRow out{
          .character_id = id, .star_point = member.star_point, .point = point};
      out.name = member.name;
      out.packed_look = member.packed_look;
      return out;
    };
    if (member.star_point > 0) {
      board->rows[spc::kStarPlanetRankIndexTotal].push_back(
          row(member.star_point));
    }
    for (const spc::StarPlanetMiniGame game : spc::kStarPlanetMiniGames) {
      const auto index = size_t{std::to_underlying(game)};
      if (member.scores[index] > 0) {
        board->rows[index].push_back(row(member.scores[index]));
      }
    }
  }
  board->shining_stars = shining_stars_;
  board->Index();
  const sp::StarPlanetBoardPtr published = std::move(board);
  for (const uint8_t channel_id : channel_ids_) {
    if (StarPlanetMailbox* channel = channels_.Find(channel_id)) {
      channel->PostStarPlanetBoard(published);
    }
  }
}

db::StarPlanetMemberRow StarPlanetService::MemberRow(
    const uint32_t character_id, const Member& member) {
  db::StarPlanetMemberRow row;
  row.character_id = character_id;
  row.name.assign(MemberName(member.name));
  row.star_point = member.star_point;
  row.round_star_point = member.round_star_point;
  row.packed_look.assign(member.packed_look);
  return row;
}

void StarPlanetService::ScheduleFlush() {
  if (flush_scheduled_ || stopping_) {
    return;
  }
  flush_scheduled_ = true;
  flush_timer_.expires_after(std::chrono::seconds(data_->board_flush_seconds));
  flush_timer_.async_wait([this](const asio::error_code& error) {
    flush_scheduled_ = false;
    if (!error) {
      FlushWrites();
    }
  });
}

void StarPlanetService::FlushWrites() {
  if (write_phase_ != WritePhase::kIdle ||
      (dirty_members_.empty() && dirty_scores_.empty() && !pending_round_ &&
       !pending_round_change_)) {
    return;
  }
  const auto batch = std::make_shared<WriteBatch>();
  for (const uint32_t id : dirty_members_) {
    if (const auto found = members_.find(id); found != members_.end()) {
      batch->members.push_back(MemberRow(id, found->second));
    }
  }
  dirty_members_.clear();
  for (const ScoreKey& key : dirty_scores_) {
    if (const auto found = members_.find(key.character_id);
        found != members_.end()) {
      batch->scores.push_back({.character_id = key.character_id,
                               .game_id = key.game_id,
                               .score = found->second.scores[key.game_id]});
    }
  }
  dirty_scores_.clear();
  batch->round = std::exchange(pending_round_, std::nullopt);
  batch->round_change = std::exchange(pending_round_change_, std::nullopt);
  write_phase_ = WritePhase::kWriting;
  database_.Run(
      uint64_t{world_id_} + 3, context_.get_executor(),
      [world = world_id_, batch = std::shared_ptr<const WriteBatch>(batch)](
          db::Connection& connection) -> db::Status {
        if (batch->round) {
          if (auto saved =
                  db::UpsertStarPlanetRound(connection, world, *batch->round);
              !saved) {
            return saved;
          }
        }
        if (batch->round_change) {
          if (auto saved = db::ApplyStarPlanetRoundChange(
                  connection, world, batch->round_change->round,
                  batch->round_change->members,
                  batch->round_change->shining_stars);
              !saved) {
            return saved;
          }
        }
        bool members_done = false;
        if (batch->members.size() > 1 &&
            connection.statement(db::StatementId::kUpsertStarPlanetMember)
                .bulk_supported()) {
          std::vector<StarPlanetMemberUpsertRow> upserts;
          upserts.reserve(batch->members.size());
          for (const db::StarPlanetMemberRow& row : batch->members) {
            upserts.push_back({.character_id = row.character_id,
                               .world_id = world,
                               .star_point = row.star_point,
                               .round_star_point = row.round_star_point,
                               .packed_look = row.packed_look});
          }
          auto saved =
              connection.statement(db::StatementId::kUpsertStarPlanetMember)
                  .ExecuteRows(
                      std::span<const StarPlanetMemberUpsertRow>(upserts));
          if (saved) {
            members_done = true;
          } else if (!saved.error().IsNoReferencedRow()) {
            return saved;
          }
        }
        if (!members_done) {
          for (const db::StarPlanetMemberRow& row : batch->members) {
            if (auto saved = db::UpsertStarPlanetMember(connection, world, row);
                !saved && !saved.error().IsNoReferencedRow()) {
              return saved;
            }
          }
        }
        bool scores_done = false;
        if (batch->scores.size() > 1 &&
            connection.statement(db::StatementId::kUpsertStarPlanetGameScore)
                .bulk_supported()) {
          std::vector<StarPlanetGameScoreUpsertRow> upserts;
          upserts.reserve(batch->scores.size());
          for (const db::StarPlanetGameScoreRow& row : batch->scores) {
            upserts.push_back({.character_id = row.character_id,
                               .game_id = row.game_id,
                               .world_id = world,
                               .score = row.score});
          }
          auto saved =
              connection.statement(db::StatementId::kUpsertStarPlanetGameScore)
                  .ExecuteRows(
                      std::span<const StarPlanetGameScoreUpsertRow>(upserts));
          if (saved) {
            scores_done = true;
          } else if (!saved.error().IsNoReferencedRow()) {
            return saved;
          }
        }
        if (!scores_done) {
          for (const db::StarPlanetGameScoreRow& row : batch->scores) {
            if (auto saved =
                    db::UpsertStarPlanetGameScore(connection, world, row);
                !saved && !saved.error().IsNoReferencedRow()) {
              return saved;
            }
          }
        }
        return {};
      },
      [this, batch](const db::Status& status) {
        write_phase_ = WritePhase::kIdle;
        if (!status) {
          util::LogError("[StarPlanet] World {} board write failed: {}",
                         world_id_, status.error().message);
          RequeueWrites(std::move(*batch));
          if (!stopping_) {
            write_phase_ = WritePhase::kRetry;
            flush_timer_.cancel();
            flush_scheduled_ = true;
            flush_timer_.expires_after(kStarPlanetWriteRetry);
            flush_timer_.async_wait([this](const asio::error_code& error) {
              flush_scheduled_ = false;
              if (!error) {
                write_phase_ = WritePhase::kIdle;
                FlushWrites();
              }
            });
          }
          return;
        }
        if (stopping_ || pending_round_ || pending_round_change_) {
          FlushWrites();
        } else if (!dirty_members_.empty() || !dirty_scores_.empty()) {
          ScheduleFlush();
        }
      });
}

// A failed batch goes back unless a newer value replaced it meanwhile
void StarPlanetService::RequeueWrites(WriteBatch batch) {
  for (const db::StarPlanetMemberRow& row : batch.members) {
    if (members_.contains(row.character_id)) {
      dirty_members_.insert(row.character_id);
    }
  }
  for (const db::StarPlanetGameScoreRow& row : batch.scores) {
    if (members_.contains(row.character_id)) {
      dirty_scores_.insert(
          {.character_id = row.character_id, .game_id = row.game_id});
    }
  }
  if (!pending_round_ && !pending_round_change_) {
    pending_round_ = batch.round;
  }
  if (!pending_round_change_ && batch.round_change) {
    std::erase_if(batch.round_change->shining_stars,
                  [this](const db::StarPlanetShiningStarRow& star) {
                    return !members_.contains(star.character_id);
                  });
    std::erase_if(batch.round_change->members,
                  [this](const db::StarPlanetSettledMember& member) {
                    return !members_.contains(member.character_id);
                  });
    pending_round_change_ = std::move(batch.round_change);
  }
}

void StarPlanetService::Drain() {
  std::promise<void> done;
  asio::post(context_, [this, &done] {
    stopping_ = true;
    round_timer_.cancel();
    publish_timer_.cancel();
    flush_timer_.cancel();
    if (write_phase_ == WritePhase::kRetry) {
      write_phase_ = WritePhase::kIdle;
    }
    FlushWrites();
    done.set_value();
  });
  done.get_future().wait();
}

}  // namespace lonems::world::star_planet

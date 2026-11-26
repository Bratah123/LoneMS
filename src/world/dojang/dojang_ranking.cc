#include "world/dojang/dojang_ranking.h"

#include <algorithm>
#include <asio/post.hpp>
#include <chrono>
#include <format>
#include <future>
#include <limits>
#include <tuple>
#include <utility>

#include "util/log.h"
#include "util/time.h"

namespace lonems::world::dojang {

namespace {

constexpr size_t kMaxDojangRequests = 4096;
constexpr std::chrono::seconds kDojangWriteRetry{5};

struct DojangRankingUpsertRow {
  uint8_t world_id = 0;
  int32_t week = 0;
  uint32_t character_id = 0;
  uint32_t best_seconds = 0;
  int64_t cleared_at = 0;

  LONEMS_COLUMNS(world_id, week, character_id, best_seconds, cleared_at)
};

int32_t DojangCalendarWeek(const int64_t unix_day) {
  namespace chrono = std::chrono;
  constexpr chrono::sys_days kEpoch{chrono::year{1970} / chrono::January / 5};
  return static_cast<int32_t>(
      chrono::floor<chrono::weeks>(chrono::days{unix_day} -
                                   kEpoch.time_since_epoch())
          .count());
}

bool EarlierClear(const db::DojangRankingRow& left,
                  const db::DojangRankingRow& right) {
  return std::tie(left.best_seconds, left.cleared_at, left.character_id) <
         std::tie(right.best_seconds, right.cleared_at, right.character_id);
}

uint16_t DisplayRank(const size_t place) {
  return static_cast<uint16_t>(
      std::min<size_t>(place, std::numeric_limits<uint16_t>::max()));
}

}  // namespace

DojangRankingService::DojangRankingService(asio::io_context& context,
                                           db::Database& database,
                                           const uint8_t world_id)
    : context_(context),
      database_(database),
      world_id_(world_id),
      timer_(context),
      retry_timer_(context),
      load_gate_(kMaxDojangRequests) {}

void DojangRankingService::RegisterChannel(const uint8_t channel_id,
                                           DojangRankingMailbox& channel) {
  if (channels_.size() <= channel_id) {
    channels_.resize(size_t{channel_id} + 1);
  }
  channels_[channel_id] = &channel;
}

void DojangRankingService::Start() {
  day_ = util::NowUnixMillis() / util::kMillisPerDay;
  const int32_t calendar = DojangCalendarWeek(day_);
  database_.Run(
      uint64_t{world_id_} + 1, context_.get_executor(),
      [world = world_id_, calendar](db::Connection& connection) {
        return db::LoadDojangRankings(connection, world, calendar);
      },
      [this, calendar](db::Result<db::DojangRankingRows> rows) {
        if (!rows) {
          util::LogError("[Dojang] World {} ranking load failed: {}", world_id_,
                         rows.error().message);
          load_gate_.Fail();
          return;
        }
        week_offset_ = rows->week_offset;
        week_ = calendar + week_offset_;
        published_week_ = week_ - 1;
        for (const auto& row : rows->rankings) {
          if (row.week == week_) {
            board_.push_back(row);
          } else {
            last_places_.emplace(row.character_id, row.final_place);
          }
        }
        util::LogInfo(
            "[Dojang] World {} loaded {} current and {} previous places.",
            world_id_, board_.size(), last_places_.size());
        load_gate_.Open();
        AdvanceDay(util::NowUnixMillis() / util::kMillisPerDay);
        ScheduleMidnight();
      });
}

void DojangRankingService::Submit(const int64_t at,
                                  std::function<void()> action,
                                  const bool from_dialog) {
  if (from_dialog && posted_shows_.fetch_add(1, std::memory_order_relaxed) >=
                         kMaxDojangRequests) {
    posted_shows_.fetch_sub(1, std::memory_order_relaxed);
    return;
  }
  asio::post(context_, [this, day = at / util::kMillisPerDay,
                        action = std::move(action), from_dialog] mutable {
    if (from_dialog) {
      posted_shows_.fetch_sub(1, std::memory_order_relaxed);
    }
    if (load_gate_.RunOrQueue([this, day, action = std::move(action)] {
          AdvanceDay(day);
          action();
        }) == util::LoadGateResult::kQueueFull) {
      util::LogWarn("[Dojang] World {} startup request queue is full.",
                    world_id_);
    }
  });
}

void DojangRankingService::ScheduleMidnight() {
  timer_.expires_at(std::chrono::sys_days{std::chrono::days{day_ + 1}});
  timer_.async_wait([this](const asio::error_code& error) {
    if (!error) {
      AdvanceDay(util::NowUnixMillis() / util::kMillisPerDay);
      ScheduleMidnight();
    }
  });
}

void DojangRankingService::AdvanceDay(const int64_t day) {
  if (day <= day_) {
    return;
  }
  day_ = day;
  Notice("Today's Mu Lung Dojo rankings have been counted.");
  const int32_t next_week = DojangCalendarWeek(day) + week_offset_;
  if (next_week > week_) {
    ResetWeek(next_week);
  }
}

void DojangRankingService::ResetWeek(const int32_t week) {
  last_places_.clear();
  board_.clear();
  week_ = week;
  std::erase_if(pending_writes_,
                [week](const auto& row) { return row.week < week - 1; });
  FlushWrites();
}

void DojangRankingService::RememberWrite(const db::DojangRankingRow& row) {
  if (row.week < week_ - 1) {
    return;
  }
  const auto found =
      std::ranges::find_if(pending_writes_, [&row](const auto& entry) {
        return entry.week == row.week && entry.character_id == row.character_id;
      });
  if (found == pending_writes_.end()) {
    pending_writes_.push_back(row);
  } else if (EarlierClear(row, *found)) {
    *found = row;
  }
}

void DojangRankingService::FlushWrites() {
  const bool reset = published_week_ != week_ - 1;
  if (write_phase_ != WritePhase::kIdle ||
      (pending_writes_.empty() && !reset)) {
    return;
  }
  write_phase_ = WritePhase::kWriting;
  auto batch = std::exchange(pending_writes_, {});
  if (reset) {
    const auto current = std::ranges::partition(
        batch, [this](const auto& row) { return row.week < week_; });
    pending_writes_.assign(current.begin(), current.end());
    batch.erase(current.begin(), current.end());
  }
  const auto pending =
      std::make_shared<const std::vector<db::DojangRankingRow>>(
          std::move(batch));
  database_.Run(
      uint64_t{world_id_} + 1, context_.get_executor(),
      [world = world_id_, previous = week_ - 1, pending, reset,
       offset = week_offset_](db::Connection& connection)
          -> db::Result<std::vector<db::DojangRankingRow>> {
        bool bulk_done = false;
        if (pending->size() > 1 &&
            connection.statement(db::StatementId::kUpsertDojangRanking)
                .bulk_supported()) {
          std::vector<DojangRankingUpsertRow> upserts;
          upserts.reserve(pending->size());
          for (const auto& row : *pending) {
            upserts.push_back({.world_id = world,
                               .week = row.week,
                               .character_id = row.character_id,
                               .best_seconds = row.best_seconds,
                               .cleared_at = row.cleared_at});
          }
          auto saved =
              connection.statement(db::StatementId::kUpsertDojangRanking)
                  .ExecuteRows(
                      std::span<const DojangRankingUpsertRow>(upserts));
          if (saved) {
            bulk_done = true;
          } else if (!saved.error().IsNoReferencedRow()) {
            return std::unexpected(std::move(saved.error()));
          }
        }
        if (!bulk_done) {
          for (const auto& row : *pending) {
            if (auto saved = db::UpsertDojangRanking(connection, world, row);
                !saved && !saved.error().IsNoReferencedRow()) {
              return std::unexpected(std::move(saved.error()));
            }
          }
        }
        if (reset) {
          return db::ResetDojangWeek(connection, world, previous, offset);
        }
        return std::vector<db::DojangRankingRow>{};
      },
      [this, week = week_, pending,
       reset](const db::Result<std::vector<db::DojangRankingRow>>& rows) {
        write_phase_ = WritePhase::kIdle;
        if (!rows) {
          for (const auto& row : *pending) {
            RememberWrite(row);
          }
          util::LogError(
              "[Dojang] World {} has {} unsaved rankings, week {}: {}",
              world_id_, pending_writes_.size(), week, rows.error().message);
          if (!stopping_) {
            write_phase_ = WritePhase::kRetry;
            retry_timer_.expires_after(kDojangWriteRetry);
            retry_timer_.async_wait([this](const asio::error_code& error) {
              if (!error) {
                write_phase_ = WritePhase::kIdle;
                FlushWrites();
              }
            });
          }
          return;
        }
        if (reset && week == week_) {
          published_week_ = week - 1;
          for (const auto& row : *rows) {
            last_places_.emplace(row.character_id, row.final_place);
          }
          Notice("Mu Lung Dojo rankings have been reset as of today.");
          for (const auto& [id, channel] : online_) {
            DeliverPlace(id, channel);
          }
        }
        FlushWrites();
      });
}

void DojangRankingService::ForceReset() {
  Submit(util::NowUnixMillis(), [this] {
    ++week_offset_;
    ResetWeek(week_ + 1);
  });
}

void DojangRankingService::ReportClear(const uint32_t character_id,
                                       std::string name, const uint32_t seconds,
                                       const int64_t cleared_at) {
  Submit(cleared_at, [this, character_id, name = std::move(name), seconds,
                      cleared_at] {
    auto found = std::ranges::find(board_, character_id,
                                   &db::DojangRankingRow::character_id);
    if (found != board_.end() && found->best_seconds <= seconds) {
      return;
    }
    const bool was_first = found != board_.end() && found == board_.begin();
    if (found == board_.end()) {
      board_.emplace_back();
      found = std::prev(board_.end());
    }
    found->character_id = character_id;
    found->name.assign(name);
    found->week = week_;
    found->best_seconds = seconds;
    found->cleared_at = cleared_at;
    RememberWrite(*found);
    FlushWrites();
    const auto position =
        std::lower_bound(board_.begin(), found, *found, EarlierClear);
    std::rotate(position, found, std::next(found));
    if (position == board_.begin() && !was_first) {
      Notice(
          std::format("[Mu Lung Dojo] {} has achieved the best record in Mu "
                      "Lung Dojo Ranked Mode.",
                      name));
    }
    util::LogInfo(
        "[Dojang] World {} week {} character {} cleared in {} seconds.",
        world_id_, week_, character_id, seconds);
  });
}

void DojangRankingService::ShowRanking(const uint8_t channel_id,
                                       const uint32_t character_id,
                                       std::string name) {
  Submit(
      util::NowUnixMillis(),
      [this, channel_id, character_id, name = std::move(name)] {
        std::vector<DojangRanker> rows;
        const size_t count = std::min(board_.size(), kDojangRankingListSize);
        rows.reserve(count + 1);
        rows.push_back({.name = name});
        const auto own = std::ranges::find(board_, character_id,
                                           &db::DojangRankingRow::character_id);
        if (own != board_.end()) {
          rows.front().rank =
              DisplayRank(static_cast<size_t>(own - board_.begin()) + 1);
          rows.front().seconds = own->best_seconds;
        }
        for (size_t index = 0; index < count; ++index) {
          const auto& row = board_[index];
          rows.push_back({.rank = DisplayRank(index + 1),
                          .name = std::string(row.name.view()),
                          .seconds = row.best_seconds});
        }
        channels_[channel_id]->PostDojangRanking(character_id, std::move(rows));
      },
      true);
}

void DojangRankingService::OnUserEnter(const uint8_t channel_id,
                                       const uint32_t character_id) {
  Submit(util::NowUnixMillis(), [this, channel_id, character_id] {
    online_[character_id] = channel_id;
    DeliverPlace(character_id, channel_id);
  });
}

void DojangRankingService::DeliverPlace(const uint32_t character_id,
                                        const uint8_t channel_id) const {
  if (published_week_ == week_ - 1) {
    const auto found = last_places_.find(character_id);
    const uint32_t place = found == last_places_.end() ? 0 : found->second;
    channels_[channel_id]->PostDojangWeekResult(character_id, published_week_,
                                                place);
  }
}

void DojangRankingService::OnUserLeave(const uint8_t channel_id,
                                       const uint32_t character_id) {
  Submit(util::NowUnixMillis(), [this, channel_id, character_id] {
    if (const auto found = online_.find(character_id);
        found != online_.end() && found->second == channel_id) {
      online_.erase(found);
    }
  });
}

void DojangRankingService::OnCharacterDeleted(const uint32_t character_id) {
  Submit(util::NowUnixMillis(), [this, character_id] {
    std::erase_if(board_, [character_id](const auto& row) {
      return row.character_id == character_id;
    });
    online_.erase(character_id);
    last_places_.erase(character_id);
  });
}

void DojangRankingService::Notice(const std::string_view text) const {
  for (DojangRankingMailbox* channel : channels_) {
    if (channel != nullptr) {
      channel->PostDojangNotice(std::string(text));
    }
  }
}

void DojangRankingService::Drain() {
  std::promise<void> done;
  asio::post(context_, [this, &done] {
    timer_.cancel();
    if (!stopping_) {
      stopping_ = true;
      if (write_phase_ == WritePhase::kRetry) {
        retry_timer_.cancel();
        write_phase_ = WritePhase::kIdle;
        FlushWrites();
      }
    }
    done.set_value();
  });
  done.get_future().wait();
}

}  // namespace lonems::world::dojang

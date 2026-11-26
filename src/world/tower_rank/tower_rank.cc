#include "world/tower_rank/tower_rank.h"

#include <algorithm>
#include <asio/post.hpp>
#include <chrono>
#include <format>
#include <future>
#include <iterator>
#include <optional>
#include <span>
#include <tuple>

#include "net/packets/wvs_context/tower_rank_packet.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::world::tower_rank {

namespace {

constexpr size_t kMaxTowerRankRequests = 4096;

bool RanksAbove(const db::TowerRankingRow& left,
                const db::TowerRankingRow& right) {
  return std::tuple(-int32_t{left.floor}, left.time_sec, left.recorded_at,
                    left.character_id) <
         std::tuple(-int32_t{right.floor}, right.time_sec, right.recorded_at,
                    right.character_id);
}

bool ClimbsHigher(const db::TowerRankingRow& stored, const int32_t floor,
                  const uint32_t seconds) {
  return std::tuple(-floor, seconds) <
         std::tuple(-int32_t{stored.floor}, stored.time_sec);
}

net::packets::wvs_context::TowerScoreEntry ScoreEntryOf(
    const db::TowerRankingRow& row) {
  return {.character_id = row.character_id,
          .account_id = row.account_id,
          .character_name = row.name.view(),
          .floor = row.floor,
          .score_time = row.time_sec,
          .record_time = util::UnixMillisToFileTime(row.recorded_at)};
}

bool ValidTowerFirst(const TowerWorldFirst kind) {
  return kind == TowerWorldFirst::kDorothyDeath ||
         kind == TowerWorldFirst::kDorothyKill;
}

std::string_view TowerFirstText(const TowerWorldFirst kind) {
  return kind == TowerWorldFirst::kDorothyKill
             ? "is the first in this world to defeat Dorothy"
             : "is the first in this world to fall to Dorothy";
}

}  // namespace

int32_t TowerWorldFirstMedal(const TowerWorldFirst kind) {
  switch (kind) {
    case TowerWorldFirst::kDorothyDeath:
      return kTowerFirstDorothyDeathMedal;
    case TowerWorldFirst::kDorothyKill:
      return kTowerFirstDorothyKillMedal;
  }
  return 0;
}

TowerRankService::TowerRankService(asio::io_context& context,
                                   db::Database& database,
                                   const uint8_t world_id)
    : context_(context),
      database_(database),
      world_id_(world_id),
      flush_timer_(context),
      load_gate_(kMaxTowerRankRequests) {}

void TowerRankService::RegisterChannel(const uint8_t channel_id,
                                       TowerRankMailbox& channel) {
  if (channels_.size() <= channel_id) {
    channels_.resize(size_t{channel_id} + 1);
  }
  channels_[channel_id] = &channel;
}

TowerRankMailbox* TowerRankService::Channel(const uint8_t channel_id) const {
  return channel_id < channels_.size() ? channels_[channel_id] : nullptr;
}

void TowerRankService::Start() {
  database_.Run(
      uint64_t{world_id_} + 2, context_.get_executor(),
      [world = world_id_](db::Connection& connection) {
        return db::LoadTowerRank(connection, world);
      },
      [this](db::Result<db::TowerRankData> data) {
        if (!data) {
          util::LogError("[TowerRank] World {} board load failed: {}",
                         world_id_, data.error().message);
          load_gate_.Fail();
          return;
        }
        board_ = std::move(data->rankings);
        std::erase_if(board_, [](const db::TowerRankingRow& row) {
          return row.character_id == 0 || row.floor < kTowerRankLowestFloor ||
                 row.floor > kTowerRankHighestFloor;
        });
        std::ranges::sort(board_, RanksAbove);
        RebuildIndex();
        for (const db::TowerWorldFirstRow& first : data->world_firsts) {
          if (first.kind < firsts_taken_.size()) {
            firsts_taken_[first.kind] = true;
          }
        }
        util::LogInfo("[TowerRank] World {} loaded {} rows and {} firsts.",
                      world_id_, board_.size(), data->world_firsts.size());
        load_gate_.Open();
        ScheduleFlush();
      });
}

void TowerRankService::Submit(std::function<void()> action,
                              const bool from_client) {
  if (from_client && posted_requests_.fetch_add(1, std::memory_order_relaxed) >=
                         kMaxTowerRankRequests) {
    posted_requests_.fetch_sub(1, std::memory_order_relaxed);
    util::LogWarn("[TowerRank] World {} dropped a request: too many posted.",
                  world_id_);
    return;
  }
  asio::post(context_, [this, action = std::move(action), from_client] mutable {
    if (from_client) {
      posted_requests_.fetch_sub(1, std::memory_order_relaxed);
    }
    if (load_gate_.RunOrQueue(std::move(action)) ==
        util::LoadGateResult::kQueueFull) {
      util::LogWarn("[TowerRank] World {} startup request queue is full.",
                    world_id_);
    }
  });
}

void TowerRankService::ScheduleFlush() {
  if (stopping_) {
    return;
  }
  flush_timer_.expires_after(kTowerRankFlushInterval);
  flush_timer_.async_wait([this](const asio::error_code& error) {
    if (!error) {
      FlushWrites();
      ScheduleFlush();
    }
  });
}

void TowerRankService::RebuildIndex() {
  index_by_character_.clear();
  characters_by_account_.clear();
  index_by_character_.reserve(board_.size());
  for (size_t i = 0; i < board_.size(); ++i) {
    const db::TowerRankingRow& row = board_[i];
    index_by_character_.emplace(row.character_id, i);
    if (row.account_id != 0) {
      characters_by_account_[row.account_id].push_back(row.character_id);
    }
  }
}

void TowerRankService::AddAccountCharacter(const uint32_t account_id,
                                           const uint32_t character_id) {
  if (account_id == 0) {
    return;
  }
  std::vector<uint32_t>& list = characters_by_account_[account_id];
  if (!std::ranges::contains(list, character_id)) {
    list.push_back(character_id);
  }
}

void TowerRankService::RemoveAccountCharacter(const uint32_t account_id,
                                              const uint32_t character_id) {
  if (account_id == 0) {
    return;
  }
  const auto found = characters_by_account_.find(account_id);
  if (found == characters_by_account_.end()) {
    return;
  }
  std::erase(found->second, character_id);
  if (found->second.empty()) {
    characters_by_account_.erase(found);
  }
}

void TowerRankService::MarkDirty(const uint32_t character_id) {
  if (!std::ranges::contains(dirty_, character_id)) {
    dirty_.push_back(character_id);
  }
}

void TowerRankService::FlushWrites() {
  if (write_phase_ != WritePhase::kIdle ||
      (dirty_.empty() && deleted_.empty() && !reset_pending_)) {
    return;
  }
  const auto write = std::make_shared<db::TowerRankWrite>();
  write->reset = std::exchange(reset_pending_, false);
  write->deleted = std::exchange(deleted_, {});
  write->rows.reserve(dirty_.size());
  for (const uint32_t character_id : dirty_) {
    if (const auto found = index_by_character_.find(character_id);
        found != index_by_character_.end()) {
      write->rows.push_back(board_[found->second]);
    }
  }
  dirty_.clear();
  write_phase_ = WritePhase::kWriting;
  database_.Run(
      uint64_t{world_id_} + 2, context_.get_executor(),
      [world = world_id_, write](db::Connection& connection) {
        return db::WriteTowerRank(connection, world, *write);
      },
      [this, write](const db::Status& status) {
        write_phase_ = WritePhase::kIdle;
        if (!status) {
          reset_pending_ = reset_pending_ || write->reset;
          deleted_.insert(deleted_.end(), write->deleted.begin(),
                          write->deleted.end());
          for (const db::TowerRankingRow& row : write->rows) {
            if (index_by_character_.contains(row.character_id)) {
              MarkDirty(row.character_id);
            }
          }
          drain_failed_ = stopping_;
          util::LogError("[TowerRank] World {} has {} unsaved rows: {}",
                         world_id_, dirty_.size(), status.error().message);
          return;
        }
        if (stopping_) {
          FlushWrites();
        }
      });
}

void TowerRankService::ReportRun(TowerRunReport report) {
  if (report.character_id == 0 || report.floor < kTowerRankLowestFloor ||
      report.floor > kTowerRankHighestFloor) {
    return;
  }
  Submit([this, report = std::move(report)] {
    const auto indexed = index_by_character_.find(report.character_id);
    const bool existed = indexed != index_by_character_.end();
    size_t old_index = existed ? indexed->second : board_.size();
    const bool climbed = !existed || ClimbsHigher(board_[old_index],
                                                  report.floor, report.seconds);
    if (!climbed) {
      db::TowerRankingRow& stored = board_[old_index];
      if (stored.name.view() != report.name ||
          stored.account_id != report.account_id) {
        if (stored.account_id != report.account_id) {
          RemoveAccountCharacter(stored.account_id, report.character_id);
          AddAccountCharacter(report.account_id, report.character_id);
        }
        stored.name.assign(report.name);
        stored.account_id = report.account_id;
        MarkDirty(report.character_id);
      }
      return;
    }
    const bool was_first = existed && old_index == 0;
    if (!existed) {
      board_.emplace_back();
      old_index = board_.size() - 1;
      index_by_character_.emplace(report.character_id, old_index);
      AddAccountCharacter(report.account_id, report.character_id);
    } else if (board_[old_index].account_id != report.account_id) {
      RemoveAccountCharacter(board_[old_index].account_id, report.character_id);
      AddAccountCharacter(report.account_id, report.character_id);
    }
    db::TowerRankingRow& row = board_[old_index];
    row.character_id = report.character_id;
    row.account_id = report.account_id;
    row.name.assign(report.name);
    row.floor = static_cast<uint8_t>(report.floor);
    row.time_sec = report.seconds;
    row.recorded_at = report.recorded_at;
    MarkDirty(report.character_id);
    const auto found = board_.begin() + static_cast<ptrdiff_t>(old_index);
    const auto position =
        std::lower_bound(board_.begin(), found, *found, RanksAbove);
    const auto new_index = static_cast<size_t>(position - board_.begin());
    std::rotate(position, found, std::next(found));
    for (size_t i = new_index; i <= old_index; ++i) {
      index_by_character_[board_[i].character_id] = i;
    }
    util::LogInfo(
        "[TowerRank] World {} character {} reached floor {} in {} seconds.",
        world_id_, report.character_id, report.floor, report.seconds);
    if (new_index == 0 && !was_first) {
      const std::chrono::hh_mm_ss clock{std::chrono::seconds{report.seconds}};
      // StringPool 6200, which no plain client code reads
      Notice(std::format(
          "{} has ranked number 1 in the Tower of Oz by reaching Floor {} in "
          "{:02} hr {:02} min {:02} sec.",
          report.name, report.floor, clock.hours().count(),
          clock.minutes().count(), clock.seconds().count()));
    }
  });
}

void TowerRankService::ShowRanking(const uint8_t channel_id,
                                   const uint32_t character_id,
                                   const friends::FriendIds& friends) {
  Submit(
      [this, channel_id, character_id, friends] {
        TowerRankMailbox* channel = Channel(channel_id);
        if (channel == nullptr) {
          return;
        }
        const std::span characters =
            std::span(friends.character_ids)
                .first(std::min(friends.character_count,
                                friends.character_ids.size()));
        const std::span accounts =
            std::span(friends.account_ids)
                .first(std::min(friends.account_count,
                                friends.account_ids.size()));
        const size_t top_count = std::min(board_.size(), kTowerRankTopCount);
        std::vector<net::packets::wvs_context::TowerScoreEntry> top;
        top.reserve(top_count);
        for (size_t i = 0; i < top_count; ++i) {
          top.push_back(ScoreEntryOf(board_[i]));
        }
        std::vector<size_t> friend_indices;
        friend_indices.reserve(characters.size() + accounts.size());
        for (const uint32_t friend_id : characters) {
          if (friend_id == character_id) {
            continue;
          }
          if (const auto found = index_by_character_.find(friend_id);
              found != index_by_character_.end()) {
            friend_indices.push_back(found->second);
          }
        }
        for (const uint32_t account_id : accounts) {
          if (account_id == 0) {
            continue;
          }
          const auto account_chars = characters_by_account_.find(account_id);
          if (account_chars == characters_by_account_.end()) {
            continue;
          }
          for (const uint32_t friend_id : account_chars->second) {
            if (friend_id == character_id) {
              continue;
            }
            if (const auto found = index_by_character_.find(friend_id);
                found != index_by_character_.end()) {
              friend_indices.push_back(found->second);
            }
          }
        }
        std::ranges::sort(friend_indices);
        const auto duplicates = std::ranges::unique(friend_indices);
        friend_indices.erase(duplicates.begin(), duplicates.end());
        if (friend_indices.size() > kTowerRankFriendCount) {
          friend_indices.resize(kTowerRankFriendCount);
        }
        std::optional<size_t> own_index;
        if (const auto own = index_by_character_.find(character_id);
            own != index_by_character_.end()) {
          own_index = own->second;
        }
        std::vector<net::packets::wvs_context::TowerScoreEntry> mates;
        mates.reserve(friend_indices.size() + (own_index ? 1 : 0));
        bool own_added = !own_index.has_value();
        for (const size_t idx : friend_indices) {
          if (!own_added && *own_index < idx) {
            mates.push_back(ScoreEntryOf(board_[*own_index]));
            own_added = true;
          }
          mates.push_back(ScoreEntryOf(board_[idx]));
        }
        if (!own_added) {
          mates.push_back(ScoreEntryOf(board_[*own_index]));
        }
        channel->PostTowerRanking(
            character_id, net::packets::wvs_context::TopTowerRankResult(top),
            net::packets::wvs_context::FriendTowerRankResult(mates));
      },
      true);
}

void TowerRankService::ReportWorldFirst(const uint8_t channel_id,
                                        const TowerWorldFirst kind,
                                        const uint32_t character_id,
                                        std::string name) {
  if (character_id == 0 || !ValidTowerFirst(kind)) {
    return;
  }
  Submit([this, channel_id, kind, character_id, name = std::move(name)] {
    const size_t index = std::to_underlying(kind);
    if (firsts_taken_[index]) {
      return;
    }
    firsts_taken_[index] = true;
    db::TowerWorldFirstRow row;
    row.kind = std::to_underlying(kind);
    row.character_id = character_id;
    row.name.assign(name);
    row.recorded_at = util::NowUnixMillis();
    database_.Run(
        uint64_t{world_id_} + 2, context_.get_executor(),
        [world = world_id_, row](db::Connection& connection) {
          return db::InsertTowerWorldFirst(connection, world, row);
        },
        [this, channel_id, kind, index, character_id,
         name](const db::Result<bool>& stored) {
          if (!stored) {
            firsts_taken_[index] = false;
            util::LogError("[TowerRank] World {} first {} not stored: {}",
                           world_id_, index, stored.error().message);
            return;
          }
          if (!*stored) {
            util::LogInfo("[TowerRank] World {} first {} was already held.",
                          world_id_, index);
            return;
          }
          util::LogInfo("[TowerRank] World {} first {} goes to character {}.",
                        world_id_, index, character_id);
          if (TowerRankMailbox* channel = Channel(channel_id)) {
            channel->PostTowerWorldFirst(character_id, kind);
          } else {
            util::LogError(
                "[TowerRank] World {} channel {} is gone, character {} has no "
                "medal for first {}.",
                world_id_, channel_id, character_id, index);
          }
          Notice(
              std::format("[Tower of Oz] {} {}.", name, TowerFirstText(kind)));
        });
  });
}

void TowerRankService::Reset() {
  Submit([this] {
    util::LogInfo("[TowerRank] World {} board of {} rows reset.", world_id_,
                  board_.size());
    board_.clear();
    index_by_character_.clear();
    characters_by_account_.clear();
    dirty_.clear();
    deleted_.clear();
    reset_pending_ = true;
    FlushWrites();
  });
}

void TowerRankService::OnCharacterDeleted(const uint32_t character_id) {
  Submit([this, character_id] {
    std::erase(dirty_, character_id);
    const auto found = index_by_character_.find(character_id);
    if (found == index_by_character_.end()) {
      return;
    }
    const size_t idx = found->second;
    RemoveAccountCharacter(board_[idx].account_id, character_id);
    index_by_character_.erase(found);
    board_.erase(board_.begin() + static_cast<ptrdiff_t>(idx));
    for (size_t i = idx; i < board_.size(); ++i) {
      index_by_character_[board_[i].character_id] = i;
    }
    deleted_.push_back(character_id);
  });
}

void TowerRankService::Notice(const std::string_view text) const {
  for (TowerRankMailbox* channel : channels_) {
    if (channel != nullptr) {
      channel->PostTowerRankNotice(std::string(text));
    }
  }
}

void TowerRankService::Drain() {
  std::promise<void> done;
  asio::post(context_, [this, &done] {
    stopping_ = true;
    flush_timer_.cancel();
    if (!drain_failed_) {
      FlushWrites();
    }
    done.set_value();
  });
  done.get_future().wait();
}

bool ReportTowerRun(const user::User& user, const int32_t floor,
                    const uint32_t seconds) {
  if (user.world_notifier() == nullptr) {
    return false;
  }
  user.world_notifier()->OnTowerRunReported(user, floor, seconds);
  return true;
}

bool ShowTowerRank(const user::User& user) {
  if (user.world_notifier() == nullptr) {
    return false;
  }
  user.world_notifier()->OnTowerRankRequested(user);
  return true;
}

bool ReportTowerWorldFirst(const user::User& user, const TowerWorldFirst kind) {
  if (user.world_notifier() == nullptr) {
    return false;
  }
  user.world_notifier()->OnTowerWorldFirst(user, kind);
  return true;
}

bool ResetTowerRank(const user::User& user) {
  if (user.world_notifier() == nullptr) {
    return false;
  }
  user.world_notifier()->OnTowerRankReset();
  return true;
}

}  // namespace lonems::world::tower_rank

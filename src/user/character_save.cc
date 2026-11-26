#include "user/character_save.h"

#include <errmsg.h>
#include <mysqld_error.h>

#include <array>
#include <asio/any_io_executor.hpp>
#include <asio/execution_context.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

#include "db/character_repository.h"
#include "db/connection.h"
#include "db/database.h"
#include "db/trunk_repository.h"
#include "game/job/job.h"
#include "util/log.h"

namespace lonems::user {

namespace {

constexpr std::array<std::chrono::milliseconds, 5> kLogoutSaveRetryDelays{
    std::chrono::milliseconds{200},  std::chrono::milliseconds{400},
    std::chrono::milliseconds{800},  std::chrono::milliseconds{1000},
    std::chrono::milliseconds{1200},
};

class InlineIoContext final : public asio::execution_context {};

struct InlineIoExecutor {
  [[nodiscard]] static asio::execution_context& query(
      asio::execution::context_t) noexcept {
    static InlineIoContext context;
    return context;
  }

  [[nodiscard]] static constexpr asio::execution::blocking_t query(
      asio::execution::blocking_t) noexcept {
    return asio::execution::blocking_t::never;
  }

  [[nodiscard]] static constexpr InlineIoExecutor require(
      asio::execution::blocking_t::never_t) noexcept {
    return {};
  }

  template <typename Function>
  void execute(Function&& function) const {
    std::forward<Function>(function)();
  }

  bool operator==(const InlineIoExecutor&) const noexcept = default;
};

[[nodiscard]] bool IsTransientSaveError(const db::DbError& error) noexcept {
  return error.IsRetryable() || error.IsConnectionLost() ||
         error.code == CR_CONN_HOST_ERROR ||
         error.code == CR_CONNECTION_ERROR ||
         error.code == ER_SERVER_SHUTDOWN || error.code == ER_CON_COUNT_ERROR;
}

[[nodiscard]] db::Result<bool> ExecuteSaveCharacter(
    db::Connection& connection, const CharacterSnapshot& snapshot) {
  const db::CharacterRows rows = ToRows(snapshot);
  bool wrote_character = false;
  auto committed = connection.Transaction([&] -> db::Result<bool> {
    wrote_character = false;
    auto saved = db::SaveCharacter(connection, rows);
    if (saved && *saved) {
      wrote_character = true;
      return saved;
    }
    // A retry after a lost commit matches no row, which is not a stale save
    if (saved && !*saved && rows.trunk) {
      return db::IsTrunkSaved(connection, *rows.trunk);
    }
    return saved;
  });
  if (committed && *committed && wrote_character) {
    db::ConfirmCharacterRecordMask(rows);
  }
  return committed;
}

struct LogoutSaveState {
  CharacterSnapshot snapshot;
  size_t retry = 0;
  SaveQueueDrained drained = nullptr;
};

void Finish(LogoutSaveState& state) {
  if (state.drained) {
    state.drained();
  }
}

void SubmitLogoutSave(db::Database& database,
                      std::shared_ptr<LogoutSaveState> state) {
  const uint32_t character_id = state->snapshot.character->id();
  auto work = [state](db::Connection& connection) -> db::Result<bool> {
    return ExecuteSaveCharacter(connection, state->snapshot);
  };
  database.Run(
      character_id, asio::any_io_executor{InlineIoExecutor{}}, std::move(work),
      [&database,
       state = std::move(state)](db::Result<bool> saved) mutable -> void {
        const uint32_t id = state->snapshot.character->id();
        const uint64_t save_seq = state->snapshot.save_seq;
        if (!saved) {
          if (IsTransientSaveError(saved.error()) &&
              state->retry < kLogoutSaveRetryDelays.size()) {
            const std::chrono::milliseconds delay =
                kLogoutSaveRetryDelays[state->retry];
            ++state->retry;
            util::LogWarn(
                "[Database] Retrying logout save {} of character {} "
                "(retry {}/{}) after {} ms: {} ({})",
                save_seq, id, state->retry, kLogoutSaveRetryDelays.size(),
                delay.count(), saved.error().message, saved.error().code);
            std::this_thread::sleep_for(delay);
            SubmitLogoutSave(database, std::move(state));
            return;
          }
          util::LogError(
              "[Database] Background save {} of character {} failed: {} ({})",
              save_seq, id, saved.error().message, saved.error().code);
          Finish(*state);
          return;
        }
        if (!*saved) {
          util::LogWarn("[Database] Save {} of character {} was stale.",
                        save_seq, id);
        }
        Finish(*state);
      });
}

}  // namespace

db::CharacterRows ToRows(const CharacterSnapshot& snapshot) {
  db::CharacterRows rows = snapshot.character->ToRows(snapshot.save_seq);
  rows.key_mapped = snapshot.key_mapped.ToRecords(
      game::job::IsBeastTamerJob(snapshot.character->character_stat().job));
  if (snapshot.trunk) {
    rows.trunk = world::trunk::ToRows(*snapshot.trunk);
  }
  rows.cash_charges = snapshot.cash_charges;
  rows.account_services = snapshot.account_services;
  rows.account_star_planet = snapshot.account_star_planet;
  rows.rename = snapshot.rename;
  return rows;
}

void SaveCharacter(db::Database& database, CharacterSnapshot snapshot) {
  SaveCharacter(database, std::move(snapshot), nullptr);
}

void SaveCharacter(db::Database& database, CharacterSnapshot snapshot,
                   SaveQueueDrained drained) {
  SubmitLogoutSave(database, std::make_shared<LogoutSaveState>(LogoutSaveState{
                                 .snapshot = std::move(snapshot),
                                 .retry = 0,
                                 .drained = std::move(drained)}));
}

void SaveCharacter(db::Database& database, asio::any_io_executor reply_to,
                   CharacterSnapshot snapshot, SaveCharacterDone on_done) {
  const uint32_t character_id = snapshot.character->id();
  const uint64_t save_seq = snapshot.save_seq;
  database.Run(
      character_id, std::move(reply_to),
      [snapshot = std::move(snapshot)](db::Connection& connection) {
        return ExecuteSaveCharacter(connection, snapshot);
      },
      [character_id, save_seq,
       on_done = std::move(on_done)](const db::Result<bool>& saved) mutable {
        bool committed = false;
        if (!saved) {
          util::LogError("[Database] Save {} of character {} failed: {} ({})",
                         save_seq, character_id, saved.error().message,
                         saved.error().code);
        } else if (!*saved) {
          util::LogWarn("[Database] Save {} of character {} was stale.",
                        save_seq, character_id);
        } else {
          committed = true;
        }
        if (on_done) {
          on_done(committed);
        }
      });
}

void SaveCharacters(db::Database& database, const uint64_t shard_key,
                    asio::any_io_executor reply_to,
                    std::vector<CharacterSnapshot> snapshots,
                    SaveCharactersExtra extra, SaveCharacterDone on_done) {
  database.Run(
      shard_key, std::move(reply_to),
      [snapshots = std::move(snapshots),
       extra = std::move(extra)](db::Connection& connection) mutable {
        std::vector<db::CharacterRows> rows;
        rows.reserve(snapshots.size());
        for (const CharacterSnapshot& snapshot : snapshots) {
          rows.push_back(ToRows(snapshot));
        }
        std::vector<const db::CharacterRows*> written;
        written.reserve(rows.size());
        auto committed = connection.Transaction([&] -> db::Status {
          if (auto status = db::SaveCharacters(connection, rows, &written);
              !status) {
            return status;
          }
          return extra ? extra(connection) : db::Status{};
        });
        if (committed) {
          for (const db::CharacterRows* row : written) {
            db::ConfirmCharacterRecordMask(*row);
          }
        }
        return committed;
      },
      [shard_key,
       on_done = std::move(on_done)](const db::Status& saved) mutable {
        if (!saved) {
          util::LogError("[Database] Joint save on {} failed: {} ({})",
                         shard_key, saved.error().message, saved.error().code);
        }
        if (on_done) {
          on_done(saved.has_value());
        }
      });
}

void AfterCharacterSaves(db::Database& database, const uint32_t character_id,
                         SaveQueueDrained drained) {
  database.Run(
      character_id, asio::any_io_executor{InlineIoExecutor{}},
      [](db::Connection&) -> db::Status { return {}; },
      [drained = std::move(drained)](const db::Status&) mutable { drained(); });
}

}  // namespace lonems::user

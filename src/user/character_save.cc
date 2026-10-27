#include "user/character_save.h"

#include <cstdint>
#include <memory>
#include <utility>

#include "db/character_repository.h"
#include "db/connection.h"
#include "db/database.h"
#include "game/character/job.h"
#include "util/log.h"

namespace lonems::user {

db::CharacterRows ToRows(const CharacterSnapshot& snapshot) {
  db::CharacterRows rows = snapshot.character->ToRows(snapshot.save_seq);
  rows.key_mapped =
      snapshot.key_mapped.ToRecords(game::character::IsBeastTamerJob(
          snapshot.character->character_stat().job));
  return rows;
}

void SaveCharacter(db::Database& database, CharacterSnapshot snapshot) {
  const uint32_t character_id = snapshot.character->id();
  database.Run(
      character_id,
      [snapshot =
           std::move(snapshot)](db::Connection& connection) -> db::Status {
        const db::CharacterRows rows = ToRows(snapshot);
        auto saved = connection.Transaction(
            [&] { return db::SaveCharacter(connection, rows); });
        if (!saved) {
          return std::unexpected(std::move(saved.error()));
        }
        if (!*saved) {
          util::LogWarn("[Database] Save {} of character {} was stale.",
                        snapshot.save_seq, snapshot.character->id());
        }
        return {};
      });
}

}  // namespace lonems::user

#ifndef LONEMS_USER_CHARACTER_SAVE_H_
#define LONEMS_USER_CHARACTER_SAVE_H_

#include <asio/any_io_executor.hpp>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "db/character_repository.h"
#include "db/database.h"
#include "game/character/character_data.h"
#include "user/key_mapped/key_mapped_data.h"
#include "world/trunk/trunk.h"

namespace lonems::user {

struct CharacterSnapshot {
  std::unique_ptr<game::character::CharacterData> character;
  KeyMappedData key_mapped;
  uint64_t save_seq = 0;
  // Set while a trunk move is unsaved, so both owners write together
  std::optional<world::trunk::TrunkSnapshot> trunk = std::nullopt;
  // The account's earned Maple Points, written once by request id
  std::vector<db::CashCharge> cash_charges;
  std::vector<db::AccountService> account_services;
  std::optional<db::AccountStarPlanetRow> account_star_planet = std::nullopt;
  std::optional<db::CharacterRename> rename = std::nullopt;
};

using SaveCharacterDone = std::move_only_function<void(bool committed)>;
using SaveQueueDrained = std::move_only_function<void()>;
// Rows written after the characters in the same transaction
using SaveCharactersExtra =
    std::move_only_function<db::Status(db::Connection&)>;

// The rows a save writes, for a transaction that saves with other rows
[[nodiscard]] db::CharacterRows ToRows(const CharacterSnapshot& snapshot);

void SaveCharacter(db::Database& database, CharacterSnapshot snapshot);
// A logout save. drained runs once it ended, committed or not
void SaveCharacter(db::Database& database, CharacterSnapshot snapshot,
                   SaveQueueDrained drained);
void SaveCharacter(db::Database& database, asio::any_io_executor reply_to,
                   CharacterSnapshot snapshot, SaveCharacterDone on_done);
// One transaction on shard_key. A stale character already holds the change
void SaveCharacters(db::Database& database, uint64_t shard_key,
                    asio::any_io_executor reply_to,
                    std::vector<CharacterSnapshot> snapshots,
                    SaveCharactersExtra extra, SaveCharacterDone on_done);
// Runs drained after everything queued so far for this character
void AfterCharacterSaves(db::Database& database, uint32_t character_id,
                         SaveQueueDrained drained);

}  // namespace lonems::user

#endif  // LONEMS_USER_CHARACTER_SAVE_H_

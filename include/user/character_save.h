#ifndef LONEMS_USER_CHARACTER_SAVE_H_
#define LONEMS_USER_CHARACTER_SAVE_H_

#include <cstdint>
#include <memory>

#include "db/character_repository.h"
#include "db/database.h"
#include "game/character/character_data.h"
#include "user/key_mapped/key_mapped_data.h"

namespace lonems::user {

struct CharacterSnapshot {
  std::unique_ptr<game::character::CharacterData> character;
  KeyMappedData key_mapped;
  uint64_t save_seq = 0;
};

// The rows a save writes, for a transaction that saves with other rows
[[nodiscard]] db::CharacterRows ToRows(const CharacterSnapshot& snapshot);

void SaveCharacter(db::Database& database, CharacterSnapshot snapshot);

}  // namespace lonems::user

#endif  // LONEMS_USER_CHARACTER_SAVE_H_

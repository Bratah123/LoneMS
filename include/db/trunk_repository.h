#ifndef LONEMS_DB_TRUNK_REPOSITORY_H_
#define LONEMS_DB_TRUNK_REPOSITORY_H_

#include <cstdint>

#include "db/character_repository.h"
#include "db/connection.h"

namespace lonems::db {

// Creates the row on first use, so a trunk always has one
[[nodiscard]] Result<TrunkRows> LoadTrunk(Connection& connection,
                                          uint32_t account_id,
                                          uint8_t world_id);

// Run inside the save's transaction. False when the stored save_seq is newer
[[nodiscard]] Result<bool> UpdateTrunk(Connection& connection,
                                       const TrunkRows& rows);
[[nodiscard]] Status DeleteTrunkItems(Connection& connection,
                                      const TrunkRows& rows);
[[nodiscard]] Status InsertTrunkItems(Connection& connection,
                                      const TrunkRows& rows);

// Whether a save with this save_seq already committed
[[nodiscard]] Result<bool> IsTrunkSaved(Connection& connection,
                                        const TrunkRows& rows);

// A world's slot count, the default when the trunk was never opened
[[nodiscard]] Result<uint8_t> LoadTrunkSlotCount(Connection& connection,
                                                 uint32_t account_id,
                                                 uint8_t world_id);

}  // namespace lonems::db

#endif  // LONEMS_DB_TRUNK_REPOSITORY_H_

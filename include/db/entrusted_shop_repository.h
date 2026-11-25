#ifndef LONEMS_DB_ENTRUSTED_SHOP_REPOSITORY_H_
#define LONEMS_DB_ENTRUSTED_SHOP_REPOSITORY_H_

#include <cstdint>
#include <optional>

#include "db/connection.h"
#include "db/entrusted_shop_rows.h"

namespace lonems::db {

// Nullopt when the account has no shop on the world
[[nodiscard]] Result<std::optional<EntrustedShopRows>> LoadEntrustedShop(
    Connection& connection, uint32_t account_id, uint8_t world_id);

// Inserts the row for a new shop. False when one exists already
[[nodiscard]] Result<bool> InsertEntrustedShop(Connection& connection,
                                               const EntrustedShopRows& rows);

// Rewrites every row, inserting a missing one. False when the row is newer
[[nodiscard]] Result<bool> SaveEntrustedShop(Connection& connection,
                                             const EntrustedShopRows& rows);

// Deletes the shop once nothing is left in it
[[nodiscard]] Status DeleteEntrustedShop(Connection& connection,
                                         uint32_t account_id, uint8_t world_id);

// Startup: open shops of a channel close, their goods wait at Fredrick
[[nodiscard]] Status CloseOpenEntrustedShops(Connection& connection,
                                             uint8_t world_id, uint8_t channel,
                                             int64_t now);

}  // namespace lonems::db

#endif  // LONEMS_DB_ENTRUSTED_SHOP_REPOSITORY_H_

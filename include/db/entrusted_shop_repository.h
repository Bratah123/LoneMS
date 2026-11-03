#ifndef LONEMS_DB_ENTRUSTED_SHOP_REPOSITORY_H_
#define LONEMS_DB_ENTRUSTED_SHOP_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>

#include "db/character_repository.h"
#include "db/connection.h"

namespace lonems::db {

inline constexpr size_t kEntrustedShopTitleLength = 50;

struct EntrustedShopRow {
  uint32_t employer_id = 0;
  FixedString<kCharacterNameLength> employer_name;
  int32_t template_id = 0;
  FixedString<kEntrustedShopTitleLength> title;
  uint8_t state = 0;
  uint8_t channel = 0;
  int32_t field_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  int16_t fh = 0;
  int64_t money = 0;
  int64_t opened_at = 0;
  int64_t closed_at = 0;
  int32_t next_sold_seq = 0;
  uint64_t save_seq = 0;

  LONEMS_COLUMNS(employer_id, employer_name, template_id, title, state, channel,
                 field_id, x, y, fh, money, opened_at, closed_at, next_sold_seq,
                 save_seq)
};

// An items row with its listing: the item, then slot, bundles, price
struct EntrustedShopItemRow {
  Item item;
  uint8_t slot = 0;
  uint16_t bundles = 0;
  uint16_t per_bundle = 0;
  int64_t price = 0;

  auto Columns() {
    return std::tuple_cat(item.Columns(),
                          std::tie(slot, bundles, per_bundle, price));
  }
  [[nodiscard]] auto Columns() const {
    return std::tuple_cat(item.Columns(),
                          std::tie(slot, bundles, per_bundle, price));
  }
};

struct EntrustedShopSoldRow {
  int32_t seq = 0;
  int32_t item_id = 0;
  uint16_t quantity = 0;
  int64_t money = 0;
  FixedString<kCharacterNameLength> buyer;

  LONEMS_COLUMNS(seq, item_id, quantity, money, buyer)
};

// One account's Hired Merchant on one world, its whole set of rows
struct EntrustedShopRows {
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  EntrustedShopRow shop;
  std::vector<EntrustedShopItemRow> items;
  std::vector<EntrustedShopSoldRow> sold;
  std::vector<FixedString<kCharacterNameLength>> blacklist;
};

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

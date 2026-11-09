#include "db/entrusted_shop_repository.h"

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/statements.h"

namespace lonems::db {

namespace {

// An item with its shop owner behind it, bound as one kInsertEntrustedShopItem
struct ShopOwnedItem {
  Item item;
  uint32_t account_id = 0;
  uint8_t world_id = 0;

  [[nodiscard]] auto Columns() const {
    return std::tuple_cat(item.Columns(), std::tie(account_id, world_id));
  }
};

struct ShopListing {
  int64_t sn = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  uint8_t slot = 0;
  uint16_t bundles = 0;
  uint16_t per_bundle = 0;
  int64_t price = 0;

  LONEMS_COLUMNS(sn, account_id, world_id, slot, bundles, per_bundle, price)
};

struct ShopSold {
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  int32_t seq = 0;
  int32_t item_id = 0;
  uint16_t quantity = 0;
  int64_t money = 0;
  FixedString<kCharacterNameLength> buyer;

  LONEMS_COLUMNS(account_id, world_id, seq, item_id, quantity, money, buyer)
};

struct ShopBlackListName {
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  FixedString<kCharacterNameLength> name;

  LONEMS_COLUMNS(account_id, world_id, name)
};

template <typename Row>
Status MoveAllRows(Rows& rows, std::vector<Row>& out) {
  while (true) {
    Row row;
    auto found = rows.NextRow(row);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return {};
    }
    out.push_back(std::move(row));
  }
}

Status WriteChildRows(Connection& connection, const EntrustedShopRows& rows) {
  const uint32_t account = rows.account_id;
  const uint8_t world = rows.world_id;
  for (const StatementId remove :
       {StatementId::kDeleteEntrustedShopListings,
        StatementId::kDeleteEntrustedShopItems,
        StatementId::kDeleteEntrustedShopSold,
        StatementId::kDeleteEntrustedShopBlacklist}) {
    if (auto status = connection.statement(remove).Execute(account, world);
        !status) {
      return status;
    }
  }
  std::vector<ShopOwnedItem> items;
  std::vector<ShopListing> listings;
  items.reserve(rows.items.size());
  listings.reserve(rows.items.size());
  for (const EntrustedShopItemRow& row : rows.items) {
    items.push_back(
        {.item = row.item, .account_id = account, .world_id = world});
    listings.push_back({.sn = row.item.sn,
                        .account_id = account,
                        .world_id = world,
                        .slot = row.slot,
                        .bundles = row.bundles,
                        .per_bundle = row.per_bundle,
                        .price = row.price});
  }
  if (auto status = connection.statement(StatementId::kInsertEntrustedShopItem)
                        .ExecuteRows(std::span<const ShopOwnedItem>(items));
      !status) {
    return status;
  }
  if (auto status =
          connection.statement(StatementId::kInsertEntrustedShopListing)
              .ExecuteRows(std::span<const ShopListing>(listings));
      !status) {
    return status;
  }
  std::vector<ShopSold> sold;
  sold.reserve(rows.sold.size());
  for (const EntrustedShopSoldRow& row : rows.sold) {
    sold.push_back({.account_id = account,
                    .world_id = world,
                    .seq = row.seq,
                    .item_id = row.item_id,
                    .quantity = row.quantity,
                    .money = row.money,
                    .buyer = row.buyer});
  }
  if (auto status = connection.statement(StatementId::kInsertEntrustedShopSold)
                        .ExecuteRows(std::span<const ShopSold>(sold));
      !status) {
    return status;
  }
  std::vector<ShopBlackListName> names;
  names.reserve(rows.blacklist.size());
  for (const auto& name : rows.blacklist) {
    names.push_back({.account_id = account, .world_id = world, .name = name});
  }
  return connection.statement(StatementId::kInsertEntrustedShopBlacklist)
      .ExecuteRows(std::span<const ShopBlackListName>(names));
}

Result<bool> HasEntrustedShop(Connection& connection,
                              const EntrustedShopRows& rows) {
  auto existing = connection.statement(StatementId::kSelectEntrustedShopSaveSeq)
                      .Query(rows.account_id, rows.world_id);
  if (!existing) {
    return std::unexpected(std::move(existing.error()));
  }
  uint64_t save_seq = 0;
  auto found = existing->Next(save_seq);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found;
}

Status InsertShopRow(Connection& connection, const EntrustedShopRows& rows) {
  const EntrustedShopRow& shop = rows.shop;
  return connection.statement(StatementId::kInsertEntrustedShop)
      .Execute(rows.account_id, rows.world_id, shop.employer_id,
               shop.employer_name, shop.template_id, shop.title, shop.state,
               shop.channel, shop.field_id, shop.x, shop.y, shop.fh, shop.money,
               shop.opened_at, shop.closed_at, shop.next_sold_seq);
}

}  // namespace

Result<std::optional<EntrustedShopRows>> LoadEntrustedShop(
    Connection& connection, const uint32_t account_id, const uint8_t world_id) {
  EntrustedShopRows rows;
  rows.account_id = account_id;
  rows.world_id = world_id;
  {
    auto shops = connection.statement(StatementId::kSelectEntrustedShop)
                     .Query(account_id, world_id);
    if (!shops) {
      return std::unexpected(std::move(shops.error()));
    }
    auto found = shops->NextRow(rows.shop);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return std::nullopt;
    }
  }
  {
    auto items = connection.statement(StatementId::kSelectEntrustedShopItems)
                     .Query(account_id, world_id);
    if (!items) {
      return std::unexpected(std::move(items.error()));
    }
    if (auto status = MoveAllRows(*items, rows.items); !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  {
    auto sold = connection.statement(StatementId::kSelectEntrustedShopSold)
                    .Query(account_id, world_id);
    if (!sold) {
      return std::unexpected(std::move(sold.error()));
    }
    if (auto status = MoveAllRows(*sold, rows.sold); !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  auto names = connection.statement(StatementId::kSelectEntrustedShopBlacklist)
                   .Query(account_id, world_id);
  if (!names) {
    return std::unexpected(std::move(names.error()));
  }
  while (true) {
    FixedString<kCharacterNameLength> name;
    auto found = names->Next(name);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      break;
    }
    rows.blacklist.push_back(name);
  }
  return rows;
}

Result<bool> InsertEntrustedShop(Connection& connection,
                                 const EntrustedShopRows& rows) {
  const Result<bool> exists = HasEntrustedShop(connection, rows);
  if (!exists) {
    return std::unexpected(exists.error());
  }
  if (*exists) {
    return false;
  }
  if (auto status = InsertShopRow(connection, rows); !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (auto status = WriteChildRows(connection, rows); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return true;
}

Result<bool> SaveEntrustedShop(Connection& connection,
                               const EntrustedShopRows& rows) {
  const EntrustedShopRow& shop = rows.shop;
  Statement& update = connection.statement(StatementId::kUpdateEntrustedShop);
  if (auto status = update.Execute(
          shop.employer_id, shop.employer_name, shop.template_id, shop.title,
          shop.state, shop.channel, shop.field_id, shop.x, shop.y, shop.fh,
          shop.money, shop.opened_at, shop.closed_at, shop.next_sold_seq,
          shop.save_seq, rows.account_id, rows.world_id, shop.save_seq);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (update.affected_rows() == 0) {
    const Result<bool> exists = HasEntrustedShop(connection, rows);
    if (!exists) {
      return std::unexpected(exists.error());
    }
    if (*exists) {
      return false;
    }
    if (auto status = InsertShopRow(connection, rows); !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  if (auto status = WriteChildRows(connection, rows); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return true;
}

Status DeleteEntrustedShop(Connection& connection, const uint32_t account_id,
                           const uint8_t world_id) {
  return connection.statement(StatementId::kDeleteEntrustedShop)
      .Execute(account_id, world_id);
}

Status CloseOpenEntrustedShops(Connection& connection, const uint8_t world_id,
                               const uint8_t channel, const int64_t now) {
  constexpr uint8_t kOpen = 1;
  constexpr uint8_t kClosed = 2;
  return connection.statement(StatementId::kCloseOpenEntrustedShops)
      .Execute(kClosed, now, world_id, channel, kOpen);
}

}  // namespace lonems::db

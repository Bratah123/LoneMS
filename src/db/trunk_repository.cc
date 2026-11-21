#include "db/trunk_repository.h"

#include <cstdint>
#include <expected>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/statements.h"
#include "game/constants/item/trunk_constants.h"

namespace lonems::db {

namespace {

// An item with its trunk owner behind it, so ExecuteRows can bind it as one row
struct TrunkItemRow {
  Item item;
  uint32_t account_id = 0;
  uint8_t world_id = 0;

  [[nodiscard]] auto Columns() const {
    return std::tuple_cat(item.Columns(), std::tie(account_id, world_id));
  }
};

}  // namespace

Result<TrunkRows> LoadTrunk(Connection& connection, const uint32_t account_id,
                            const uint8_t world_id) {
  if (auto status = connection.statement(StatementId::kInsertTrunkIfMissing)
                        .Execute(account_id, world_id);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  TrunkRows trunk;
  trunk.account_id = account_id;
  trunk.world_id = world_id;
  {
    auto rows = connection.statement(StatementId::kSelectTrunk)
                    .Query(account_id, world_id);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    auto found = rows->Next(trunk.slot_count, trunk.money, trunk.save_seq);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
  }
  auto rows = connection.statement(StatementId::kSelectTrunkItems)
                  .Query(account_id, world_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  while (true) {
    Item item;
    auto found = rows->NextRow(item);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return trunk;
    }
    trunk.items.push_back(item);
  }
}

Result<bool> UpdateTrunk(Connection& connection, const TrunkRows& rows) {
  Statement& update = connection.statement(StatementId::kUpdateTrunk);
  if (auto status = update.Execute(rows.money, rows.save_seq, rows.account_id,
                                   rows.world_id, rows.save_seq);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return update.affected_rows() != 0;
}

Status DeleteTrunkItems(Connection& connection, const TrunkRows& rows) {
  return connection.statement(StatementId::kDeleteTrunkItems)
      .Execute(rows.account_id, rows.world_id);
}

Status InsertTrunkItems(Connection& connection, const TrunkRows& rows) {
  std::vector<TrunkItemRow> owned;
  owned.reserve(rows.items.size());
  for (const Item& item : rows.items) {
    owned.push_back({.item = item,
                     .account_id = rows.account_id,
                     .world_id = rows.world_id});
  }
  return connection.statement(StatementId::kInsertTrunkItem)
      .ExecuteRows(std::span<const TrunkItemRow>(owned));
}

Result<bool> IsTrunkSaved(Connection& connection, const TrunkRows& rows) {
  auto stored = connection.statement(StatementId::kSelectTrunkSaveSeq)
                    .Query(rows.account_id, rows.world_id);
  if (!stored) {
    return std::unexpected(std::move(stored.error()));
  }
  uint64_t save_seq = 0;
  auto found = stored->Next(save_seq);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found && save_seq >= rows.save_seq;
}

Result<uint8_t> LoadTrunkSlotCount(Connection& connection,
                                   const uint32_t account_id,
                                   const uint8_t world_id) {
  auto rows = connection.statement(StatementId::kSelectTrunkSlotCount)
                  .Query(account_id, world_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  uint8_t slot_count = game::constants::kTrunkDefaultSlotCount;
  auto found = rows->Next(slot_count);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return slot_count;
}

}  // namespace lonems::db

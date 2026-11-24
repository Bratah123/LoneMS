#include "db/cash_shop_repository.h"

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/account_repository.h"
#include "db/character_repository.h"
#include "db/connection.h"
#include "db/statements.h"
#include "db/trunk_repository.h"
#include "util/log.h"

namespace lonems::db {

namespace {

// Never a MariaDB code: rolls a cash transaction back without a retry
constexpr uint32_t kErrorCashRollback = 100;

DbError CashRollback() {
  return DbError{.code = kErrorCashRollback, .message = "cash rollback"};
}

bool IsCashRollback(const DbError& error) {
  return error.code == kErrorCashRollback;
}

struct AccountCash {
  CashBalance balance;
  uint8_t character_slots = 0;
  int32_t buy_char_count = 0;

  LONEMS_COLUMNS(balance.nx_credit, balance.maple_point, balance.reward_point,
                 balance.nx_prepaid, balance.vote_point, character_slots,
                 buy_char_count)
};

Result<AccountCash> SelectAccountCash(Connection& connection,
                                      const uint32_t account_id) {
  auto cash = QueryOne<AccountCash>(
      connection, StatementId::kSelectCashShopAccount, account_id);
  if (!cash) {
    return std::unexpected(std::move(cash.error()));
  }
  if (!*cash) {
    return std::unexpected(
        DbError{.code = kErrorCashRollback, .message = "no such account"});
  }
  auto rows = connection.statement(StatementId::kSelectAccountWorldPoints)
                  .Query(account_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  while (true) {
    uint8_t world_id = 0;
    int32_t points = 0;
    auto found = rows->Next(world_id, points);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return **cash;
    }
    if (world_id < kPointWorldCount) {
      (**cash).balance.donation_points[world_id] = points;
    }
  }
}

struct PendingCharge {
  int64_t charge_id = 0;
  uint8_t currency = 0;
  int32_t amount = 0;
  uint8_t world_id = 0;
  FixedString<kCashChargeSourceLength> source;
};

// Inside a transaction: adds the pending charges to balance and marks them
Status ApplyPendingCharges(Connection& connection, const uint32_t account_id,
                           const int64_t now, CashBalance& balance) {
  std::vector<PendingCharge> charges;
  {
    auto rows = connection.statement(StatementId::kSelectPendingCashCharges)
                    .Query(account_id);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    PendingCharge charge;
    while (true) {
      auto found = rows->Next(charge.charge_id, charge.currency, charge.amount,
                              charge.world_id, charge.source);
      if (!found) {
        return std::unexpected(std::move(found.error()));
      }
      if (!*found) {
        break;
      }
      charges.push_back(charge);
    }
  }
  if (charges.empty()) {
    return {};
  }
  bool applied_any = false;
  std::bitset<kPointWorldCount> changed_worlds;
  for (const PendingCharge& charge : charges) {
    const auto currency = static_cast<CashCurrency>(charge.currency);
    if (!IsCashCurrency(charge.currency) &&
        currency != CashCurrency::kVotePoint &&
        (currency != CashCurrency::kDonationPoint ||
         charge.world_id >= kPointWorldCount)) {
      util::LogError("[CashShop] Charge {} has unknown currency {}, skipped.",
                     charge.charge_id, charge.currency);
      continue;
    }
    int32_t& value = BalanceOf(balance, currency, charge.world_id);
    int64_t next = int64_t{value} + charge.amount;
    if (next < 0 || next > std::numeric_limits<int32_t>::max()) {
      if (charge.source.view() != kGameChargeSource) {
        util::LogError(
            "[CashShop] Charge {} of {} would take account {} to {}, skipped.",
            charge.charge_id, charge.amount, account_id, next);
        continue;
      }
      // Play already spent it, and a refusal would fail every later save
      const int64_t clamped =
          std::clamp<int64_t>(next, 0, std::numeric_limits<int32_t>::max());
      util::LogWarn(
          "[CashShop] Game charge {} of {} would take account {} currency {} "
          "to {}, applied as {}.",
          charge.charge_id, charge.amount, account_id, charge.currency, next,
          clamped);
      next = clamped;
    }
    value = static_cast<int32_t>(next);
    if (currency == CashCurrency::kDonationPoint) {
      changed_worlds.set(charge.world_id);
    }
    if (auto status = connection.statement(StatementId::kMarkCashChargeApplied)
                          .Execute(now, charge.charge_id);
        !status) {
      return status;
    }
    applied_any = true;
  }
  if (!applied_any) {
    return {};
  }
  for (uint8_t world_id = 0; world_id < kPointWorldCount; ++world_id) {
    if (changed_worlds[world_id]) {
      if (auto status =
              connection.statement(StatementId::kUpsertAccountWorldPoints)
                  .Execute(account_id, world_id,
                           balance.donation_points[world_id]);
          !status) {
        return status;
      }
    }
  }
  return connection.statement(StatementId::kUpdateAccountCashBalance)
      .Execute(balance.nx_credit, balance.maple_point, balance.reward_point,
               balance.nx_prepaid, balance.vote_point, account_id);
}

Result<int64_t> CountLocker(Connection& connection, const uint32_t account_id,
                            const uint8_t world_id) {
  return QueryScalar<int64_t>(connection, StatementId::kCountCashLockerItems,
                              account_id, world_id)
      .transform(
          [](const std::optional<int64_t> count) { return count.value_or(0); });
}

Result<bool> CharacterHasCashItem(Connection& connection,
                                  const uint32_t character_id,
                                  const int64_t cash_item_sn) {
  return QueryScalar<int64_t>(connection, StatementId::kCountCharacterCashItems,
                              character_id, cash_item_sn)
      .transform([](const std::optional<int64_t> count) {
        return count.value_or(0) > 0;
      });
}

StatementId DebitStatement(const CashCurrency currency) {
  switch (currency) {
    case CashCurrency::kMaplePoint:
      return StatementId::kUpdateAccountMaplePointIf;
    case CashCurrency::kNxPrepaid:
      return StatementId::kUpdateAccountNxPrepaidIf;
    case CashCurrency::kNxCredit:
    case CashCurrency::kRewardPoint:
    case CashCurrency::kVotePoint:
    case CashCurrency::kDonationPoint:
      break;
  }
  return StatementId::kUpdateAccountNxCreditIf;
}

Status SelectCommoditySns(Connection& connection, const StatementId id,
                          std::vector<int32_t>& out, const auto... params) {
  auto rows = connection.statement(id).Query(params...);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  while (true) {
    int32_t sn = 0;
    auto found = rows->Next(sn);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return {};
    }
    out.push_back(sn);
  }
}

Status InsertLockerRow(Connection& connection, const CashLockerRow& row) {
  return connection.statement(StatementId::kInsertCashLockerItem)
      .ExecuteTuple(row.Columns());
}

}  // namespace

Result<CashBalance> ApplyCashCharges(Connection& connection,
                                     const uint32_t account_id,
                                     const int64_t now) {
  return RefreshAccountCash(connection, account_id, {}, now)
      .transform(
          [](const CashBalanceSnapshot& snapshot) { return snapshot.balance; });
}

Result<CashBalanceSnapshot> RefreshAccountCash(
    Connection& connection, const uint32_t account_id,
    const std::span<const CashCharge> sealed, const int64_t now) {
  return connection.Transaction([&] -> Result<CashBalanceSnapshot> {
    auto cash = SelectAccountCash(connection, account_id);
    if (!cash) {
      return std::unexpected(std::move(cash.error()));
    }
    if (auto status =
            ApplyPendingCharges(connection, account_id, now, cash->balance);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    CashBalanceSnapshot snapshot{.balance = cash->balance, .applied = {}};
    for (const CashCharge& charge : sealed) {
      auto applied = QueryScalar<int64_t>(
          connection, StatementId::kSelectCashChargeAppliedAt, charge.source,
          charge.request_id);
      if (!applied) {
        return std::unexpected(std::move(applied.error()));
      }
      if (applied->value_or(0) != 0) {
        snapshot.applied.push_back(charge);
      }
    }
    return snapshot;
  });
}

Result<CashShopAccountRows> LoadCashShopAccount(
    Connection& connection, const uint32_t account_id, const uint8_t world_id,
    const std::span<const CashCharge> unsaved, const int64_t now) {
  return connection.Transaction([&] -> Result<CashShopAccountRows> {
    for (const CashCharge& charge : unsaved) {
      if (auto status = InsertCashCharge(connection, charge, now); !status) {
        return std::unexpected(std::move(status.error()));
      }
    }
    auto cash = SelectAccountCash(connection, account_id);
    if (!cash) {
      return std::unexpected(std::move(cash.error()));
    }
    if (auto status =
            ApplyPendingCharges(connection, account_id, now, cash->balance);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    auto trunk_slot_count =
        LoadTrunkSlotCount(connection, account_id, world_id);
    if (!trunk_slot_count) {
      return std::unexpected(std::move(trunk_slot_count.error()));
    }
    CashShopAccountRows result{.balance = cash->balance,
                               .trunk_slot_count = *trunk_slot_count,
                               .character_slots = cash->character_slots,
                               .buy_char_count = cash->buy_char_count,
                               .character_count = 0,
                               .max_character_level = 0,
                               .locker = {},
                               .favorites = {},
                               .cart = {},
                               .likes = {}};
    auto count = CountCharacters(connection, account_id, world_id);
    if (!count) {
      return std::unexpected(std::move(count.error()));
    }
    result.character_count = *count;
    auto max_level = SelectAccountMaxCharacterLevel(connection, account_id);
    if (!max_level) {
      return std::unexpected(std::move(max_level.error()));
    }
    result.max_character_level = *max_level;
    {
      auto rows = connection.statement(StatementId::kSelectCashLockerItems)
                      .Query(account_id, world_id);
      if (!rows) {
        return std::unexpected(std::move(rows.error()));
      }
      while (true) {
        CashLockerRow row;
        auto found = rows->NextRow(row);
        if (!found) {
          return std::unexpected(std::move(found.error()));
        }
        if (!*found) {
          break;
        }
        result.locker.push_back(row);
      }
    }
    if (auto status = SelectCommoditySns(
            connection, StatementId::kSelectCashShopFavorites, result.favorites,
            account_id, world_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    if (auto status =
            SelectCommoditySns(connection, StatementId::kSelectCashShopCart,
                               result.cart, account_id, world_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    if (auto status =
            SelectCommoditySns(connection, StatementId::kSelectCashShopLikes,
                               result.likes, account_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return result;
  });
}

Status SetCashShopFavorite(Connection& connection, const uint32_t account_id,
                           const uint8_t world_id, const int32_t commodity_sn,
                           const bool favorite, const int64_t now) {
  if (favorite) {
    return connection.statement(StatementId::kInsertCashShopFavorite)
        .Execute(account_id, world_id, commodity_sn, now);
  }
  return connection.statement(StatementId::kDeleteCashShopFavorite)
      .Execute(account_id, world_id, commodity_sn);
}

Status SaveCashShopCart(Connection& connection, const uint32_t account_id,
                        const uint8_t world_id,
                        const std::span<const int32_t> commodity_sns) {
  return connection.Transaction([&] -> Status {
    if (auto deleted = connection.statement(StatementId::kDeleteCashShopCart)
                           .Execute(account_id, world_id);
        !deleted) {
      return deleted;
    }
    Statement& insert =
        connection.statement(StatementId::kInsertCashShopCartItem);
    for (size_t slot = 0; slot < commodity_sns.size(); ++slot) {
      if (auto inserted =
              insert.Execute(account_id, world_id, static_cast<uint8_t>(slot),
                             commodity_sns[slot]);
          !inserted) {
        return inserted;
      }
    }
    return {};
  });
}

Status SetCashShopLike(Connection& connection, const uint32_t account_id,
                       const int32_t commodity_sn, const bool liked) {
  return connection
      .statement(liked ? StatementId::kInsertCashShopLike
                       : StatementId::kDeleteCashShopLike)
      .Execute(account_id, commodity_sn);
}

Result<std::vector<CashShopLikeCount>> LoadCashShopLikeCounts(
    Connection& connection) {
  auto rows =
      connection.statement(StatementId::kSelectCashShopLikeCounts).Query();
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  std::vector<CashShopLikeCount> counts;
  while (true) {
    CashShopLikeCount like;
    int64_t count = 0;
    auto found = rows->Next(like.commodity_sn, count);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return counts;
    }
    like.count = static_cast<uint32_t>(count);
    counts.push_back(like);
  }
}

Status InsertCashCharge(Connection& connection, const CashCharge& charge,
                        const int64_t now) {
  auto inserted =
      connection.statement(StatementId::kInsertCashCharge)
          .Execute(charge.account_id, std::to_underlying(charge.currency),
                   charge.amount,
                   charge.source.substr(0, kCashChargeSourceLength),
                   charge.request_id, now, charge.world_id);
  if (!inserted && inserted.error().IsDuplicateKey()) {
    return {};
  }
  return inserted;
}

Status ApplyCashChargesInTransaction(Connection& connection,
                                     const uint32_t account_id,
                                     const std::span<const CashCharge> charges,
                                     const int64_t now) {
  for (const CashCharge& charge : charges) {
    if (auto status = InsertCashCharge(connection, charge, now); !status) {
      return status;
    }
  }
  auto cash = SelectAccountCash(connection, account_id);
  if (!cash) {
    return std::unexpected(std::move(cash.error()));
  }
  return ApplyPendingCharges(connection, account_id, now, cash->balance);
}

Result<CashBalance> ChargeCash(Connection& connection, const CashCharge& charge,
                               const int64_t now) {
  return connection.Transaction([&] -> Result<CashBalance> {
    auto cash = SelectAccountCash(connection, charge.account_id);
    if (!cash) {
      return std::unexpected(std::move(cash.error()));
    }
    if (auto status = InsertCashCharge(connection, charge, now); !status) {
      return std::unexpected(std::move(status.error()));
    }
    if (auto status = ApplyPendingCharges(connection, charge.account_id, now,
                                          cash->balance);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    auto applied = QueryScalar<int64_t>(
        connection, StatementId::kSelectCashChargeAppliedAt,
        charge.source.substr(0, kCashChargeSourceLength), charge.request_id);
    if (!applied) {
      return std::unexpected(std::move(applied.error()));
    }
    if (applied->value_or(0) == 0) {
      return std::unexpected(
          DbError{.code = kErrorCashRollback,
                  .message = "charge would exceed balance limits"});
    }
    return cash->balance;
  });
}

Result<BuyCashItemOutcome> BuyCashItem(Connection& connection,
                                       const CashPurchaseRow& purchase,
                                       const CashLockerRow& locker_row,
                                       const size_t locker_max) {
  BuyCashItemOutcome outcome = BuyCashItemOutcome::kCommitted;
  auto result = connection.Transaction([&] -> Status {
    const int32_t balance_after = purchase.balance_before - purchase.price;
    if (auto inserted =
            connection.statement(StatementId::kInsertCashPurchase)
                .Execute(purchase.purchase_sn, purchase.account_id,
                         purchase.character_id, purchase.gift_to_account,
                         purchase.commodity_sn,
                         std::to_underlying(purchase.currency), purchase.price,
                         balance_after, purchase.created_at);
        !inserted) {
      if (inserted.error().IsDuplicateKey()) {
        outcome = BuyCashItemOutcome::kAlreadyCommitted;
        return {};
      }
      return inserted;
    }
    Statement& debit = connection.statement(DebitStatement(purchase.currency));
    if (auto status = debit.Execute(balance_after, purchase.account_id,
                                    purchase.balance_before);
        !status) {
      return status;
    }
    if (debit.affected_rows() != 1) {
      outcome = BuyCashItemOutcome::kBalanceChanged;
      return std::unexpected(CashRollback());
    }
    auto count =
        CountLocker(connection, locker_row.account_id, locker_row.world_id);
    if (!count) {
      return std::unexpected(std::move(count.error()));
    }
    if (std::cmp_greater_equal(*count, locker_max)) {
      outcome = BuyCashItemOutcome::kLockerFull;
      return std::unexpected(CashRollback());
    }
    return InsertLockerRow(connection, locker_row);
  });
  if (!result && !IsCashRollback(result.error())) {
    return std::unexpected(std::move(result.error()));
  }
  return outcome;
}

namespace {

// The purchase log, the debit and apply, which is false when the count moved
template <typename Apply>
Result<IncCountOutcome> CommitCountPurchase(Connection& connection,
                                            const CashPurchaseRow& purchase,
                                            const Apply& apply) {
  IncCountOutcome outcome = IncCountOutcome::kCommitted;
  auto result = connection.Transaction([&] -> Status {
    const int32_t balance_after = purchase.balance_before - purchase.price;
    if (auto inserted =
            connection.statement(StatementId::kInsertCashPurchase)
                .Execute(purchase.purchase_sn, purchase.account_id,
                         purchase.character_id, purchase.gift_to_account,
                         purchase.commodity_sn,
                         std::to_underlying(purchase.currency), purchase.price,
                         balance_after, purchase.created_at);
        !inserted) {
      if (inserted.error().IsDuplicateKey()) {
        outcome = IncCountOutcome::kAlreadyCommitted;
        return {};
      }
      return inserted;
    }
    Statement& debit = connection.statement(DebitStatement(purchase.currency));
    if (auto status = debit.Execute(balance_after, purchase.account_id,
                                    purchase.balance_before);
        !status) {
      return status;
    }
    if (debit.affected_rows() != 1) {
      outcome = IncCountOutcome::kBalanceChanged;
      return std::unexpected(CashRollback());
    }
    Result<bool> applied = apply();
    if (!applied) {
      return std::unexpected(std::move(applied.error()));
    }
    if (!*applied) {
      outcome = IncCountOutcome::kCountChanged;
      return std::unexpected(CashRollback());
    }
    return {};
  });
  if (!result && !IsCashRollback(result.error())) {
    return std::unexpected(std::move(result.error()));
  }
  return outcome;
}

template <typename... Args>
Result<bool> UpdateOneRow(Connection& connection, const StatementId id,
                          const Args&... args) {
  Statement& update = connection.statement(id);
  if (auto status = update.Execute(args...); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return update.affected_rows() == 1;
}

}  // namespace

Result<IncCountOutcome> IncTrunkCount(Connection& connection,
                                      const CashPurchaseRow& purchase,
                                      const uint8_t world_id,
                                      const uint8_t count_before,
                                      const uint8_t count_after) {
  return CommitCountPurchase(connection, purchase, [&] -> Result<bool> {
    if (auto status = connection.statement(StatementId::kInsertTrunkIfMissing)
                          .Execute(purchase.account_id, world_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return UpdateOneRow(connection, StatementId::kUpdateTrunkSlotCountIf,
                        count_after, purchase.account_id, world_id,
                        count_before);
  });
}

Result<IncCountOutcome> IncInventorySlotCounts(
    Connection& connection, const CashPurchaseRow& purchase,
    const uint32_t character_id, const InventorySlotCounts& after) {
  return CommitCountPurchase(connection, purchase, [&] -> Result<bool> {
    if (auto status =
            connection.statement(StatementId::kUpdateInventorySlotCounts)
                .Execute(after.equip, after.consume, after.install, after.etc,
                         character_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return true;
  });
}

Result<IncCountOutcome> IncCharacterSlotCount(Connection& connection,
                                              const CashPurchaseRow& purchase,
                                              const uint8_t count_before,
                                              const uint8_t count_after) {
  return CommitCountPurchase(connection, purchase, [&] {
    return UpdateOneRow(connection, StatementId::kUpdateAccountCharacterSlotsIf,
                        count_after, purchase.account_id, count_before);
  });
}

Result<IncCountOutcome> EnableEquipSlotExt(Connection& connection,
                                           const CashPurchaseRow& purchase,
                                           const uint32_t character_id,
                                           const int64_t expire_after) {
  return CommitCountPurchase(connection, purchase, [&] -> Result<bool> {
    if (auto status = connection.statement(StatementId::kUpdateEquipExtExpire)
                          .Execute(expire_after, character_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return true;
  });
}

Result<bool> UpdateCharacterSlotCount(Connection& connection,
                                      const uint32_t account_id,
                                      const uint8_t count_before,
                                      const uint8_t count_after) {
  return UpdateOneRow(connection, StatementId::kUpdateAccountCharacterSlotsIf,
                      count_after, account_id, count_before);
}

Result<CashMoveOutcome> MoveLockerToCharacter(Connection& connection,
                                              const uint32_t account_id,
                                              const int64_t cash_item_sn,
                                              const CharacterRows& rows) {
  CashMoveOutcome outcome = CashMoveOutcome::kMoved;
  auto result = connection.Transaction([&] -> Status {
    Statement& remove =
        connection.statement(StatementId::kDeleteCashLockerItem);
    if (auto status = remove.Execute(cash_item_sn, account_id); !status) {
      return status;
    }
    if (remove.affected_rows() != 1) {
      auto has =
          CharacterHasCashItem(connection, rows.character.id, cash_item_sn);
      if (!has) {
        return std::unexpected(std::move(has.error()));
      }
      outcome =
          *has ? CashMoveOutcome::kAlreadyMoved : CashMoveOutcome::kMissing;
      return std::unexpected(CashRollback());
    }
    auto saved = SaveCharacter(connection, rows);
    if (!saved) {
      return std::unexpected(std::move(saved.error()));
    }
    if (!*saved) {
      outcome = CashMoveOutcome::kMissing;
      return std::unexpected(CashRollback());
    }
    return {};
  });
  if (!result && !IsCashRollback(result.error())) {
    return std::unexpected(std::move(result.error()));
  }
  return outcome;
}

Result<CashMoveOutcome> MoveCharacterToLocker(Connection& connection,
                                              const CashLockerRow& locker_row,
                                              const CharacterRows& rows) {
  CashMoveOutcome outcome = CashMoveOutcome::kMoved;
  auto result = connection.Transaction([&] -> Status {
    if (auto inserted = InsertLockerRow(connection, locker_row); !inserted) {
      if (inserted.error().IsDuplicateKey()) {
        outcome = CashMoveOutcome::kAlreadyMoved;
        return std::unexpected(CashRollback());
      }
      return inserted;
    }
    auto saved = SaveCharacter(connection, rows);
    if (!saved) {
      return std::unexpected(std::move(saved.error()));
    }
    if (!*saved) {
      outcome = CashMoveOutcome::kMissing;
      return std::unexpected(CashRollback());
    }
    return {};
  });
  if (!result && !IsCashRollback(result.error())) {
    return std::unexpected(std::move(result.error()));
  }
  return outcome;
}

Result<std::optional<CharacterAccount>> FindCharacterAccountByName(
    Connection& connection, const std::string_view name) {
  return QueryOne<CharacterAccount>(
      connection, StatementId::kSelectCharacterAccountByName, name);
}

}  // namespace lonems::db

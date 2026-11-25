#ifndef LONEMS_DB_CASH_SHOP_REPOSITORY_H_
#define LONEMS_DB_CASH_SHOP_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "db/account_repository.h"
#include "db/cash_shop_rows.h"
#include "db/character_repository.h"
#include "db/connection.h"

namespace lonems::db {

// Writes unsaved, applies the pending cash_charges, then loads the rest
[[nodiscard]] Result<CashShopAccountRows> LoadCashShopAccount(
    Connection& connection, uint32_t account_id, uint8_t world_id,
    std::span<const CashCharge> unsaved, int64_t now);

[[nodiscard]] Result<CashBalanceSnapshot> RefreshAccountCash(
    Connection& connection, uint32_t account_id,
    std::span<const CashCharge> sealed, int64_t now);

[[nodiscard]] Result<CashBalance> ApplyCashCharges(Connection& connection,
                                                   uint32_t account_id,
                                                   int64_t now);

// Inserts the charge once, whatever the retries
[[nodiscard]] Status InsertCashCharge(Connection& connection,
                                      const CashCharge& charge, int64_t now);

// Inside a transaction: inserts the charges, then applies every pending one
[[nodiscard]] Status ApplyCashChargesInTransaction(
    Connection& connection, uint32_t account_id,
    std::span<const CashCharge> charges, int64_t now);

// One transaction: the charge and every pending one are applied
[[nodiscard]] Result<CashBalance> ChargeCash(Connection& connection,
                                             const CashCharge& charge,
                                             int64_t now);

// One transaction: the purchase log, the compare-and-set debit and the row
[[nodiscard]] Result<BuyCashItemOutcome> BuyCashItem(
    Connection& connection, const CashPurchaseRow& purchase,
    const CashLockerRow& locker_row, size_t locker_max);

// One transaction: the purchase log, the debit and the conditional count
[[nodiscard]] Result<IncCountOutcome> IncTrunkCount(
    Connection& connection, const CashPurchaseRow& purchase, uint8_t world_id,
    uint8_t count_before, uint8_t count_after);

// Unguarded: memory owns these, so an unsaved coupon must not refuse a purchase
[[nodiscard]] Result<IncCountOutcome> IncInventorySlotCounts(
    Connection& connection, const CashPurchaseRow& purchase,
    uint32_t character_id, const InventorySlotCounts& after);

[[nodiscard]] Result<IncCountOutcome> IncCharacterSlotCount(
    Connection& connection, const CashPurchaseRow& purchase,
    uint8_t count_before, uint8_t count_after);

[[nodiscard]] Result<IncCountOutcome> EnableEquipSlotExt(
    Connection& connection, const CashPurchaseRow& purchase,
    uint32_t character_id, int64_t expire_after);

// Raises accounts.character_slots from count_before, false if it moved
[[nodiscard]] Result<bool> UpdateCharacterSlotCount(Connection& connection,
                                                    uint32_t account_id,
                                                    uint8_t count_before,
                                                    uint8_t count_after);

// One transaction: deletes the locker row and saves the character with it
[[nodiscard]] Result<CashMoveOutcome> MoveLockerToCharacter(
    Connection& connection, uint32_t account_id, int64_t cash_item_sn,
    const CharacterRows& rows);

// One transaction: inserts the locker row and saves the character without it
[[nodiscard]] Result<CashMoveOutcome> MoveCharacterToLocker(
    Connection& connection, const CashLockerRow& locker_row,
    const CharacterRows& rows);

// adding a held favorite or removing a missing one writes nothing to database
[[nodiscard]] Status SetCashShopFavorite(Connection& connection,
                                         uint32_t account_id, uint8_t world_id,
                                         int32_t commodity_sn, bool favorite,
                                         int64_t now);

// the stored cart is replaced by these SNs in order
[[nodiscard]] Status SaveCashShopCart(Connection& connection,
                                      uint32_t account_id, uint8_t world_id,
                                      std::span<const int32_t> commodity_sns);

[[nodiscard]] Status SetCashShopLike(Connection& connection,
                                     uint32_t account_id, int32_t commodity_sn,
                                     bool liked);

// Every liked SN with how many accounts like it, sorted by SN
[[nodiscard]] Result<std::vector<CashShopLikeCount>> LoadCashShopLikeCounts(
    Connection& connection);

[[nodiscard]] Result<std::optional<CharacterAccount>>
FindCharacterAccountByName(Connection& connection, std::string_view name);

}  // namespace lonems::db

#endif  // LONEMS_DB_CASH_SHOP_REPOSITORY_H_

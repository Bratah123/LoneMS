#ifndef LONEMS_DB_CASH_SHOP_REPOSITORY_H_
#define LONEMS_DB_CASH_SHOP_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "db/account_repository.h"
#include "db/character_repository.h"
#include "db/connection.h"

namespace lonems::db {

// GW_CashItemInfo sBuyCharacterID char[13]
inline constexpr size_t kBuyCharacterNameLength = 13;
// The encoded GW_ItemSlotBase a locker row keeps, cash_locker_items.item_slot
inline constexpr size_t kCashLockerItemSlotLength = 512;
inline constexpr size_t kCashChargeSourceLength = 32;

struct CashLockerRow {
  int64_t cash_item_sn = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  uint32_t character_id = 0;
  int32_t item_id = 0;
  int32_t commodity_sn = 0;
  FixedString<kBuyCharacterNameLength> buy_character_name;
  int32_t payback_rate = 0;
  int32_t discount_rate = 0;
  int32_t order_no = 0;
  int32_t product_no = 0;
  uint8_t refundable = 0;
  uint8_t source_flag = 0;
  int64_t purchase_sn = 0;
  FixedBytes<kCashLockerItemSlotLength> item_slot;

  LONEMS_COLUMNS(cash_item_sn, account_id, world_id, character_id, item_id,
                 commodity_sn, buy_character_name, payback_rate, discount_rate,
                 order_no, product_no, refundable, source_flag, purchase_sn,
                 item_slot)
};

struct CashPurchaseRow {
  int64_t purchase_sn = 0;
  uint32_t account_id = 0;
  uint32_t character_id = 0;
  uint32_t gift_to_account = 0;
  int32_t commodity_sn = 0;
  CashCurrency currency = CashCurrency::kNxCredit;
  int32_t price = 0;
  int32_t balance_before = 0;
  int64_t created_at = 0;
};

struct CashShopAccountRows {
  CashBalance balance;
  uint8_t trunk_slot_count = 0;
  uint8_t character_slots = 0;
  int32_t buy_char_count = 0;
  uint32_t character_count = 0;
  uint8_t max_character_level = 0;
  std::vector<CashLockerRow> locker;
  std::vector<int32_t> favorites;
  std::vector<int32_t> cart;
  std::vector<int32_t> likes;
};

struct CashShopLikeCount {
  int32_t commodity_sn = 0;
  uint32_t count = 0;
};

// Writes unsaved, applies the pending cash_charges, then loads the rest
[[nodiscard]] Result<CashShopAccountRows> LoadCashShopAccount(
    Connection& connection, uint32_t account_id, uint8_t world_id,
    std::span<const CashCharge> unsaved, int64_t now);

struct CashBalanceSnapshot {
  CashBalance balance;
  std::vector<CashCharge> applied;
};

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

enum class BuyCashItemOutcome : uint8_t {
  kCommitted,
  // purchase_sn was written by an earlier attempt that committed
  kAlreadyCommitted,
  // The balance is no longer balance_before, nothing was written
  kBalanceChanged,
  kLockerFull,
};

// One transaction: the purchase log, the compare-and-set debit and the row
[[nodiscard]] Result<BuyCashItemOutcome> BuyCashItem(
    Connection& connection, const CashPurchaseRow& purchase,
    const CashLockerRow& locker_row, size_t locker_max);

enum class IncCountOutcome : uint8_t {
  kCommitted,
  // purchase_sn was written by an earlier attempt that committed
  kAlreadyCommitted,
  // The balance is no longer balance_before, nothing was written
  kBalanceChanged,
  // The count is no longer its before value, nothing was written
  kCountChanged,
};

// One transaction: the purchase log, the debit and the conditional count
[[nodiscard]] Result<IncCountOutcome> IncTrunkCount(
    Connection& connection, const CashPurchaseRow& purchase, uint8_t world_id,
    uint8_t count_before, uint8_t count_after);

// The four tabs a slot purchase can grow, in characters column order
struct InventorySlotCounts {
  uint8_t equip = 0;
  uint8_t consume = 0;
  uint8_t install = 0;
  uint8_t etc = 0;
};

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

enum class CashMoveOutcome : uint8_t {
  kMoved,
  // An earlier attempt committed the same move
  kAlreadyMoved,
  // The item is not where the move expects it, nothing was written
  kMissing,
};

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

struct CharacterAccount {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;

  LONEMS_COLUMNS(character_id, account_id, world_id)
};

[[nodiscard]] Result<std::optional<CharacterAccount>>
FindCharacterAccountByName(Connection& connection, std::string_view name);

}  // namespace lonems::db

#endif  // LONEMS_DB_CASH_SHOP_REPOSITORY_H_

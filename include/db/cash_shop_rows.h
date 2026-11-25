#ifndef LONEMS_DB_CASH_SHOP_ROWS_H_
#define LONEMS_DB_CASH_SHOP_ROWS_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "db/account_rows.h"
#include "util/fixed_string.h"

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

struct CashBalanceSnapshot {
  CashBalance balance;
  std::vector<CashCharge> applied;
};

enum class BuyCashItemOutcome : uint8_t {
  kCommitted,
  // purchase_sn was written by an earlier attempt that committed
  kAlreadyCommitted,
  // The balance is no longer balance_before, nothing was written
  kBalanceChanged,
  kLockerFull,
};

enum class IncCountOutcome : uint8_t {
  kCommitted,
  // purchase_sn was written by an earlier attempt that committed
  kAlreadyCommitted,
  // The balance is no longer balance_before, nothing was written
  kBalanceChanged,
  // The count is no longer its before value, nothing was written
  kCountChanged,
};

// The four tabs a slot purchase can grow, in characters column order
struct InventorySlotCounts {
  uint8_t equip = 0;
  uint8_t consume = 0;
  uint8_t install = 0;
  uint8_t etc = 0;
};

enum class CashMoveOutcome : uint8_t {
  kMoved,
  // An earlier attempt committed the same move
  kAlreadyMoved,
  // The item is not where the move expects it, nothing was written
  kMissing,
};

struct CharacterAccount {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;

  LONEMS_COLUMNS(character_id, account_id, world_id)
};

}  // namespace lonems::db

#endif  // LONEMS_DB_CASH_SHOP_ROWS_H_

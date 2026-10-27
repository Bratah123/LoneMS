#ifndef LONEMS_GAME_CASH_SHOP_CASH_SHOP_H_
#define LONEMS_GAME_CASH_SHOP_CASH_SHOP_H_

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "db/account_repository.h"
#include "db/cash_shop_repository.h"
#include "game/item/item_slot.h"
#include "net/packet.h"

namespace lonems::game::cash_shop {

using db::CashBalance;
using db::CashCurrency;

// CS_COMMODITY Gender +72, the values Etc/Commodity.img holds
enum class CommodityGender : uint8_t {
  kMale = 0,
  kFemale = 1,
  kBoth = 2,
};

[[nodiscard]] constexpr uint8_t CurrencyBit(const CashCurrency currency) {
  return static_cast<uint8_t>(currency);
}

// Which balances may pay for a commodity that names none
inline constexpr uint8_t kDefaultCurrencies =
    CurrencyBit(CashCurrency::kNxCredit) |
    CurrencyBit(CashCurrency::kMaplePoint) |
    CurrencyBit(CashCurrency::kNxPrepaid);

// CS_COMMODITY ctor sub_5E42E0 leaves Class at -1, the value never sent
inline constexpr int8_t kNoCommodityClass = -1;

// Most locker rows one account keeps per world
inline constexpr size_t kCashLockerSlotMax = 200;

using db::kBuyCharacterNameLength;

// CCashShop::NoticeFailReason 0x5DD720 reasons, named from their text
enum class CashItemFailReason : uint8_t {
  // StringPool 724 "You don't have enough cash."
  kNotEnoughCash = 3,
  // StringPool 5383 "This item has a gender restriction."
  kGenderRestricted = 8,
  // StringPool 12910 "You have too many Cash Items."
  kTooManyCashItems = 10,
  // StringPool 12794 "Please check if your inventory is full or not."
  kInventoryFull = 25,
  // StringPool 8249 "That item is not being sold."
  kNotOnSale = 79,
  // StringPool 10872 "Unable to complete purchase."
  kUnableToPurchase = 99,
  // StringPool 12823 "That item cannot be moved."
  kCannotMove = 112,
  // StringPool 10478 "This item has changed."
  kItemChanged = 119,
};

struct Commodity {
  int32_t sn = 0;
  int32_t item_id = 0;
  uint16_t count = 1;
  int32_t price = 0;
  // Days, 0 is permanent
  uint16_t period = 0;
  uint8_t priority = 0;
  uint8_t bonus = 0;
  CommodityGender gender = CommodityGender::kBoth;
  bool on_sale = false;
  int8_t commodity_class = kNoCommodityClass;
  uint16_t req_pop = 0;
  uint16_t req_level = 0;
  uint16_t pb_cash = 0;
  uint16_t pb_point = 0;
  uint16_t pb_gift = 0;
  bool refundable = false;
  uint8_t currencies = kDefaultCurrencies;
  // Unix millis, 0 leaves that side open
  int64_t sell_start = 0;
  int64_t sell_end = 0;
  // Line in the catalog file, for errors
  int32_t line = 0;

  [[nodiscard]] bool Accepts(CashCurrency currency) const;
  [[nodiscard]] bool InSellWindow(int64_t now) const;
  [[nodiscard]] bool FitsGender(uint8_t character_gender) const;

  // CS_COMMODITY::DecodeModified 0x5E4EE0: u64 flag, then the flagged fields
  void EncodeModified(net::OutPacket& packet) const;
};

// The catalog, immutable once built and shared by every reader
class CashShopInfo {
 public:
  CashShopInfo() = default;
  explicit CashShopInfo(std::vector<Commodity> commodities);

  [[nodiscard]] const Commodity* Find(int32_t sn) const;
  [[nodiscard]] std::span<const Commodity> commodities() const {
    return commodities_;
  }
  [[nodiscard]] size_t on_sale_count() const { return on_sale_count_; }
  // LoadData's modified list: u16 count, then each on-sale SN and its fields
  [[nodiscard]] std::span<const uint8_t> modified_commodities() const {
    return modified_commodities_;
  }

 private:
  std::vector<Commodity> commodities_;
  size_t on_sale_count_ = 0;
  std::vector<uint8_t> modified_commodities_;
};

// GW_CashItemInfo::Decode 0x6B54A0, 97 bytes
struct CashItemInfo {
  int64_t sn = 0;
  uint32_t account_id = 0;
  uint32_t character_id = 0;
  int32_t item_id = 0;
  int32_t commodity_sn = 0;
  int16_t number = 0;
  std::string buy_character_name;
  // Unix millis, 0 is permanent
  int64_t date_expire = 0;
  int32_t payback_rate = 0;
  int32_t discount_rate = 0;
  int32_t order_no = 0;
  int32_t product_no = 0;
  uint8_t refundable = 0;
  uint8_t source_flag = 0;
  item::CashItemOption option;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// One locker row: the item and the purchase facts GW_CashItemInfo shows
struct CashLockerItem {
  int64_t cash_item_sn = 0;
  uint32_t account_id = 0;
  uint32_t character_id = 0;
  int32_t commodity_sn = 0;
  std::string buy_character_name;
  int32_t payback_rate = 0;
  int32_t discount_rate = 0;
  int32_t order_no = 0;
  int32_t product_no = 0;
  uint8_t refundable = 0;
  uint8_t source_flag = 0;
  int64_t purchase_sn = 0;
  item::ItemSlot item;

  // Item id, count, expiry and option are read from the item itself
  [[nodiscard]] CashItemInfo MakeCashItemInfo() const;

  // The item is kept as its GW_ItemSlotBase bytes. Fails when too large
  [[nodiscard]] std::optional<db::CashLockerRow> ToRow(uint8_t world_id) const;
  [[nodiscard]] static std::optional<CashLockerItem> FromRow(
      const db::CashLockerRow& row);
};

struct BuyCheck {
  const Commodity* commodity = nullptr;
  uint8_t character_gender = 0;
  int32_t character_level = 0;
  int32_t character_pop = 0;
  CashCurrency currency = CashCurrency::kNxCredit;
  CashBalance balance;
  size_t locker_size = 0;
  int64_t now = 0;
};

// Pure: every refusal a purchase can get before the database
[[nodiscard]] std::expected<void, CashItemFailReason> CheckBuy(
    const BuyCheck& check);

// The locker row a purchase writes: the item gets cash_item_sn as its own
[[nodiscard]] CashLockerItem MakePurchasedItem(
    const Commodity& commodity, item::ItemSlot item, int64_t cash_item_sn,
    int64_t purchase_sn, uint32_t account_id, uint32_t character_id);

// An inventory item may go back to the locker: from the shop, not expired
[[nodiscard]] bool IsMovableToLocker(const item::ItemSlot& item, int64_t now);

[[nodiscard]] item::ItemSlotBase& MutableBase(item::ItemSlot& item);

}  // namespace lonems::game::cash_shop

#endif  // LONEMS_GAME_CASH_SHOP_CASH_SHOP_H_

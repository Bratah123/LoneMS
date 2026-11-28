#ifndef LONEMS_GAME_CASH_SHOP_CASH_SHOP_H_
#define LONEMS_GAME_CASH_SHOP_CASH_SHOP_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/account_rows.h"
#include "db/cash_shop_rows.h"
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
  return std::to_underlying(currency);
}

// Which balances may pay for a commodity that names none
inline constexpr uint8_t kDefaultCurrencies =
    CurrencyBit(CashCurrency::kNxCredit) |
    CurrencyBit(CashCurrency::kMaplePoint) |
    CurrencyBit(CashCurrency::kNxPrepaid);

// CS_COMMODITY::Clear 0x5E42E0 leaves Class at -1, the value never sent
inline constexpr int8_t kNoCommodityClass = -1;

// Most locker rows one account keeps per world
inline constexpr size_t kCashLockerSlotMax = 200;

using db::kBuyCharacterNameLength;

// CCashShop::NoticeFailReason 0x5DD720 reasons, named from their text
enum class CashItemFailReason : uint8_t {
  kUnknown = 0,
  kTimeout = 1,
  kCashDaemonDbError = 2,
  // StringPool 724 "You don't have enough cash."
  kNotEnoughCash = 3,
  kGiftUnderAge = 4,
  kGiftLimitOver = 5,
  kGiftSameAccount = 6,
  kGiftUnknownRecipient = 7,
  // StringPool 5383 "This item has a gender restriction."
  kGenderRestricted = 8,
  kGiftRecipientLockerFull = 9,
  // StringPool 12910 "You have too many Cash Items."
  kTooManyCashItems = 10,
  kGiftStoredProcFailed = 11,
  // StringPool 739 "Please check and see if the coupon number is right."
  kInvalidCouponNumber = 14,
  kTooManyInvalidCouponNumbers = 15,
  kExpiredCoupon = 16,
  kUsedCoupon = 17,
  kCouponForCafeOnly = 18,
  kCouponForCafeOnlyUsed = 19,
  kCouponForCafeOnlyExpired = 20,
  kNxCoupon = 21,
  kCouponGenderMismatch = 22,
  kGiftNormalItem = 23,
  kGiftMaplePoint = 24,
  // StringPool 12794 "Please check if your inventory is full or not."
  kInventoryFull = 25,
  kForPremiumUserOnly = 26,
  kBuyCoupleStoredProcFailed = 27,
  kBuyFriendshipStoredProcFailed = 28,
  kNotAvailableTime = 29,
  kNoStock = 30,
  kPurchaseLimitOver = 31,
  kNoRemainMeso = 32,
  kBetaShopUnavailable = 34,
  kIncorrectPic = 35,
  kIncorrectSecondPassword = 38,
  kForNoPurchaseExpUsersOnly = 39,
  kAlreadyApplied = 40,
  kCouponDailyLimit = 45,
  kCouponAccountLimit = 48,
  kCouponSystemUnavailable = 50,
  kNewAccountRestricted = 51,
  kInsufficientGiftTokens = 52,
  kGiftUnavailable = 53,
  kGiftFirstChargeTooRecent = 54,
  kGiftAccountRestricted = 55,
  kGiftItemRestricted = 56,
  kGiftCountExceeded = 57,
  kGiftItemUnavailable = 58,
  kTransferLevelTooLow = 59,
  kTransferSameWorld = 60,
  kTransferNewWorld = 61,
  kTransferSourceWorldRestricted = 62,
  kTransferNoCharacterSlots = 63,
  kFreeTrialUnavailable = 68,
  kCannotUseMaplePoints = 69,
  kTryAgain = 70,
  kItemOfTheDayUnavailable = 71,
  kTooYoungToBuy = 72,
  kGiftTooYoungToReceive = 73,
  kDailyPurchaseLimit = 74,
  kNxRestricted = 75,
  // StringPool 8249 "That item is not being sold."
  kNotOnSale = 79,
  kCashSlotFull = 86,
  kMonthlyPurchaseLimit = 90,
  kNxOnlyItem = 91,
  // StringPool 10872 "Unable to complete purchase."
  kUnableToPurchase = 99,
  kNotEnoughRewardPoints = 100,
  kRefundUnavailable = 102,
  kRefundExpired = 103,
  kNoRefundItem = 104,
  kNoRefundPackage = 105,
  kPurchaseItemLimitOver = 106,
  kOtpStateError = 107,
  kWrongOtp = 108,
  kOtpCountOver = 109,
  kOtpReissuing = 110,
  kOtpNotIssued = 111,
  // StringPool 12823 "That item cannot be moved."
  kCannotMove = 112,
  kCannotMoveItem = 113,
  kCannotChangeName = 114,
  // StringPool 10478 "This item has changed."
  kItemChanged = 119,
  kCannotUseMeso = 120,
  kPurchaseLevelTooHigh = 121,
  kTransferLevelTooHigh = 122,
  kSoldOut = 125,
  kPurchaseLevelTooLow = 126,
  kMesoPurchaseLevelTooLow = 127,
  kMaximumSlots = 129,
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
  // The sub tab idx that lists the item, set by CashShopInfo
  int32_t window_category = 0;

  [[nodiscard]] bool Accepts(CashCurrency currency) const;
  [[nodiscard]] bool InSellWindow(int64_t now) const;
  [[nodiscard]] bool FitsGender(uint8_t character_gender) const;

  // CS_COMMODITY::DecodeModified 0x5E4EE0: u64 flag, then the flagged fields
  void EncodeModified(net::OutPacket& packet) const;
};

// CashCategory::GetLevel 0x644DE0: a multiple of this is a top node
inline constexpr int32_t kCategoryIdxPerTop = 10000;
inline constexpr int32_t kFirstTopCategoryIdx = 1010000;
inline constexpr int32_t kLastTopCategoryIdx = 1990000;
// CCashShopLeftMenu::OnRowClicked 0x6512C0 opens a top node as idx + 100
inline constexpr int32_t kCategoryIdxPerSub = 100;
inline constexpr size_t kMaxCashShopTabSubs = 99;
// CCashShopLeftMenu::Draw 0x6486E0 stamps its star on row 0, where this node is
inline constexpr int32_t kFavoritesCategoryIdx = 2000000;
inline constexpr std::string_view kFavoritesCategoryName = "Favorites";
// CCashShop::SendOpenCategoryRequest 0x5C8670 sends it for the Home button
inline constexpr int32_t kHomeCategoryIdx = 4000000;
// CashShopCategory::Decode 0x8BBDB0 lists fit in one u8 count
inline constexpr size_t kMaxCashShopListEntries = 255;

// A window tree node CashShopCategory::Decode 0x8BBDB0 reads
struct CashShopCategory {
  int32_t idx = 0;
  std::string name;

  void Encode(net::OutPacket& packet) const;
};

// A sub tab and the SNs it lists, in file order
struct CashShopSubTab {
  std::string name;
  std::vector<int32_t> sns;
};

// A top tab of the left menu
struct CashShopTab {
  int32_t idx = 0;
  std::string name;
  std::vector<CashShopSubTab> subs;
};

// CCashShop::SendRandomBoxInfoRequest 0x5BEF70 per 5533 item, unanswered
[[nodiscard]] bool IsWindowListable(const Commodity& commodity);

// The Home lists, each sent as one LP 1130 type
enum class CashShopHomeList : uint8_t {
  kBanner,
  kTopSellers,
  kSpecialItems,
  kFeaturedItems,
  kSpecialSale,
};
inline constexpr size_t kCashShopHomeListCount = 5;

struct CashShopWindow {
  std::vector<CashShopTab> tabs;
  std::array<std::vector<int32_t>, kCashShopHomeListCount> home_lists;
};

// The catalog, immutable once built and shared by every reader
class CashShopInfo {
 public:
  CashShopInfo() = default;
  explicit CashShopInfo(std::vector<Commodity> commodities,
                        CashShopWindow window = {});

  [[nodiscard]] const Commodity* Find(int32_t sn) const;
  [[nodiscard]] std::span<const Commodity> commodities() const {
    return commodities_;
  }
  [[nodiscard]] size_t on_sale_count() const { return on_sale_count_; }
  // LoadData's modified list: u16 count, then each on-sale SN and its fields
  [[nodiscard]] std::span<const uint8_t> modified_commodities() const {
    return modified_commodities_;
  }
  // Tabs with items, subs numbered so idx + 100 always lists, then Favorites
  [[nodiscard]] std::span<const CashShopCategory> categories() const {
    return categories_;
  }
  [[nodiscard]] bool HasCategory(int32_t idx) const;
  // Indexes into commodities() of the items a sub tab lists
  [[nodiscard]] std::span<const uint32_t> GetCategoryItems(int32_t idx) const;
  [[nodiscard]] std::span<const uint32_t> GetHomeList(
      CashShopHomeList list) const {
    return home_lists_[std::to_underlying(list)];
  }

 private:
  struct CategoryItems {
    int32_t idx = 0;
    std::vector<uint32_t> items;
  };

  std::vector<Commodity> commodities_;
  size_t on_sale_count_ = 0;
  std::vector<uint8_t> modified_commodities_;
  std::vector<CashShopCategory> categories_;
  std::vector<CategoryItems> category_items_;
  std::array<std::vector<uint32_t>, kCashShopHomeListCount> home_lists_;
};

// How many accounts like each SN, sorted by SN
class CashShopLikeCounts {
 public:
  void Assign(std::span<const db::CashShopLikeCount> counts);
  [[nodiscard]] uint32_t Get(int32_t sn) const;
  void Add(int32_t sn);
  void Remove(int32_t sn);

 private:
  std::vector<db::CashShopLikeCount> counts_;
};

// The viewer's own marks on a listed item: +1216 favorited, +1220 liked
struct CashShopViewer {
  std::span<const int32_t> favorites;
  std::span<const int32_t> likes;
  const CashShopLikeCounts* like_counts = nullptr;
};

// CashShopItem::Decode 0x8BBE20 reads a listed item in this order
void EncodeCashShopItem(net::OutPacket& packet, const Commodity& commodity,
                        const CashShopViewer& viewer);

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

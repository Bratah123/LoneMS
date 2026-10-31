#ifndef LONEMS_NET_PACKETS_CASH_SHOP_CASH_SHOP_PACKET_H_
#define LONEMS_NET_PACKETS_CASH_SHOP_CASH_SHOP_PACKET_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "db/account_repository.h"
#include "db/cash_shop_repository.h"
#include "game/cash_shop/cash_shop.h"
#include "game/character/character_records.h"
#include "game/item/item_slot.h"
#include "net/packet.h"

namespace lonems::net::packets::cash_shop {

using WishList = std::array<int32_t, game::character::kWishListCount>;

// The CP 821 type byte, CCashShop senders
enum class CashItemRequestType : uint8_t {
  // CCashShop::SendBuyRequest 0x5C9770
  kBuy = 2,
  // sub_5C7E40
  kGift = 3,
  // No sender found. KMST SetWish 5 minus 1 like Buy and Gift, inferred
  kSetWish = 4,
  // sub_5C00A0 by balance, 0x5D5690 by a 911xxxx commodity
  kIncSlotCount = 5,
  // sub_5D6140, the 9116000 commodity
  kIncAllSlotCount = 6,
  // sub_5C04A0 by balance, 0x5D5690 by a 9110xxx commodity
  kIncTrunkCount = 7,
  // sub_5CA580, a 5430xxx commodity
  kIncCharSlotCount = 8,
  // sub_5CAFC0, a 5550xxx commodity
  kEnableEquipSlotExt = 10,
  // sub_5BCDF0
  kMoveLtoS = 14,
  // sub_5BD250
  kMoveStoL = 15,
};

// CCashShop::OnCashItemResult 0x5E3170 codes, KMST CashItemRes_ names
enum class CashItemResultType : uint8_t {
  kLoadLockerDone = 2,
  kLoadWishDone = 7,
  kSetWishDone = 11,
  kSetWishFailed = 12,
  kBuyDone = 13,
  kBuyFailed = 14,
  kUseCouponFailed = 18,
  // sub_5E2E70 moves to the next gift and turns the window back on
  kGiftFailed = 21,
  // sub_5DB920. A count below the client's, or above 96, disconnects it
  kIncSlotCountDone = 22,
  kIncSlotCountFailed = 23,
  // sub_5DBC30: the same check per tab, equal is allowed
  kIncAllSlotCountDone = 24,
  kIncAllSlotCountFailed = 25,
  // sub_5DC040. A count not above the client's, or above 96, disconnects it
  kIncTrunkCountDone = 26,
  // sub_5E1990: u8 reason, and 0, 1 or 2 leave the shop
  kIncTrunkCountFailed = 27,
  // sub_5DC240. A count not above the client's, or above 32, disconnects it
  kIncCharSlotCountDone = 28,
  kIncCharSlotCountFailed = 29,
  // sub_5DC620
  kEnableEquipSlotExtDone = 32,
  kEnableEquipSlotExtFailed = 33,
  kMoveLtoSDone = 34,
  kMoveLtoSFailed = 35,
  kMoveStoLDone = 36,
  kMoveStoLFailed = 37,
};

// CP 827 subtypes, from the CCashShop senders
enum class CashShopActionRequest : uint8_t {
  // CCashShop::SendOpenCategoryRequest 0x5C8670: u32 category idx
  kOpenCategory = 0x65,
  // sub_5BD800 from the exit path sub_5C3670: u32 n, n x u32 cart SN
  kCart = 0x66,
  // sub_5BD610: u8 favorites view open, u32 SN (inferred add and remove)
  kAddFavorite = 0x67,
  kRemoveFavorite = 0x68,
  // sub_5BD580: u32 SN (inferred like and unlike)
  kLike = 0x69,
  kUnlike = 0x6A,
  // sub_5BD6D0: u32 n, n x u32 item id
  kSearch = 0x6B,
  // CCashShop::SendOpenFavoritesRequest 0x5BD900, empty
  kOpenFavorites = 0x6D,
  // sub_5BEF70 for each listed 5533 item: u32 SN, u32 item id
  kRandomBoxInfo = 0x6F,
};

// LP 1130 (sub_6114C0) type byte, each a list the window keeps
enum class CashShopInfoType : uint8_t {
  kCategories = 3,
  // sub_6796D0 switches the main pane to Home on this one
  kBanner = 4,
  kTopSellers = 5,
  kSpecialItems = 6,
  kFeaturedItems = 8,
  // sub_654E80, the RightMenu Special Sale box
  kSpecialSale = 9,
  // CCashShop+21480, sent back by CP 827 kCart on exit
  kCart = 10,
};

// LP 1131 (sub_611950) type byte
enum class CashShopActionResultType : uint8_t {
  kCategoryItems = 11,
  kSearchResult = 13,
  // sub_5B6E20(SN, type == 14) (inferred added and removed)
  kFavoriteAdded = 14,
  kFavoriteRemoved = 16,
  kFavorites = 18,
};

// sub_6114C0 / sub_611950 list mode
enum class CashShopListMode : uint8_t {
  // sub_60F2C0 pops the type's error, the u8 after it is the code
  kFailed = 0,
  // Appends, then hands the whole pending list to sub_5C4300
  kShow = 1,
  // Appends to the pending list at 0x1E1F980 and shows nothing
  kAppend = 2,
};

// sub_60F2C0 codes
enum class CashShopListFailCode : uint8_t {
  // Type 11 pops StringPool 10471, no information for that category
  kNoCategory = 0,
  // Type 13 pops StringPool 10469 "No search results found."
  kNoSearchResults = 3,
};

// sub_611950 type 14 / 16 codes after u8 0
enum class FavoriteFailCode : uint8_t {
  // StringPool 12668 "An unknown error occurred."
  kUnknown = 0,
  // StringPool 10474, at most kMaxCashShopFavorites favorites
  kTooMany = 5,
};

// sub_611950 type 14 / 16 code 5 (StringPool 10474) names this cap
inline constexpr size_t kMaxCashShopFavorites = 50;

// CP 821 Buy after the type byte (CCashShop::SendBuyRequest 0x5C9770)
struct BuyRequest {
  uint8_t pay_is_maple_point = 0;
  uint32_t pay_type = 0;
  uint8_t use_mileage = 0;
  int32_t commodity_sn = 0;
  // CCashShop+504, a price the client shows. Never charged
  uint32_t client_price = 0;
  uint32_t unknown_count = 0;
  uint32_t unknown_1876 = 0;
  uint32_t unknown_1880 = 0;
  uint32_t unknown_last = 0;

  void Decode(InPacket& packet);
};

// CP 821 MoveLtoS after the type byte (sub_5BCDF0)
struct MoveLtoSRequest {
  int64_t cash_item_sn = 0;
  uint8_t tab = 0;
  int16_t position = 0;

  void Decode(InPacket& packet);
};

// CP 821 MoveStoL after the type byte (sub_5BD250)
struct MoveStoLRequest {
  int64_t cash_item_sn = 0;
  uint8_t tab = 0;

  void Decode(InPacket& packet);
};

// CP 821 type 7. The client's fields past commodity_sn are never trusted
struct IncTrunkCountRequest {
  uint8_t pay_is_maple_point = 0;
  uint32_t pay_type = 0;
  uint8_t use_mileage = 0;
  bool by_item = false;
  int32_t commodity_sn = 0;

  void Decode(InPacket& packet);
};

// CP 821 type 5: a tab by balance, or a commodity by item
struct IncSlotCountRequest {
  uint8_t pay_is_maple_point = 0;
  uint32_t pay_type = 0;
  uint8_t use_mileage = 0;
  bool by_item = false;
  int32_t commodity_sn = 0;
  uint8_t inventory_type = 0;

  void Decode(InPacket& packet);
};

// CP 821 types 6, 8 and 10. Their fields past commodity_sn are never trusted
struct CommodityCountRequest {
  uint8_t pay_is_maple_point = 0;
  uint32_t pay_type = 0;
  uint8_t use_mileage = 0;
  int32_t commodity_sn = 0;

  void Decode(InPacket& packet);
};

// LoadLocker_Done 0x5DF380 counters after the items
struct LockerCounts {
  uint16_t trunk_slot_count = 0;
  uint16_t character_slot_count = 0;
  uint16_t buy_character_count = 0;
  uint16_t character_count = 0;
};

// CCashShop::OnQueryCashResult 0x5E2750. Unlocks the request flag
[[nodiscard]] OutPacket QueryCashResult(const db::CashBalance& balance);

[[nodiscard]] OutPacket LoadLockerDone(
    std::span<const game::cash_shop::CashLockerItem> locker,
    const LockerCounts& counts);

[[nodiscard]] OutPacket LoadWishDone(const WishList& wishes);
[[nodiscard]] OutPacket SetWishDone(const WishList& wishes);

[[nodiscard]] OutPacket BuyDone(const game::cash_shop::CashLockerItem& item);

[[nodiscard]] OutPacket IncTrunkCountDone(uint16_t trunk_slot_count);

[[nodiscard]] OutPacket MoveLtoSDone(int16_t position,
                                     const game::item::ItemSlot& item);

[[nodiscard]] OutPacket MoveStoLDone(
    const game::cash_shop::CashLockerItem& item);

// LP 1130 type 3 (sub_5C4140): mode 1, then every tree node
[[nodiscard]] OutPacket CashShopCategories(
    std::span<const game::cash_shop::CashShopCategory> categories);

// LP 1130 item list, at most kMaxCashShopListEntries items
[[nodiscard]] OutPacket CashShopInfoList(
    CashShopInfoType type, CashShopListMode mode,
    const game::cash_shop::CashShopInfo& catalog,
    std::span<const uint32_t> items,
    const game::cash_shop::CashShopViewer& viewer);

// LP 1131 item list, at most kMaxCashShopListEntries items
[[nodiscard]] OutPacket CashShopActionList(
    CashShopActionResultType type, CashShopListMode mode,
    const game::cash_shop::CashShopInfo& catalog,
    std::span<const uint32_t> items,
    const game::cash_shop::CashShopViewer& viewer);

// LP 1131 list type with mode 0: sub_60F2C0 pops the code's message
[[nodiscard]] OutPacket CashShopActionListFailed(CashShopActionResultType type,
                                                 CashShopListFailCode code);

// LP 1131 type 14 / 16: u8 1, u32 SN
[[nodiscard]] OutPacket FavoriteDone(CashShopActionResultType type, int32_t sn);
[[nodiscard]] OutPacket FavoriteFailed(CashShopActionResultType type,
                                       FavoriteFailCode code);

// Any _Failed code: u8 reason (CCashShop::NoticeFailReason 0x5DD720)
[[nodiscard]] OutPacket IncSlotCountDone(uint8_t inventory_type,
                                         uint16_t slot_count);
[[nodiscard]] OutPacket IncAllSlotCountDone(
    const db::InventorySlotCounts& counts);
[[nodiscard]] OutPacket IncCharSlotCountDone(uint16_t character_slot_count);
// add_days 0 makes the slot permanent
[[nodiscard]] OutPacket EnableEquipSlotExtDone(uint16_t slot_index,
                                               uint16_t add_days);
[[nodiscard]] OutPacket CashItemFailed(
    CashItemResultType type, game::cash_shop::CashItemFailReason reason);

}  // namespace lonems::net::packets::cash_shop

#endif  // LONEMS_NET_PACKETS_CASH_SHOP_CASH_SHOP_PACKET_H_

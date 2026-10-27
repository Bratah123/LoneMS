#ifndef LONEMS_NET_PACKETS_CASH_SHOP_CASH_SHOP_PACKET_H_
#define LONEMS_NET_PACKETS_CASH_SHOP_CASH_SHOP_PACKET_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "db/account_repository.h"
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
  // No sender found. KMST SetWish 5 minus 1 like Buy and Gift, inferred
  kSetWish = 4,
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
  kMoveLtoSDone = 34,
  kMoveLtoSFailed = 35,
  kMoveStoLDone = 36,
  kMoveStoLFailed = 37,
};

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

[[nodiscard]] OutPacket MoveLtoSDone(int16_t position,
                                     const game::item::ItemSlot& item);

[[nodiscard]] OutPacket MoveStoLDone(
    const game::cash_shop::CashLockerItem& item);

// Any _Failed code: u8 reason (CCashShop::NoticeFailReason 0x5DD720)
[[nodiscard]] OutPacket CashItemFailed(
    CashItemResultType type, game::cash_shop::CashItemFailReason reason);

}  // namespace lonems::net::packets::cash_shop

#endif  // LONEMS_NET_PACKETS_CASH_SHOP_CASH_SHOP_PACKET_H_

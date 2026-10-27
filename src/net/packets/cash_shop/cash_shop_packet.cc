#include "net/packets/cash_shop/cash_shop_packet.h"

#include <cstdint>
#include <span>

#include "db/account_repository.h"
#include "game/cash_shop/cash_shop.h"
#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::cash_shop {

namespace {

// LoadLocker_Done 0x5DF380 u8 0 skips the over-limit count (StringPool 10871)
constexpr uint8_t kLockerNotOverLimit = 0;
// Buy_Done 0x5DB350 u32 0 skips the 8-byte time after the item
constexpr uint32_t kNoBuyDoneTime = 0;
// Buy_Done u8 0 skips the u32 total spent (StringPool 10479)
constexpr uint8_t kNoBuyDoneTotalSpent = 0;
// MoveLtoS_Done 0x5DA0A0 u8 nonzero clears CCashShop+28, the request flag
constexpr uint8_t kClearCashShopRequestSent = 1;
// MoveLtoS_Done u32 count of locker SNs that turn non-refundable
constexpr uint32_t kNoNonRefundableSns = 0;

OutPacket CashItemResult(const CashItemResultType type) {
  OutPacket packet(opcode::Server::kCashShopCashItemResult);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

void EncodeWishes(OutPacket& packet, const WishList& wishes) {
  for (const int32_t sn : wishes) {
    packet.Encode4(static_cast<uint32_t>(sn));
  }
}

}  // namespace

void BuyRequest::Decode(InPacket& packet) {
  pay_is_maple_point = packet.Decode1();
  pay_type = packet.Decode4();
  use_mileage = packet.Decode1();
  commodity_sn = static_cast<int32_t>(packet.Decode4());
  client_price = packet.Decode4();
  unknown_count = packet.Decode4();
  unknown_1876 = packet.Decode4();
  unknown_1880 = packet.Decode4();
  unknown_last = packet.Decode4();
}

void MoveLtoSRequest::Decode(InPacket& packet) {
  cash_item_sn = static_cast<int64_t>(packet.Decode8());
  tab = packet.Decode1();
  position = static_cast<int16_t>(packet.Decode2());
}

void MoveStoLRequest::Decode(InPacket& packet) {
  cash_item_sn = static_cast<int64_t>(packet.Decode8());
  tab = packet.Decode1();
}

OutPacket QueryCashResult(const db::CashBalance& balance) {
  OutPacket packet(opcode::Server::kCashShopQueryCashResult);
  packet.Encode4(static_cast<uint32_t>(balance.nx_credit));
  packet.Encode4(static_cast<uint32_t>(balance.maple_point));
  packet.Encode4(static_cast<uint32_t>(balance.reward_point));
  packet.Encode4(static_cast<uint32_t>(balance.nx_prepaid));
  return packet;
}

OutPacket LoadLockerDone(
    const std::span<const game::cash_shop::CashLockerItem> locker,
    const LockerCounts& counts) {
  OutPacket packet = CashItemResult(CashItemResultType::kLoadLockerDone);
  packet.Encode1(kLockerNotOverLimit);
  packet.Encode2(static_cast<uint16_t>(locker.size()));
  for (const game::cash_shop::CashLockerItem& item : locker) {
    item.MakeCashItemInfo().Encode(packet);
  }
  packet.Encode4(static_cast<uint32_t>(locker.size()));
  for (const game::cash_shop::CashLockerItem& item : locker) {
    game::item::Encode(packet, item.item);
  }
  packet.Encode2(counts.trunk_slot_count);
  packet.Encode2(counts.character_slot_count);
  packet.Encode2(counts.buy_character_count);
  packet.Encode2(counts.character_count);
  return packet;
}

OutPacket LoadWishDone(const WishList& wishes) {
  OutPacket packet = CashItemResult(CashItemResultType::kLoadWishDone);
  EncodeWishes(packet, wishes);
  return packet;
}

OutPacket SetWishDone(const WishList& wishes) {
  OutPacket packet = CashItemResult(CashItemResultType::kSetWishDone);
  EncodeWishes(packet, wishes);
  return packet;
}

OutPacket BuyDone(const game::cash_shop::CashLockerItem& item) {
  OutPacket packet = CashItemResult(CashItemResultType::kBuyDone);
  item.MakeCashItemInfo().Encode(packet);
  packet.Encode4(kNoBuyDoneTime);
  packet.Encode1(kNoBuyDoneTotalSpent);
  return packet;
}

OutPacket MoveLtoSDone(const int16_t position,
                       const game::item::ItemSlot& item) {
  OutPacket packet = CashItemResult(CashItemResultType::kMoveLtoSDone);
  packet.Encode1(kClearCashShopRequestSent);
  packet.Encode2(static_cast<uint16_t>(position));
  game::item::Encode(packet, item);
  packet.Encode4(kNoNonRefundableSns);
  return packet;
}

OutPacket MoveStoLDone(const game::cash_shop::CashLockerItem& item) {
  OutPacket packet = CashItemResult(CashItemResultType::kMoveStoLDone);
  item.MakeCashItemInfo().Encode(packet);
  return packet;
}

OutPacket CashItemFailed(const CashItemResultType type,
                         const game::cash_shop::CashItemFailReason reason) {
  OutPacket packet = CashItemResult(type);
  packet.Encode1(static_cast<uint8_t>(reason));
  return packet;
}

}  // namespace lonems::net::packets::cash_shop

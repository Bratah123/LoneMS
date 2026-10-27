#include "game/cash_shop/cash_shop.h"

#include <algorithm>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "db/cash_shop_repository.h"
#include "game/item/item_slot.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::game::cash_shop {

namespace {

// CS_COMMODITY::DecodeModified 0x5E4EE0 low dword flags, each the KMST name
constexpr uint64_t kFlagItemId = 0x1;
constexpr uint64_t kFlagCount = 0x2;
constexpr uint64_t kFlagPrice = 0x4;
constexpr uint64_t kFlagBonus = 0x8;
constexpr uint64_t kFlagPriority = 0x10;
constexpr uint64_t kFlagPeriod = 0x20;
constexpr uint64_t kFlagGender = 0x200;
constexpr uint64_t kFlagOnSale = 0x400;
constexpr uint64_t kFlagClass = 0x800;
constexpr uint64_t kFlagPbCash = 0x2000;
constexpr uint64_t kFlagPbPoint = 0x4000;
constexpr uint64_t kFlagPbGift = 0x8000;
constexpr uint64_t kFlagReqPop = 0x20000;
constexpr uint64_t kFlagReqLevel = 0x40000;
constexpr uint64_t kFlagRefundable = 0x200000;

// CCashShop::BuildCommodityList 0x5E4870 lists only bOnSale (+76) != 0
constexpr uint8_t kOnSale = 1;

// IsTimeLimitedItem 0x5E7FA0: dateExpire below 2079-01-01 is time limited
constexpr int64_t kPermanentFileTime = 150842304000000000;

uint64_t ModifiedFlags(const Commodity& commodity) {
  uint64_t flags =
      kFlagItemId | kFlagCount | kFlagPrice | kFlagGender | kFlagOnSale;
  const auto set = [&flags](const bool present, const uint64_t flag) {
    if (present) {
      flags |= flag;
    }
  };
  set(commodity.priority != 0, kFlagPriority);
  set(commodity.bonus != 0, kFlagBonus);
  set(commodity.period != 0, kFlagPeriod);
  set(commodity.req_pop != 0, kFlagReqPop);
  set(commodity.req_level != 0, kFlagReqLevel);
  set(commodity.commodity_class != kNoCommodityClass, kFlagClass);
  set(commodity.pb_cash != 0, kFlagPbCash);
  set(commodity.pb_point != 0, kFlagPbPoint);
  set(commodity.pb_gift != 0, kFlagPbGift);
  set(commodity.refundable, kFlagRefundable);
  return flags;
}

}  // namespace

bool Commodity::Accepts(const CashCurrency currency) const {
  return currency != CashCurrency::kRewardPoint &&
         (currencies & CurrencyBit(currency)) != 0;
}

bool Commodity::InSellWindow(const int64_t now) const {
  return (sell_start == 0 || now >= sell_start) &&
         (sell_end == 0 || now < sell_end);
}

bool Commodity::FitsGender(const uint8_t character_gender) const {
  return gender == CommodityGender::kBoth ||
         static_cast<uint8_t>(gender) == character_gender;
}

void Commodity::EncodeModified(net::OutPacket& packet) const {
  const uint64_t flags = ModifiedFlags(*this);
  packet.Encode8(flags);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode2(count);
  if ((flags & kFlagPriority) != 0) {
    packet.Encode1(priority);
  }
  packet.Encode4(static_cast<uint32_t>(price));
  if ((flags & kFlagBonus) != 0) {
    packet.Encode1(bonus);
  }
  if ((flags & kFlagPeriod) != 0) {
    packet.Encode2(period);
  }
  if ((flags & kFlagReqPop) != 0) {
    packet.Encode2(req_pop);
  }
  if ((flags & kFlagReqLevel) != 0) {
    packet.Encode2(req_level);
  }
  packet.Encode1(static_cast<uint8_t>(gender));
  packet.Encode1(kOnSale);
  if ((flags & kFlagClass) != 0) {
    packet.Encode1(static_cast<uint8_t>(commodity_class));
  }
  if ((flags & kFlagPbCash) != 0) {
    packet.Encode2(pb_cash);
  }
  if ((flags & kFlagPbPoint) != 0) {
    packet.Encode2(pb_point);
  }
  if ((flags & kFlagPbGift) != 0) {
    packet.Encode2(pb_gift);
  }
  if ((flags & kFlagRefundable) != 0) {
    packet.Encode1(refundable ? 1 : 0);
  }
}

CashShopInfo::CashShopInfo(std::vector<Commodity> commodities)
    : commodities_(std::move(commodities)),
      on_sale_count_(static_cast<size_t>(
          std::ranges::count_if(commodities_, &Commodity::on_sale))) {
  std::ranges::sort(commodities_, {}, &Commodity::sn);
  net::OutPacket packet;
  packet.Encode2(static_cast<uint16_t>(
      std::min<size_t>(on_sale_count_, std::numeric_limits<uint16_t>::max())));
  for (const Commodity& commodity : commodities_) {
    if (commodity.on_sale) {
      packet.Encode4(static_cast<uint32_t>(commodity.sn));
      commodity.EncodeModified(packet);
    }
  }
  const std::span<const uint8_t> bytes = packet.data();
  modified_commodities_.assign(bytes.begin(), bytes.end());
}

const Commodity* CashShopInfo::Find(const int32_t sn) const {
  const auto found =
      std::ranges::lower_bound(commodities_, sn, {}, &Commodity::sn);
  return found != commodities_.end() && found->sn == sn ? &*found : nullptr;
}

void CashItemInfo::Encode(net::OutPacket& packet) const {
  packet.Encode8(static_cast<uint64_t>(sn));
  packet.Encode4(account_id);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(static_cast<uint32_t>(commodity_sn));
  packet.Encode2(static_cast<uint16_t>(number));
  packet.EncodeFixedStr(buy_character_name, kBuyCharacterNameLength);
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(date_expire, kPermanentFileTime)));
  packet.Encode4(static_cast<uint32_t>(payback_rate));
  packet.Encode4(static_cast<uint32_t>(discount_rate));
  packet.Encode4(static_cast<uint32_t>(order_no));
  packet.Encode4(static_cast<uint32_t>(product_no));
  packet.Encode1(refundable);
  packet.Encode1(source_flag);
  option.Encode(packet);
}

void CashItemInfo::Decode(net::InPacket& packet) {
  sn = static_cast<int64_t>(packet.Decode8());
  account_id = packet.Decode4();
  character_id = packet.Decode4();
  item_id = static_cast<int32_t>(packet.Decode4());
  commodity_sn = static_cast<int32_t>(packet.Decode4());
  number = static_cast<int16_t>(packet.Decode2());
  buy_character_name =
      std::string(packet.DecodeFixedStr(kBuyCharacterNameLength));
  date_expire = util::FromFileTime(static_cast<int64_t>(packet.Decode8()),
                                   kPermanentFileTime);
  payback_rate = static_cast<int32_t>(packet.Decode4());
  discount_rate = static_cast<int32_t>(packet.Decode4());
  order_no = static_cast<int32_t>(packet.Decode4());
  product_no = static_cast<int32_t>(packet.Decode4());
  refundable = packet.Decode1();
  source_flag = packet.Decode1();
  option.Decode(packet);
}

CashItemInfo CashLockerItem::MakeCashItemInfo() const {
  const item::ItemSlotBase& base = item::Base(item);
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&item);
  const auto* equip = std::get_if<item::ItemSlotEquip>(&item);
  return CashItemInfo{
      .sn = cash_item_sn,
      .account_id = account_id,
      .character_id = character_id,
      .item_id = base.item_id,
      .commodity_sn = commodity_sn,
      .number = static_cast<int16_t>(bundle != nullptr ? bundle->number : 1),
      .buy_character_name = buy_character_name,
      .date_expire = base.date_expire,
      .payback_rate = payback_rate,
      .discount_rate = discount_rate,
      .order_no = order_no,
      .product_no = product_no,
      .refundable = refundable,
      .source_flag = source_flag,
      .option =
          equip != nullptr ? equip->cash_item_option : item::CashItemOption{}};
}

std::optional<db::CashLockerRow> CashLockerItem::ToRow(
    const uint8_t world_id) const {
  net::OutPacket encoded;
  item::Encode(encoded, item);
  if (encoded.size() > db::kCashLockerItemSlotLength) {
    return std::nullopt;
  }
  db::CashLockerRow row{.cash_item_sn = cash_item_sn,
                        .account_id = account_id,
                        .world_id = world_id,
                        .character_id = character_id,
                        .item_id = item::Base(item).item_id,
                        .commodity_sn = commodity_sn,
                        .buy_character_name = {},
                        .payback_rate = payback_rate,
                        .discount_rate = discount_rate,
                        .order_no = order_no,
                        .product_no = product_no,
                        .refundable = refundable,
                        .source_flag = source_flag,
                        .purchase_sn = purchase_sn,
                        .item_slot = {}};
  row.buy_character_name.assign(buy_character_name);
  row.item_slot.assign(encoded.data());
  return row;
}

std::optional<CashLockerItem> CashLockerItem::FromRow(
    const db::CashLockerRow& row) {
  net::InPacket packet(row.item_slot.view());
  std::optional<item::ItemSlot> item = item::Decode(packet);
  if (!item || packet.failed() || packet.remaining() != 0 ||
      item::Base(*item).item_id != row.item_id) {
    return std::nullopt;
  }
  MutableBase(*item).cash_item_sn = row.cash_item_sn;
  return CashLockerItem{
      .cash_item_sn = row.cash_item_sn,
      .account_id = row.account_id,
      .character_id = row.character_id,
      .commodity_sn = row.commodity_sn,
      .buy_character_name = std::string(row.buy_character_name.view()),
      .payback_rate = row.payback_rate,
      .discount_rate = row.discount_rate,
      .order_no = row.order_no,
      .product_no = row.product_no,
      .refundable = row.refundable,
      .source_flag = row.source_flag,
      .purchase_sn = row.purchase_sn,
      .item = std::move(*item)};
}

std::expected<void, CashItemFailReason> CheckBuy(const BuyCheck& check) {
  const Commodity* commodity = check.commodity;
  if (commodity == nullptr || !commodity->on_sale ||
      !commodity->InSellWindow(check.now)) {
    return std::unexpected(CashItemFailReason::kNotOnSale);
  }
  if (!commodity->Accepts(check.currency)) {
    return std::unexpected(CashItemFailReason::kUnableToPurchase);
  }
  if (!commodity->FitsGender(check.character_gender)) {
    return std::unexpected(CashItemFailReason::kGenderRestricted);
  }
  if (std::cmp_less(check.character_level, commodity->req_level) ||
      std::cmp_less(check.character_pop, commodity->req_pop)) {
    return std::unexpected(CashItemFailReason::kUnableToPurchase);
  }
  if (db::BalanceOf(check.balance, check.currency) < commodity->price) {
    return std::unexpected(CashItemFailReason::kNotEnoughCash);
  }
  if (check.locker_size >= kCashLockerSlotMax) {
    return std::unexpected(CashItemFailReason::kTooManyCashItems);
  }
  return {};
}

item::ItemSlotBase& MutableBase(item::ItemSlot& item) {
  return std::visit([](auto& slot) -> item::ItemSlotBase& { return slot.base; },
                    item);
}

CashLockerItem MakePurchasedItem(const Commodity& commodity,
                                 item::ItemSlot item,
                                 const int64_t cash_item_sn,
                                 const int64_t purchase_sn,
                                 const uint32_t account_id,
                                 const uint32_t character_id) {
  MutableBase(item).cash_item_sn = cash_item_sn;
  return CashLockerItem{
      .cash_item_sn = cash_item_sn,
      .account_id = account_id,
      .character_id = character_id,
      .commodity_sn = commodity.sn,
      .buy_character_name = {},
      .payback_rate = commodity.pb_cash,
      .discount_rate = 0,
      .order_no = 0,
      .product_no = 0,
      .refundable = static_cast<uint8_t>(commodity.refundable ? 1 : 0),
      .source_flag = 0,
      .purchase_sn = purchase_sn,
      .item = std::move(item)};
}

bool IsMovableToLocker(const item::ItemSlot& item, const int64_t now) {
  const item::ItemSlotBase& base = item::Base(item);
  return base.IsCashItem() && (base.date_expire == 0 || base.date_expire > now);
}

}  // namespace lonems::game::cash_shop

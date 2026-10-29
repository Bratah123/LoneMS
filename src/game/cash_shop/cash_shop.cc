#include "game/cash_shop/cash_shop.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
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

// 1900-01-01, what sub_8BBE20 gets for a sale window with no start
constexpr int64_t kOpenSaleStartFileTime = 94354848000000000;

// sub_8BBE20 +28 sub category and +84 parent, no reader traced
constexpr uint32_t kUnknownCashShopItemSubCategory28 = 0;
constexpr uint32_t kUnknownCashShopItemParent84 = 0;
// sub_8BBE20 +139 banner image url, none for a listed item
constexpr std::string_view kNoBannerUrl;
// sub_8BBE20 +452 stock, drawn only for a limited item label (inferred)
constexpr uint32_t kUnknownCashShopItemStock452 = 100;
// sub_8BBE20 +456 label (1 event .. 8 character limit), 0 draws none
constexpr uint32_t kNoShopItemFlag = 0;
constexpr uint32_t kUnknownCashShopItem460 = 0;
constexpr uint32_t kUnknownCashShopItem464 = 0;
constexpr uint32_t kUnknownCashShopItem508 = 1;
// sub_8BBE20 u16 +526 likable and +530 favoritable (inferred)
constexpr uint16_t kNotLikable = 0;
constexpr uint16_t kFavoritable = 1;
// sub_8BBE20 u16 +528, never buyable with mesos
constexpr uint16_t kNotMesoItem = 0;
constexpr std::string_view kUnknownCashShopItemString544;
// CCashShop::SendBuyRequest 0x5C9770 limits +596 4, 5 and 10 by +604
constexpr uint32_t kNoPurchaseLimitType596 = 0;
constexpr uint32_t kUnknownCashShopItem600 = 0;
constexpr uint32_t kNoPurchaseLimit604 = 0;
constexpr uint32_t kUnknownCashShopItem608 = 0;
// sub_8BBE20 +1868 package contents. The loader refuses packages
constexpr uint32_t kNoPackageContents = 0;

// sub_5BEF70 sends CP 827 0x6F for each listed item of this id / 1000
constexpr int32_t kRandomBoxInfoItemGroup = 5533;
constexpr int32_t kItemGroupDivisor = 1000;

struct CategoryPair {
  int32_t category = 0;
  int32_t sub = 0;
};

// Etc/Category.img rows the window lists items under
constexpr CategoryPair kEnhancement{.category = 2, .sub = 0};
constexpr CategoryPair kConvenience{.category = 3, .sub = 0};
constexpr CategoryPair kShop{.category = 3, .sub = 1};
constexpr CategoryPair kMessenger{.category = 3, .sub = 2};
constexpr CategoryPair kWeatherEffect{.category = 3, .sub = 3};
constexpr CategoryPair kWeapon{.category = 4, .sub = 0};
constexpr CategoryPair kHat{.category = 4, .sub = 1};
constexpr CategoryPair kCape{.category = 4, .sub = 2};
constexpr CategoryPair kOutfit{.category = 4, .sub = 3};
constexpr CategoryPair kTop{.category = 4, .sub = 4};
constexpr CategoryPair kBottom{.category = 4, .sub = 5};
constexpr CategoryPair kShoes{.category = 4, .sub = 6};
constexpr CategoryPair kGloves{.category = 4, .sub = 7};
constexpr CategoryPair kAccessory{.category = 4, .sub = 8};
constexpr CategoryPair kEyewear{.category = 4, .sub = 9};
constexpr CategoryPair kEffect{.category = 4, .sub = 10};
constexpr CategoryPair kHair{.category = 5, .sub = 0};
constexpr CategoryPair kPlasticSurgery{.category = 5, .sub = 1};
constexpr CategoryPair kSkin{.category = 5, .sub = 2};
constexpr CategoryPair kExpression{.category = 5, .sub = 3};
constexpr CategoryPair kPet{.category = 6, .sub = 0};
constexpr CategoryPair kPetEquipment{.category = 6, .sub = 1};
constexpr CategoryPair kPetFood{.category = 6, .sub = 2};
constexpr CategoryPair kPetSkill{.category = 6, .sub = 3};
constexpr CategoryPair kGame{.category = 7, .sub = 0};

struct ItemTypeCategory {
  int32_t first = 0;
  int32_t last = 0;
  CategoryPair pair;
};

// Item id / 10000 ranges and the node their items are listed under
constexpr std::array kItemTypeCategories = {
    ItemTypeCategory{.first = 100, .last = 100, .pair = kHat},
    ItemTypeCategory{.first = 101, .last = 101, .pair = kAccessory},
    ItemTypeCategory{.first = 102, .last = 102, .pair = kEyewear},
    ItemTypeCategory{.first = 103, .last = 103, .pair = kAccessory},
    ItemTypeCategory{.first = 104, .last = 104, .pair = kTop},
    ItemTypeCategory{.first = 105, .last = 105, .pair = kOutfit},
    ItemTypeCategory{.first = 106, .last = 106, .pair = kBottom},
    ItemTypeCategory{.first = 107, .last = 107, .pair = kShoes},
    ItemTypeCategory{.first = 108, .last = 108, .pair = kGloves},
    ItemTypeCategory{.first = 109, .last = 109, .pair = kWeapon},
    ItemTypeCategory{.first = 110, .last = 110, .pair = kCape},
    ItemTypeCategory{.first = 111, .last = 111, .pair = kEffect},
    ItemTypeCategory{.first = 112, .last = 119, .pair = kAccessory},
    ItemTypeCategory{.first = 120, .last = 179, .pair = kWeapon},
    ItemTypeCategory{.first = 180, .last = 181, .pair = kPetEquipment},
    ItemTypeCategory{.first = 500, .last = 500, .pair = kPet},
    ItemTypeCategory{.first = 501, .last = 501, .pair = kEffect},
    ItemTypeCategory{.first = 503, .last = 503, .pair = kShop},
    ItemTypeCategory{.first = 505, .last = 506, .pair = kEnhancement},
    ItemTypeCategory{.first = 507, .last = 509, .pair = kMessenger},
    ItemTypeCategory{.first = 510, .last = 510, .pair = kWeatherEffect},
    ItemTypeCategory{.first = 512, .last = 512, .pair = kWeatherEffect},
    ItemTypeCategory{.first = 514, .last = 514, .pair = kShop},
    ItemTypeCategory{.first = 516, .last = 516, .pair = kExpression},
    ItemTypeCategory{.first = 517, .last = 518, .pair = kPet},
    ItemTypeCategory{.first = 519, .last = 519, .pair = kPetSkill},
    ItemTypeCategory{.first = 522, .last = 522, .pair = kGame},
    ItemTypeCategory{.first = 524, .last = 524, .pair = kPetFood},
    ItemTypeCategory{.first = 537, .last = 537, .pair = kMessenger},
    ItemTypeCategory{.first = 539, .last = 539, .pair = kMessenger},
    ItemTypeCategory{.first = 553, .last = 553, .pair = kGame},
    ItemTypeCategory{.first = 557, .last = 557, .pair = kEnhancement},
};

// 515 coupons by id / 1000: 5152 face and 5153 skin, the rest hair
constexpr int32_t kCouponItemType = 515;
constexpr int32_t kFaceCouponGroup = 5152;
constexpr int32_t kSkinCouponGroup = 5153;
constexpr int32_t kItemTypeDivisor = 10000;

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

int32_t CashShopCategory::idx() const {
  return sub == kTopCategoryNode
             ? kCategoryIdxBase + category * kCategoryIdxPerCategory
             : CategoryIdx(category, sub);
}

void CashShopCategory::Encode(net::OutPacket& packet) const {
  // sub_644DE0 builds the tree from idx and never reads the parent
  constexpr uint32_t kUnreadParentIdx = 0;
  // sub_8BBDB0 flag, 0 draws no New or Hot label (inferred)
  constexpr uint32_t kNoCategoryFlag = 0;
  constexpr uint32_t kUnknownCategoryStock = 0;
  packet.Encode4(static_cast<uint32_t>(idx()));
  packet.EncodeStr(name);
  packet.Encode4(kUnreadParentIdx);
  packet.Encode4(kNoCategoryFlag);
  packet.Encode4(kUnknownCategoryStock);
}

int32_t GetWindowCategory(const int32_t item_id) {
  const int32_t type = item_id / kItemTypeDivisor;
  if (type == kCouponItemType) {
    CategoryPair pair = kHair;
    const int32_t group = item_id / kItemGroupDivisor;
    if (group == kFaceCouponGroup) {
      pair = kPlasticSurgery;
    } else if (group == kSkinCouponGroup) {
      pair = kSkin;
    }
    return CategoryIdx(pair.category, pair.sub);
  }
  for (const ItemTypeCategory& entry : kItemTypeCategories) {
    if (type >= entry.first && type <= entry.last) {
      return CategoryIdx(entry.pair.category, entry.pair.sub);
    }
  }
  return CategoryIdx(kConvenience.category, kConvenience.sub);
}

bool IsWindowListable(const Commodity& commodity) {
  return commodity.on_sale &&
         commodity.item_id / kItemGroupDivisor != kRandomBoxInfoItemGroup;
}

void CashShopLikeCounts::Assign(
    const std::span<const db::CashShopLikeCount> counts) {
  counts_.assign(counts.begin(), counts.end());
  std::ranges::sort(counts_, {}, &db::CashShopLikeCount::commodity_sn);
}

uint32_t CashShopLikeCounts::Get(const int32_t sn) const {
  const auto found = std::ranges::lower_bound(
      counts_, sn, {}, &db::CashShopLikeCount::commodity_sn);
  return found != counts_.end() && found->commodity_sn == sn ? found->count : 0;
}

void CashShopLikeCounts::Add(const int32_t sn) {
  const auto found = std::ranges::lower_bound(
      counts_, sn, {}, &db::CashShopLikeCount::commodity_sn);
  if (found != counts_.end() && found->commodity_sn == sn) {
    ++found->count;
    return;
  }
  counts_.insert(found, db::CashShopLikeCount{.commodity_sn = sn, .count = 1});
}

void CashShopLikeCounts::Remove(const int32_t sn) {
  const auto found = std::ranges::lower_bound(
      counts_, sn, {}, &db::CashShopLikeCount::commodity_sn);
  if (found == counts_.end() || found->commodity_sn != sn) {
    return;
  }
  if (--found->count == 0) {
    counts_.erase(found);
  }
}

void EncodeCashShopItem(net::OutPacket& packet, const Commodity& commodity,
                        const CashShopViewer& viewer) {
  const bool favorited = std::ranges::contains(viewer.favorites, commodity.sn);
  const bool liked = std::ranges::contains(viewer.likes, commodity.sn);
  const uint32_t likes =
      viewer.like_counts != nullptr ? viewer.like_counts->Get(commodity.sn) : 0;
  packet.Encode4(static_cast<uint32_t>(commodity.window_category));
  packet.Encode4(kUnknownCashShopItemSubCategory28);
  packet.Encode4(kUnknownCashShopItemParent84);
  packet.EncodeStr(kNoBannerUrl);
  packet.Encode4(static_cast<uint32_t>(commodity.sn));
  packet.Encode4(static_cast<uint32_t>(commodity.item_id));
  packet.Encode4(kUnknownCashShopItemStock452);
  packet.Encode4(kNoShopItemFlag);
  packet.Encode4(kUnknownCashShopItem460);
  packet.Encode4(kUnknownCashShopItem464);
  packet.Encode4(static_cast<uint32_t>(commodity.price));
  const auto start = static_cast<uint64_t>(
      util::ToFileTime(commodity.sell_start, kOpenSaleStartFileTime));
  const auto end = static_cast<uint64_t>(
      util::ToFileTime(commodity.sell_end, kPermanentFileTime));
  packet.Encode8(start);
  packet.Encode8(end);
  packet.Encode8(start);
  packet.Encode8(end);
  packet.Encode4(static_cast<uint32_t>(commodity.price));
  packet.Encode4(kUnknownCashShopItem508);
  packet.Encode4(commodity.count);
  packet.Encode4(commodity.period);
  packet.Encode2(commodity.Accepts(CashCurrency::kMaplePoint) ? 1 : 0);
  packet.Encode2(commodity.Accepts(CashCurrency::kNxCredit) ? 1 : 0);
  packet.Encode2(commodity.Accepts(CashCurrency::kNxPrepaid) ? 1 : 0);
  packet.Encode2(kNotLikable);
  packet.Encode2(kNotMesoItem);
  packet.Encode2(kFavoritable);
  packet.Encode4(static_cast<uint32_t>(commodity.gender));
  packet.Encode4(likes);
  packet.Encode4(commodity.req_level);
  packet.EncodeStr(kUnknownCashShopItemString544);
  packet.Encode4(kNoPurchaseLimitType596);
  packet.Encode4(kUnknownCashShopItem600);
  packet.Encode4(kNoPurchaseLimit604);
  packet.Encode4(kUnknownCashShopItem608);
  packet.Encode1(favorited ? 1 : 0);
  packet.Encode1(liked ? 1 : 0);
  packet.Encode4(kNoPackageContents);
}

CashShopInfo::CashShopInfo(std::vector<Commodity> commodities,
                           CashShopWindow window)
    : commodities_(std::move(commodities)),
      on_sale_count_(static_cast<size_t>(
          std::ranges::count_if(commodities_, &Commodity::on_sale))) {
  std::ranges::sort(commodities_, {}, &Commodity::sn);
  for (Commodity& commodity : commodities_) {
    commodity.window_category = GetWindowCategory(commodity.item_id);
  }
  std::ranges::sort(window.categories, {}, &CashShopCategory::idx);
  for (const CashShopCategory& category : window.categories) {
    CategoryItems entry{.idx = category.idx(), .items = {}};
    for (size_t i = 0; i < commodities_.size(); ++i) {
      const Commodity& commodity = commodities_[i];
      const bool in_node =
          commodity.window_category == entry.idx ||
          (IsTopCategoryIdx(entry.idx) &&
           commodity.window_category / kCategoryIdxPerCategory ==
               entry.idx / kCategoryIdxPerCategory);
      if (in_node && IsWindowListable(commodity)) {
        entry.items.push_back(static_cast<uint32_t>(i));
      }
    }
    if (!entry.items.empty()) {
      categories_.push_back(category);
      category_items_.push_back(std::move(entry));
    }
  }
  for (size_t list = 0; list < kCashShopHomeListCount; ++list) {
    for (const int32_t sn : window.home_lists[list]) {
      const Commodity* commodity = Find(sn);
      if (commodity != nullptr && IsWindowListable(*commodity)) {
        home_lists_[list].push_back(
            static_cast<uint32_t>(commodity - commodities_.data()));
      }
    }
  }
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

bool CashShopInfo::HasCategory(const int32_t idx) const {
  return std::ranges::binary_search(category_items_, idx, {},
                                    &CategoryItems::idx);
}

std::span<const uint32_t> CashShopInfo::GetCategoryItems(
    const int32_t idx) const {
  const auto found =
      std::ranges::lower_bound(category_items_, idx, {}, &CategoryItems::idx);
  if (found == category_items_.end() || found->idx != idx) {
    return {};
  }
  return found->items;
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

#include "net/packets/shop_dlg/shop_dlg_packet.h"

#include <bit>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/character/character_records.h"
#include "game/item/item.h"
#include "game/shop/shop.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::shop_dlg {

namespace {

using game::shop::BuyLimitReset;
using game::shop::BuyLimitResetType;
using game::shop::ShopItem;
using game::shop::ShopResultCode;

// CShopDlg::OnPacket 0xC64EA0 case 1061: nonzero bPet, then the pet template
constexpr uint8_t kNotOpenedByPet = 0;
constexpr uint8_t kOpenedByPet = 1;
// SetShopDlg 0xC629E0: flag 1 reads the coin list, any other value nothing
constexpr uint8_t kCoinShopFlag = 1;
constexpr uint8_t kNoCoinShopFlag = 0;
// SetShopDlg 0xC629E0 ITEM field 24: 0 means no repurchase GW_ItemSlotBase
constexpr uint8_t kNoRepurchaseItem = 0;
// SetShopDlg 0xC629E0 ITEM field 26: the coin tier flag, 1 reads the tier
constexpr uint8_t kHasCoinTier = 1;
constexpr uint8_t kNoCoinTier = 0;
// DrawNpcShopItemInfo 0x13568F0 hides ftSellStart at 0x1BE0BA0, 1900-01-01
constexpr int64_t kUnsetSellStartFileTime = 94354848000000000;
// DrawNpcShopItemInfo 0x13568F0 hides ftSellEnd at 0x1BE0BA8, 2079-01-01
constexpr int64_t kUnsetSellEndFileTime = 150842304000000000;
// ShopResult 0: bRepurchase 0, then bTerminated 0 (no item id follows)
constexpr uint8_t kNotRepurchase = 0;
constexpr uint8_t kNotSalesTerminated = 0;

void EncodeResetInfo(OutPacket& packet, const ShopItem& item) {
  if (item.buy_limit_reset != BuyLimitReset::kDates) {
    packet.Encode1(std::to_underlying(BuyLimitResetType::kNone));
    return;
  }
  packet.Encode1(std::to_underlying(BuyLimitResetType::kDates));
  packet.Encode4(static_cast<uint32_t>(item.buy_limit_reset_dates.size()));
  for (const int64_t date : item.buy_limit_reset_dates) {
    packet.Encode8(static_cast<uint64_t>(util::ToFileTime(date)));
  }
}

// CShopDlg::SetShopDlg 0xC629E0, one ITEM in its 28-field read order
void EncodeItem(OutPacket& packet, const ShopItem& item, const bool coin_shop) {
  packet.Encode4(static_cast<uint32_t>(item.item_id));
  packet.Encode4(static_cast<uint32_t>(item.price));
  packet.Encode1(item.discount_rate);
  packet.Encode4(static_cast<uint32_t>(item.token_item_id));
  packet.Encode4(static_cast<uint32_t>(item.token_price));
  packet.Encode4(static_cast<uint32_t>(item.point_quest_id));
  packet.Encode4(static_cast<uint32_t>(item.point_price));
  packet.Encode4(static_cast<uint32_t>(item.quest_ex_id));
  packet.EncodeStr(item.quest_ex_key);
  packet.Encode4(static_cast<uint32_t>(item.quest_ex_value));
  packet.Encode4(static_cast<uint32_t>(item.item_period));
  packet.Encode4(static_cast<uint32_t>(item.level_limited));
  packet.Encode2(item.show_level_min);
  packet.Encode2(item.show_level_max);
  packet.Encode4(static_cast<uint32_t>(item.quest_id));
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(item.sell_start, kUnsetSellStartFileTime)));
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(item.sell_end, kUnsetSellEndFileTime)));
  packet.Encode4(std::to_underlying(item.tab));
  packet.Encode4(static_cast<uint32_t>(item.potential_grade));
  packet.Encode4(static_cast<uint32_t>(item.buy_limit));
  EncodeResetInfo(packet, item);
  if (game::item::IsRechargeableItem(item.item_id)) {
    packet.Encode8(std::bit_cast<uint64_t>(item.unit_price));
  } else {
    packet.Encode2(item.quantity);
  }
  packet.Encode2(item.max_per_slot);
  packet.Encode1(kNoRepurchaseItem);
  if (coin_shop) {
    if (item.coin_tier) {
      packet.Encode1(kHasCoinTier);
      packet.Encode1(*item.coin_tier);
    } else {
      packet.Encode1(kNoCoinTier);
    }
  }
  game::shop::MakeFriendshipPrice(item).Encode(packet);
}

}  // namespace

void EncodeShopDlg(OutPacket& packet, const game::shop::NpcShop& shop,
                   const int32_t npc_template_id) {
  packet.Encode4(shop.select_npc_item_id);
  packet.Encode4(static_cast<uint32_t>(npc_template_id));
  if (shop.coin_shop) {
    packet.Encode1(kCoinShopFlag);
    packet.Encode1(static_cast<uint8_t>(shop.coins.size()));
    for (const game::shop::ShopCoin& coin : shop.coins) {
      packet.Encode4(static_cast<uint32_t>(coin.item_id));
      packet.EncodeStr(coin.name);
    }
  } else {
    packet.Encode1(kNoCoinShopFlag);
  }
  packet.Encode2(static_cast<uint16_t>(shop.items.size()));
  for (const ShopItem& item : shop.items) {
    EncodeItem(packet, item, shop.coin_shop);
  }
}

OutPacket OpenShopDlg(const game::shop::NpcShop& shop,
                      const int32_t npc_template_id,
                      const int32_t pet_template_id) {
  OutPacket packet(opcode::Server::kOpenShopDlg);
  packet.Encode1(pet_template_id != 0 ? kOpenedByPet : kNotOpenedByPet);
  if (pet_template_id != 0) {
    packet.Encode4(static_cast<uint32_t>(pet_template_id));
  }
  EncodeShopDlg(packet, shop, npc_template_id);
  return packet;
}

OutPacket ShopResult(const ShopResultCode code,
                     const std::optional<int32_t> value) {
  OutPacket packet(opcode::Server::kShopResult);
  packet.Encode1(std::to_underlying(code));
  if (value) {
    packet.Encode4(static_cast<uint32_t>(*value));
  }
  return packet;
}

OutPacket ShopBuySuccess() {
  OutPacket packet(opcode::Server::kShopResult);
  packet.Encode1(std::to_underlying(ShopResultCode::kBuySuccess));
  packet.Encode1(kNotRepurchase);
  packet.Encode1(kNotSalesTerminated);
  return packet;
}

OutPacket ShopSellSuccess(const game::shop::NpcShop& shop,
                          const int32_t npc_template_id) {
  OutPacket packet(opcode::Server::kShopResult);
  packet.Encode1(std::to_underlying(ShopResultCode::kSellSuccess));
  EncodeShopDlg(packet, shop, npc_template_id);
  return packet;
}

}  // namespace lonems::net::packets::shop_dlg

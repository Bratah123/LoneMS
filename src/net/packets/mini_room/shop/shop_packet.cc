#include "net/packets/mini_room/shop/shop_packet.h"

#include "net/packets/mini_room/mini_room_packet.h"

namespace lonems::net::packets::mini_room {

namespace {

using game::constants::MiniRoomAction;

// OnRefresh 0xBB3CA0 n: a shop with no rows
constexpr uint8_t kNoShopItems = 0;
// OnRefresh 0xBB3CA0 purchase rows. The server lists none
constexpr uint8_t kNoPurchaseItems = 0;
// OnRefresh 0xBB3CA0 last u8: nonzero runs SetExclRequestSent(0), SetTab(1)
constexpr uint8_t kRefreshUnlock = 1;
constexpr uint8_t kRefreshKeepLock = 0;
// OnMoveItemToInventory 0xBB3E70 u8 0: the item list, no unlock
constexpr uint8_t kMoveItemList = 0;
// CEntrustedShopDlg::OnEnterResult 0x706990 font of a repeated chat line
constexpr uint8_t kEntrustedChatFont = 0;

void EncodeShopRows(OutPacket& packet, const game::mini_room::MiniRoom& room) {
  if (const game::mini_room::EntrustedShop* shop = room.entrusted_shop()) {
    if (shop->state == game::mini_room::EntrustedShopState::kPreparing) {
      packet.Encode1(static_cast<uint8_t>(shop->preparing.size()));
      for (const game::mini_room::ShopItem& item : shop->preparing) {
        packet.Encode2(item.bundles);
        packet.Encode2(item.per_bundle);
        packet.Encode8(static_cast<uint64_t>(item.price));
        game::item::Encode(packet, item.item);
      }
      return;
    }
    packet.Encode1(static_cast<uint8_t>(shop->items.size()));
    for (const game::mini_room::EntrustedShopItem& item : shop->items) {
      packet.Encode2(item.bundles);
      packet.Encode2(item.per_bundle);
      packet.Encode8(static_cast<uint64_t>(item.price));
      game::item::ItemSlot shown = item.item.item;
      if (auto* bundle = std::get_if<game::item::ItemSlotBundle>(&shown)) {
        bundle->number = item.per_bundle;
      }
      game::item::Encode(packet, shown);
    }
    return;
  }
  const game::mini_room::PersonalShop* shop = room.personal_shop();
  if (shop == nullptr) {
    packet.Encode1(kNoShopItems);
    return;
  }
  packet.Encode1(static_cast<uint8_t>(shop->items.size()));
  for (const game::mini_room::ShopItem& item : shop->items) {
    packet.Encode2(item.bundles);
    packet.Encode2(item.per_bundle);
    packet.Encode8(static_cast<uint64_t>(item.price));
    game::item::Encode(packet, item.item);
  }
}

void EncodeShopBody(OutPacket& packet, const game::mini_room::MiniRoom& room,
                    const bool unlock) {
  if (const game::mini_room::EntrustedShop* shop = room.entrusted_shop()) {
    packet.Encode8(static_cast<uint64_t>(shop->money));
  }
  EncodeShopRows(packet, room);
  packet.Encode1(kNoPurchaseItems);
  packet.Encode1(unlock ? kRefreshUnlock : kRefreshKeepLock);
}

uint8_t ShopSlotCount(const game::mini_room::MiniRoom& room) {
  if (const game::mini_room::EntrustedShop* shop = room.entrusted_shop()) {
    return shop->slot_count;
  }
  return game::constants::kPersonalShopSlotCount;
}

void EncodeEntrustedTail(OutPacket& packet,
                         const game::mini_room::MiniRoom& room,
                         const uint8_t my_slot, const int64_t now) {
  const game::mini_room::EntrustedShop& shop = *room.entrusted_shop();
  packet.Encode2(static_cast<uint16_t>(shop.chat.size()));
  for (const game::mini_room::EntrustedShopChat& line : shop.chat) {
    packet.EncodeStr(line.text);
    packet.Encode1(kEntrustedChatFont);
  }
  packet.EncodeStr(shop.employer_name);
  if (my_slot == 0) {
    const bool opened =
        shop.state != game::mini_room::EntrustedShopState::kPreparing;
    packet.Encode4(static_cast<uint32_t>(
        opened && now > shop.opened_at ? now - shop.opened_at : 0));
    packet.Encode1(opened ? 0 : 1);
    packet.Encode1(static_cast<uint8_t>(shop.sold.size()));
    int64_t total = 0;
    for (const game::mini_room::EntrustedShopSold& sold : shop.sold) {
      packet.Encode4(static_cast<uint32_t>(sold.item_id));
      packet.Encode2(sold.quantity);
      packet.Encode8(static_cast<uint64_t>(sold.money));
      packet.EncodeStr(sold.buyer);
      total += sold.money;
    }
    packet.Encode8(static_cast<uint64_t>(total));
  }
  packet.Encode4(room.sn());
  packet.EncodeStr(room.title());
  packet.Encode1(shop.slot_count);
  EncodeShopBody(packet, room, false);
}

}  // namespace

void EncodeShopEnterResult(OutPacket& packet,
                           const game::mini_room::MiniRoom& room,
                           const uint8_t my_slot, const int64_t now) {
  if (room.entrusted_shop() != nullptr) {
    EncodeEntrustedTail(packet, room, my_slot, now);
    return;
  }
  packet.Encode4(room.sn());
  packet.EncodeStr(room.title());
  packet.Encode1(ShopSlotCount(room));
  EncodeShopBody(packet, room, false);
}

OutPacket ShopRefresh(const game::mini_room::MiniRoom& room,
                      const bool unlock) {
  OutPacket packet = Action(MiniRoomAction::kPspRefresh);
  EncodeShopBody(packet, room, unlock);
  return packet;
}

OutPacket ShopBuyResult(const game::constants::ShopBuyResult result) {
  OutPacket packet = Action(MiniRoomAction::kPspBuyResult);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket ShopSoldItem(const uint8_t index, const uint16_t bundles,
                       const std::string_view buyer) {
  OutPacket packet = Action(MiniRoomAction::kPspAddSoldItem);
  packet.Encode1(index);
  packet.Encode2(bundles);
  packet.EncodeStr(buyer);
  return packet;
}

OutPacket ShopMoveItemToInventory(const uint8_t count, const uint16_t index) {
  OutPacket packet = Action(MiniRoomAction::kPspMoveItemToInventory);
  packet.Encode1(kMoveItemList);
  packet.Encode1(count);
  packet.Encode2(index);
  return packet;
}

OutPacket ShopTradeRestraintItem() {
  return Action(MiniRoomAction::kPspTradeRestraintItem);
}

OutPacket EntrustedArrangeItem(const int64_t money) {
  OutPacket packet = Action(MiniRoomAction::kEspArrangeItem);
  packet.Encode8(static_cast<uint64_t>(money));
  return packet;
}

OutPacket EntrustedWithdrawAll(
    const game::constants::WithdrawAllResult result) {
  OutPacket packet = Action(MiniRoomAction::kEspWithdrawAllResult);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket EntrustedWithdrawMoney(const int64_t money) {
  OutPacket packet = Action(MiniRoomAction::kEspWithdrawMoneyResult);
  packet.Encode8(static_cast<uint64_t>(money));
  return packet;
}

OutPacket EntrustedVisitList(
    const std::span<const game::mini_room::EntrustedShopVisit> visits,
    const int64_t now) {
  OutPacket packet = Action(MiniRoomAction::kEspDeliverVisitList);
  packet.Encode2(static_cast<uint16_t>(visits.size()));
  for (const game::mini_room::EntrustedShopVisit& visit : visits) {
    packet.EncodeStr(visit.name);
    const int64_t stay = visit.stay != 0 ? visit.stay : now - visit.entered_at;
    packet.Encode4(static_cast<uint32_t>(stay > 0 ? stay : 0));
  }
  return packet;
}

OutPacket EntrustedBlackList(const std::span<const std::string> names) {
  OutPacket packet = Action(MiniRoomAction::kEspDeliverBlackList);
  packet.Encode2(static_cast<uint16_t>(names.size()));
  for (const std::string& name : names) {
    packet.EncodeStr(name);
  }
  return packet;
}

}  // namespace lonems::net::packets::mini_room

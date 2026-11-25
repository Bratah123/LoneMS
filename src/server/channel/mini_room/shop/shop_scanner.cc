#include "server/channel/mini_room/shop/shop_scanner.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>
#include <utility>

#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/mini_room/shop/shop_directory.h"
#include "net/packet_handler.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/inventory/user_inventory.h"
#include "user/social/user_mini_room.h"
#include "util/time.h"
#include "world/channel.h"
#include "world/world.h"
#include "wz/item_info.h"

namespace lonems::server {
namespace {

using game::constants::MiniRoomEnterResult;
using game::inventory::InventoryType;
using game::mini_room::ShopLink;
using game::mini_room::ShopListingRef;

// SendShopScannerItemUseRequest 0x16AEEF0 selects Consume.wz 0231
constexpr int32_t kOwlOfMinervaUse = 2310000;
constexpr int32_t kOwlOfMinervaEvent = 2310001;
// SendConsumeCashItemUseRequest 0x16B4700 case 29 runs the scanner
constexpr int32_t kOwlOfMinervaCash = 5230000;
constexpr int32_t kRookieOwlOfMinerva = 5230001;
// OnShopScannerResult 0x16F9550 skips the NPC row at price zero
constexpr uint32_t kNoScannerNpcPrice = 0;
// OnShopScannerResult 0x16F9550 skips the option filter for Minerva
constexpr uint8_t kStandardShopScanner = 0;
// OnShopLinkResult 0x12053A0 closes the results dialog
constexpr uint8_t kShopLinkSuccess = 0;

// CUIShopScanner::OnCreate 0x1209620 requests the standard hot list
enum class ScannerRequest : uint8_t { kHotList = 7 };
// OnShopScannerResult 0x16F9550 selects the row decoder or hot list
enum class ScannerResult : uint8_t { kSearch = 9, kHotList = 10 };
// CUIShopScannerSearchResult 0x11FFF70 selects strings 4402 and 4403
enum class ScannerOrder : uint8_t { kAscending, kDescending };
// CUIShopScanner 0x11FD6D0 checks SearchBuy when m_bSell is clear
enum class ScannerMode : uint8_t { kBuy, kSell };

bool CanScanMarket(const user::User& user) {
  const auto* field = user.field();
  return user.state() == user::UserState::kInField &&
         !user.socket().closing() && field != nullptr &&
         field->instance() == nullptr &&
         game::mini_room::IsShopScannerField(field->field_id()) &&
         !user.dead() && !user.anti_macro().test().active() &&
         !std::ranges::any_of(user::kUserActivities, [&](const auto activity) {
           return user.IsDoing(activity);
         });
}

void ScannerUnlock(user::User& user) {
  user.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
}

net::OutPacket ScanResult(const int32_t item_id, const ScannerMode mode,
                          const InventoryType tab,
                          const std::span<const ShopListingRef> rows) {
  net::OutPacket packet(net::opcode::Server::kShopScannerResult);
  packet.Encode1(std::to_underlying(ScannerResult::kSearch));
  packet.Encode1(std::to_underlying(mode));
  packet.Encode1(kStandardShopScanner);
  packet.Encode4(kNoScannerNpcPrice);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(static_cast<uint32_t>(rows.size()));
  for (const auto& ref : rows) {
    const auto& shop = *ref.shop;
    const auto& row = ref.listing();
    packet.EncodeStr(shop.owner);
    packet.Encode4(static_cast<uint32_t>(shop.link.field_id));
    packet.EncodeStr(shop.title);
    packet.Encode4(row.bundles);
    packet.Encode4(row.per_bundle);
    packet.Encode8(static_cast<uint64_t>(row.price));
    packet.Encode4(shop.link.sn);
    packet.Encode1(shop.link.channel_id);
    packet.Encode1(std::to_underlying(tab));
    if (row.equip) {
      game::item::Encode(packet, *row.equip);
    }
  }
  return packet;
}

void SendLinkResult(const user::User& user, const uint8_t result) {
  net::OutPacket packet(net::opcode::Server::kShopLinkResult);
  packet.Encode1(result);
  user.socket().SendPacket(packet);
}

}  // namespace

bool IsShopScannerCashItem(const int32_t item_id) {
  return item_id == kOwlOfMinervaCash || item_id == kRookieOwlOfMinerva;
}

void UseShopScanner(ChannelServer& server, user::User& user,
                    net::InPacket& packet, const int16_t position,
                    const int32_t item_id, const InventoryType tab) {
  const auto target = static_cast<int32_t>(packet.Decode4());
  const auto order = static_cast<ScannerOrder>(packet.Decode1());
  const auto mode = static_cast<ScannerMode>(packet.Decode1());
  static_cast<void>(packet.Decode4());
  const auto target_tab = game::item::GetInventoryType(target);
  if (packet.failed() || packet.remaining() != 0 || !CanScanMarket(user) ||
      !user.mini_room().TryMiniRoomRequest(std::chrono::steady_clock::now()) ||
      (tab == InventoryType::kCash
           ? !IsShopScannerCashItem(item_id)
           : item_id != kOwlOfMinervaUse && item_id != kOwlOfMinervaEvent) ||
      !target_tab || wz::ItemInfo::Get().GetItem(target) == nullptr ||
      order > ScannerOrder::kDescending || mode > ScannerMode::kSell) {
    ScannerUnlock(user);
    return;
  }
  const auto& character = user.character_data();
  const int64_t now = util::NowUnixMillis();
  const auto change =
      game::inventory::PlanUse(character, tab, position, item_id, 1, now);
  if (!change) {
    ScannerUnlock(user);
    return;
  }
  auto& directory = server.world().shop_directory();
  game::mini_room::ShopScanBuffer buffer;
  const auto rows =
      mode == ScannerMode::kBuy
          ? directory.Find(target, order == ScannerOrder::kDescending, now,
                           buffer)
          : std::span<const ShopListingRef>{};
  const auto result = ScanResult(target, mode, *target_tab, rows);
  auto& links = user.mini_room().shop_scanner().shops;
  links.clear();
  links.reserve(rows.size());
  for (const auto& row : rows) {
    links.push_back(row.link());
  }
  if (!rows.empty()) {
    directory.RecordSearch(target);
    user.inventory().ApplyInventoryChange(*change, true);
  }
  user.socket().SendPacket(result);
}

void EnterLinkedShop(ChannelServer& server, user::User& user,
                     const ShopLink& link) {
  auto* field = user.field();
  if (!CanScanMarket(user) || field->field_id() != link.field_id ||
      field->channel_id() != link.channel_id ||
      !server.world().shop_directory().Contains(link, util::NowUnixMillis())) {
    user.socket().SendPacket(net::packets::mini_room::EnterResultRefused(
        MiniRoomEnterResult::kNoRoom));
    return;
  }
  SendLinkResult(user, kShopLinkSuccess);
  field->mini_room_pool().OnEnter(user, link.sn, {},
                                  std::chrono::steady_clock::now());
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kShopScannerRequest) {
  const auto request = static_cast<ScannerRequest>(packet.Decode1());
  if (!packet.failed() && packet.remaining() == 0 &&
      request == ScannerRequest::kHotList && CanScanMarket(client)) {
    const auto hot_list = server.world().shop_directory().HotList();
    net::OutPacket reply(net::opcode::Server::kShopScannerResult);
    reply.Encode1(std::to_underlying(ScannerResult::kHotList));
    reply.Encode1(static_cast<uint8_t>(hot_list.size()));
    for (const auto id : hot_list) {
      reply.Encode4(static_cast<uint32_t>(id));
    }
    client.socket().SendPacket(reply);
  }
}

LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserShopScannerItemUseRequest) {
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  UseShopScanner(server, client, packet, position, item_id,
                 InventoryType::kConsume);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kShopLinkRequest) {
  const uint32_t sn = packet.Decode4();
  const uint8_t channel_id = packet.Decode1();
  const auto field_id = static_cast<int32_t>(packet.Decode4());
  const auto& links = client.mini_room().shop_scanner().shops;
  if (packet.failed() || packet.remaining() != 0 || !CanScanMarket(client) ||
      !client.mini_room().TryMiniRoomRequest(
          std::chrono::steady_clock::now())) {
    SendLinkResult(client, std::to_underlying(MiniRoomEnterResult::kBusy));
    return;
  }
  const auto found = std::ranges::find_if(links, [&](const ShopLink& link) {
    return link.sn == sn && link.channel_id == channel_id &&
           link.field_id == field_id;
  });
  if (found == links.end() || !server.world().shop_directory().Contains(
                                  *found, util::NowUnixMillis())) {
    SendLinkResult(client, std::to_underlying(MiniRoomEnterResult::kNoRoom));
    return;
  }
  const ShopLink link = *found;
  const auto now = std::chrono::steady_clock::now();
  if (link.channel_id != server.channel().channel_id()) {
    if (server.TransferChannel(client, link.channel_id, now, link.field_id,
                               link) != TransferChannelResult::kMigrated) {
      SendLinkResult(client, std::to_underlying(MiniRoomEnterResult::kBusy));
    }
    return;
  }
  if (client.field()->field_id() != link.field_id &&
      server.TransferFreeMarket(client, link.channel_id, link.field_id, now) !=
          TransferChannelResult::kMigrated) {
    SendLinkResult(client, std::to_underlying(MiniRoomEnterResult::kBusy));
    return;
  }
  client.mini_room().shop_scanner() = {};
  EnterLinkedShop(server, client, link);
}

}  // namespace lonems::server

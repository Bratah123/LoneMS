#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/cash_shop/cash_shop.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/cash_shop/cash_shop_packet.h"
#include "server/cash_shop/cash_shop_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

namespace cs = net::packets::cash_shop;

template <typename Request>
bool DecodeRequest(net::InPacket& packet, Request& request) {
  request.Decode(packet);
  return !packet.failed();
}

}  // namespace

// CCashShop::SendTransferFieldPacket 0x5DAAB0: an empty CP 85, the leave
LONEMS_PACKET_HANDLER(CashShopServer,
                      opcode::Client::kUserTransferFieldRequest) {
  server.LeaveCashShop(client);
}

// CCashShop::TrySendQueryCashRequest 0x5BA6D0, empty
LONEMS_PACKET_HANDLER(CashShopServer,
                      opcode::Client::kCashShopQueryCashRequest) {
  server.QueryCash(client);
}

LONEMS_PACKET_HANDLER(CashShopServer,
                      opcode::Client::kCashShopCashItemRequest) {
  const uint8_t type = packet.Decode1();
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  switch (static_cast<cs::CashItemRequestType>(type)) {
    case cs::CashItemRequestType::kBuy: {
      cs::BuyRequest request;
      if (!DecodeRequest(packet, request)) {
        client.socket().Close();
        return;
      }
      server.Buy(client, request);
      return;
    }
    case cs::CashItemRequestType::kGift:
      client.socket().SendPacket(cs::CashItemFailed(
          cs::CashItemResultType::kGiftFailed,
          game::cash_shop::CashItemFailReason::kUnableToPurchase));
      return;
    case cs::CashItemRequestType::kSetWish: {
      cs::WishList wishes{};
      for (int32_t& sn : wishes) {
        sn = static_cast<int32_t>(packet.Decode4());
      }
      if (packet.failed()) {
        client.socket().Close();
        return;
      }
      server.SetWish(client, wishes);
      return;
    }
    case cs::CashItemRequestType::kIncSlotCount: {
      cs::IncSlotCountRequest request;
      if (!DecodeRequest(packet, request)) {
        client.socket().Close();
        return;
      }
      server.IncSlotCount(client, request);
      return;
    }
    case cs::CashItemRequestType::kIncAllSlotCount:
    case cs::CashItemRequestType::kIncCharSlotCount:
    case cs::CashItemRequestType::kEnableEquipSlotExt: {
      cs::CommodityCountRequest request;
      if (!DecodeRequest(packet, request)) {
        client.socket().Close();
        return;
      }
      const auto request_type = static_cast<cs::CashItemRequestType>(type);
      if (request_type == cs::CashItemRequestType::kIncAllSlotCount) {
        server.IncAllSlotCount(client, request);
      } else if (request_type == cs::CashItemRequestType::kIncCharSlotCount) {
        server.IncCharSlotCount(client, request);
      } else {
        server.EnableEquipSlotExt(client, request);
      }
      return;
    }
    case cs::CashItemRequestType::kIncTrunkCount: {
      cs::IncTrunkCountRequest request;
      if (!DecodeRequest(packet, request)) {
        client.socket().Close();
        return;
      }
      server.IncTrunkCount(client, request);
      return;
    }
    case cs::CashItemRequestType::kMoveLtoS: {
      cs::MoveLtoSRequest request;
      if (!DecodeRequest(packet, request)) {
        client.socket().Close();
        return;
      }
      server.MoveLtoS(client, request);
      return;
    }
    case cs::CashItemRequestType::kMoveStoL: {
      cs::MoveStoLRequest request;
      if (!DecodeRequest(packet, request)) {
        client.socket().Close();
        return;
      }
      server.MoveStoL(client, request);
      return;
    }
    default:
      break;
  }
  util::LogInfo("[{}] CP 821 type {} of character {} is not handled.",
                server.name(), type, client.character_id());
  server.QueryCash(client);
}

// CCashShop::OnStatusCoupon 0x5C8110 sets CCashShop+28, so it needs an answer
LONEMS_PACKET_HANDLER(CashShopServer,
                      opcode::Client::kCashShopCheckCouponRequest) {
  client.socket().SendPacket(cs::CashItemFailed(
      cs::CashItemResultType::kUseCouponFailed,
      game::cash_shop::CashItemFailReason::kInvalidCouponNumber));
}

LONEMS_PACKET_HANDLER(CashShopServer, opcode::Client::kCashShopAction) {
  // Most item ids one search may name, the client sends one per name match
  constexpr uint32_t kMaxSearchItemIds = 1024;
  // Most SNs one cart may carry, past the 255 a type 10 list can show back
  constexpr uint32_t kMaxCartSns = 1024;
  const uint8_t type = packet.Decode1();
  switch (static_cast<cs::CashShopActionRequest>(type)) {
    case cs::CashShopActionRequest::kOpenCategory: {
      const auto idx = static_cast<int32_t>(packet.Decode4());
      if (packet.failed() || packet.remaining() != 0) {
        break;
      }
      server.OpenCategory(client, idx);
      return;
    }
    case cs::CashShopActionRequest::kOpenFavorites:
      if (packet.remaining() != 0) {
        break;
      }
      server.OpenFavorites(client);
      return;
    case cs::CashShopActionRequest::kAddFavorite:
    case cs::CashShopActionRequest::kRemoveFavorite: {
      packet.Decode1();
      const auto sn = static_cast<int32_t>(packet.Decode4());
      if (packet.failed() || packet.remaining() != 0) {
        break;
      }
      server.SetFavorite(client, sn,
                         static_cast<cs::CashShopActionRequest>(type) ==
                             cs::CashShopActionRequest::kAddFavorite);
      return;
    }
    case cs::CashShopActionRequest::kSearch: {
      const uint32_t count = packet.Decode4();
      if (packet.failed() || count > kMaxSearchItemIds ||
          packet.remaining() != size_t{count} * sizeof(uint32_t)) {
        break;
      }
      std::vector<int32_t> item_ids(count);
      for (int32_t& item_id : item_ids) {
        item_id = static_cast<int32_t>(packet.Decode4());
      }
      server.Search(client, item_ids);
      return;
    }
    case cs::CashShopActionRequest::kCart: {
      const uint32_t count = packet.Decode4();
      if (packet.failed() || count > kMaxCartSns ||
          packet.remaining() != size_t{count} * sizeof(uint32_t)) {
        break;
      }
      std::vector<int32_t> sns(count);
      for (int32_t& sn : sns) {
        sn = static_cast<int32_t>(packet.Decode4());
      }
      server.SaveCart(client, sns);
      return;
    }
    case cs::CashShopActionRequest::kLike:
    case cs::CashShopActionRequest::kUnlike: {
      const auto sn = static_cast<int32_t>(packet.Decode4());
      if (packet.failed() || packet.remaining() != 0) {
        break;
      }
      server.SetLike(client, sn,
                     static_cast<cs::CashShopActionRequest>(type) ==
                         cs::CashShopActionRequest::kLike);
      return;
    }
    case cs::CashShopActionRequest::kRandomBoxInfo:
      util::LogDebug("[{}] CP 827 type {} of character {} is not handled.",
                     server.name(), type, client.character_id());
      return;
  }
  util::LogWarn("[{}] Malformed or unknown CP 827 type {} from character {}.",
                server.name(), type, client.character_id());
}

// 0x5C7E40 after a slot count result. It needs no reply
LONEMS_PACKET_HANDLER(CashShopServer, opcode::Client::kCashShopResultAck) {}

}  // namespace lonems::server

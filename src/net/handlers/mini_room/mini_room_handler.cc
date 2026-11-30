#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "game/constants/social/mini_room_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/star_planet/board_game_run.h"
#include "game/inventory/inventory.h"
#include "game/mini_room/mini_room.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/mini_room.h"
#include "server/channel/mini_room/shop/entrusted_shop.h"
#include "user/inventory/user_inventory.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::constants::MiniRoomAction;
using game::constants::MiniRoomLeaveReason;
using game::constants::MiniRoomType;
using game::mini_room::MiniRoomPool;

// MoveItemToInventory 0xBB7460 u8 IsBuyTab == 0: 0 is the sale list
constexpr uint8_t kSaleListTab = 0;
// SendCreateMiniGameRequest 0x16FE570 writes the private checkbox as a byte
constexpr uint8_t kMiniRoomFlagSet = 1;
// HandleLButtonDblClk 0x1509CE0 clears the remote flag on balloon entry
constexpr uint8_t kMiniRoomFlagClear = 0;

// CP 321/8-11 and 14: u8 count, then id and GetItemCRC 0x99A750 pairs
[[nodiscard]] std::optional<std::span<const game::mini_room::TradeItemCheck>>
DecodeItemChecks(net::InPacket& packet,
                 std::array<game::mini_room::TradeItemCheck,
                            game::mini_room::kMaxTradeItemChecks>& out) {
  const uint8_t count = packet.Decode1();
  if (count > out.size()) {
    return std::nullopt;
  }
  for (uint8_t index = 0; index < count; ++index) {
    out[index].item_id = static_cast<int32_t>(packet.Decode4());
    out[index].crc = packet.Decode4();
  }
  if (packet.failed() || packet.remaining() != 0) {
    return std::nullopt;
  }
  return std::span<const game::mini_room::TradeItemCheck>(out).first(count);
}

// OnCheckSSN2Static 0xAA08F0 and LP 71 case 17: u16 pos, 8 byte echo
[[nodiscard]] game::mini_room::RemoteShopControl DecodeRemoteShopControl(
    net::InPacket& packet) {
  game::mini_room::RemoteShopControl control;
  control.position = static_cast<int16_t>(packet.Decode2());
  control.cash_item_sn = static_cast<int64_t>(packet.Decode8());
  return control;
}

void OnCreate(user::User& user, MiniRoomPool& rooms, net::InPacket& packet,
              const std::chrono::steady_clock::time_point now) {
  if (!user.mini_room().TryMiniRoomRequest(now)) {
    return;
  }
  const auto type = static_cast<MiniRoomType>(packet.Decode1());
  if (packet.failed()) {
    MiniRoomPool::OnCreateRefused(user, type);
    return;
  }
  if (type == MiniRoomType::kOmok || type == MiniRoomType::kMemoryGame) {
    game::mini_room::MiniGameCreateRequest request;
    request.title = packet.DecodeStr();
    const uint8_t private_room = packet.Decode1();
    if (private_room == kMiniRoomFlagSet) {
      request.password = packet.DecodeStr();
    }
    request.position = packet.Decode2();
    request.spec = packet.Decode1();
    if (packet.failed() || packet.remaining() != 0 ||
        private_room > kMiniRoomFlagSet ||
        (private_room == kMiniRoomFlagSet && request.password.empty())) {
      MiniRoomPool::OnCreateRefused(user, type);
      return;
    }
    rooms.OnCreateMiniGame(user, type, request, now);
    return;
  }
  if (type == MiniRoomType::kTradingRoom) {
    rooms.OnCreateTrade(user);
    return;
  }
  if (type != MiniRoomType::kPersonalShop &&
      type != MiniRoomType::kEntrustedShop) {
    MiniRoomPool::OnCreateRefused(user, type);
    return;
  }
  game::mini_room::ShopCreateRequest request;
  request.type = type;
  request.title = std::string(packet.DecodeStr());
  std::ignore = packet.Decode1();
  request.position = static_cast<int16_t>(packet.Decode2());
  request.item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    MiniRoomPool::OnCreateRefused(user, type);
    return;
  }
  rooms.OnCreateShop(user, request, now);
}

void OnEnter(user::User& user, MiniRoomPool& rooms, net::InPacket& packet,
             const std::chrono::steady_clock::time_point now) {
  if (!user.mini_room().TryMiniRoomRequest(now)) {
    return;
  }
  const uint32_t sn = packet.Decode4();
  const uint8_t has_password = packet.Decode1();
  std::string_view password;
  if (has_password == kMiniRoomFlagSet) {
    password = packet.DecodeStr();
  }
  const uint8_t remote = packet.Decode1();
  if (remote == kMiniRoomFlagSet) {
    const auto control = DecodeRemoteShopControl(packet);
    if (packet.failed() || packet.remaining() != 0 ||
        has_password != kMiniRoomFlagClear) {
      return;
    }
    EnterRemoteShop(user, sn, control, now);
    return;
  }
  if (packet.failed() || packet.remaining() != 0 ||
      has_password > kMiniRoomFlagSet || remote > kMiniRoomFlagSet) {
    return;
  }
  rooms.OnEnter(user, sn, password, now);
}

void OnCheckSsn2(user::User& user, MiniRoomPool& rooms, net::InPacket& packet) {
  const auto action = static_cast<MiniRoomAction>(packet.Decode1());
  const auto type = static_cast<MiniRoomType>(packet.Decode1());
  std::ignore = packet.DecodeStr();
  if (action != MiniRoomAction::kEnter) {
    MiniRoomPool::OnCreateRefused(user, type);
    return;
  }
  const uint32_t sn = packet.Decode4();
  const uint8_t remote = packet.Decode1();
  if (remote == kMiniRoomFlagSet) {
    const auto control = DecodeRemoteShopControl(packet);
    if (packet.failed() || type != MiniRoomType::kEntrustedShop) {
      return;
    }
    CheckRemoteShopSsn2(user, sn, control);
    return;
  }
  if (packet.failed()) {
    return;
  }
  rooms.OnCheckSsn2Enter(user, sn);
}

// CP 321 from a Star Planet board game room. False when the user is in none
bool OnBoardGamePacket(user::User& user, const MiniRoomAction action,
                       net::InPacket& packet) {
  game::field::Field* field = user.field();
  const uint32_t sn = user.mini_room().mini_room_sn();
  if (field == nullptr || sn == 0) {
    return false;
  }
  MiniRoomPool& rooms = field->mini_room_pool();
  const game::mini_room::MiniRoom* room = rooms.Find(sn);
  if (room == nullptr || !room->IsBoardGame() ||
      !room->SlotOf(user.character_id())) {
    return false;
  }
  game::field::star_planet::BoardGameRun* run =
      game::field::star_planet::BoardGameRunOf(user);
  game::field::FieldInstance* instance = field->instance();
  if (run == nullptr || instance == nullptr || run->room_sn() != sn) {
    util::LogWarn("[MiniRoom] {} board game room {} has no run",
                  user.character_id(), sn);
    if (action == MiniRoomAction::kLeave) {
      rooms.OnLeave(user);
    } else {
      user.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
    }
    return true;
  }
  if (action == MiniRoomAction::kLeave) {
    run->OnBoardGameLeave(*instance, user);
    return true;
  }
  run->OnBoardGameRequest(*instance, user, action, packet);
  return true;
}

}  // namespace

// CMiniRoomBaseDlg and every room dialog's senders
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMiniRoom) {
  MiniRoomPool* pool = MiniRoomPool::Of(client);
  const uint8_t raw = packet.Decode1();
  if (pool == nullptr || packet.failed()) {
    return;
  }
  MiniRoomPool& rooms = *pool;
  const game::field::Field* field = &rooms.field();
  const auto now = std::chrono::steady_clock::now();
  const MiniRoomAction action = game::constants::NormalizeMiniRoomAction(raw);
  switch (action) {
    case MiniRoomAction::kCreate:
      OnCreate(client, rooms, packet, now);
      return;
    case MiniRoomAction::kCreateCancel:
      return;
    case MiniRoomAction::kEnter:
      OnEnter(client, rooms, packet, now);
      return;
    case MiniRoomAction::kInvite: {
      const uint32_t target = packet.Decode4();
      if (!packet.failed()) {
        rooms.OnInvite(client, target, now);
      }
      return;
    }
    case MiniRoomAction::kInviteResult: {
      const uint32_t sn = packet.Decode4();
      const uint8_t code = packet.Decode1();
      if (!packet.failed()) {
        rooms.OnInviteResult(client, sn, code);
      }
      return;
    }
    case MiniRoomAction::kChat: {
      std::ignore = packet.Decode4();
      const std::string_view text = packet.DecodeStr();
      if (!packet.failed() && packet.remaining() == 0) {
        rooms.OnChat(client, text, now);
      }
      return;
    }
    case MiniRoomAction::kBalloon:
      if (packet.Decode1() == kMiniRoomFlagSet && packet.remaining() == 0) {
        SaveMiniRoom(server, *field, rooms.OnBalloon(client, now));
      }
      return;
    case MiniRoomAction::kLeave:
      if (OnBoardGamePacket(client, action, packet)) {
        return;
      }
      if (packet.remaining() == 0) {
        rooms.OnLeave(client);
      }
      return;
    case MiniRoomAction::kCheckSsn2:
      OnCheckSsn2(client, rooms, packet);
      return;
    case MiniRoomAction::kTrpPutItem: {
      game::mini_room::TradePutItemRequest request;
      request.tab =
          static_cast<game::inventory::InventoryType>(packet.Decode1());
      request.position = static_cast<int16_t>(packet.Decode2());
      request.count = static_cast<int16_t>(packet.Decode2());
      request.slot = packet.Decode1();
      if (packet.failed()) {
        client.inventory().ApplyInventoryChange({}, true);
        return;
      }
      rooms.OnTradePutItem(client, request, now);
      return;
    }
    case MiniRoomAction::kTrpPutMoney: {
      const auto money = static_cast<int64_t>(packet.Decode8());
      rooms.OnTradePutMoney(client, packet.failed() ? -1 : money, now);
      return;
    }
    case MiniRoomAction::kTrpTrade:
    case MiniRoomAction::kTrpItemCrc: {
      std::array<game::mini_room::TradeItemCheck,
                 game::mini_room::kMaxTradeItemChecks>
          checks{};
      const auto items = DecodeItemChecks(packet, checks);
      if (!items) {
        break;
      }
      SaveMiniRoom(server, *field,
                   action == MiniRoomAction::kTrpTrade
                       ? rooms.OnTrade(client, *items, now)
                       : rooms.OnItemCrc(client, *items, now));
      return;
    }
    case MiniRoomAction::kEspPutItem:
    case MiniRoomAction::kPspPutItem: {
      game::mini_room::ShopPutItemRequest request;
      request.tab =
          static_cast<game::inventory::InventoryType>(packet.Decode1());
      request.position = static_cast<int16_t>(packet.Decode2());
      request.bundles = packet.Decode2();
      request.per_bundle = packet.Decode2();
      request.price = static_cast<int64_t>(packet.Decode8());
      if (packet.failed()) {
        rooms.OnShopRefused(client);
        return;
      }
      SaveMiniRoom(server, *field, rooms.OnShopPutItem(client, request, now));
      return;
    }
    case MiniRoomAction::kEspBuyItem:
    case MiniRoomAction::kPspBuyItem: {
      const uint8_t index = packet.Decode1();
      const uint16_t bundles = packet.Decode2();
      std::ignore = packet.Decode4();
      if (packet.failed()) {
        rooms.OnShopRefused(client);
        return;
      }
      SaveMiniRoom(server, *field,
                   rooms.OnShopBuyItem(client, index, bundles, now));
      return;
    }
    case MiniRoomAction::kEspPurchaseItem:
    case MiniRoomAction::kPspPurchaseItem:
    case MiniRoomAction::kEspSellItem:
    case MiniRoomAction::kPspSellItem:
      rooms.OnShopRefused(client);
      return;
    case MiniRoomAction::kEspMoveItemToInventory:
    case MiniRoomAction::kPspMoveItemToInventory: {
      const uint8_t tab = packet.Decode1();
      const uint16_t index = packet.Decode2();
      if (packet.failed() || tab != kSaleListTab) {
        rooms.OnShopRefused(client);
        return;
      }
      SaveMiniRoom(server, *field,
                   rooms.OnShopMoveItemToInventory(client, index, now));
      return;
    }
    case MiniRoomAction::kEspGoOut:
      rooms.OnEntrustedGoOut(client);
      return;
    case MiniRoomAction::kEspArrangeItem:
      SaveMiniRoom(server, *field, rooms.OnEntrustedArrange(client));
      return;
    case MiniRoomAction::kEspClose:
      SaveMiniRoom(server, *field, rooms.OnEntrustedClose(client, now));
      return;
    case MiniRoomAction::kEspWithdrawMoney:
      SaveMiniRoom(server, *field, rooms.OnEntrustedWithdrawMoney(client));
      return;
    case MiniRoomAction::kEspDeliverVisitList:
      rooms.OnEntrustedVisitList(client);
      return;
    case MiniRoomAction::kEspDeliverBlackList:
      rooms.OnEntrustedBlackList(client);
      return;
    case MiniRoomAction::kEspAddBlackList:
    case MiniRoomAction::kEspDeleteBlackList:
    case MiniRoomAction::kPspAddBlackList:
    case MiniRoomAction::kPspDeleteBlackList: {
      const std::string_view name = packet.DecodeStr();
      if (!packet.failed()) {
        rooms.OnShopBlackList(client, name,
                              action == MiniRoomAction::kEspAddBlackList ||
                                  action == MiniRoomAction::kPspAddBlackList);
      }
      return;
    }
    case MiniRoomAction::kEspSetTitle:
    case MiniRoomAction::kPspSetTitle: {
      const std::string_view title = packet.DecodeStr();
      if (!packet.failed()) {
        rooms.OnShopSetTitle(client, title);
      }
      return;
    }
    case MiniRoomAction::kPspBan:
    case MiniRoomAction::kPspKickedTimeOver: {
      const uint8_t slot = packet.Decode1();
      const std::string_view name = packet.DecodeStr();
      if (!packet.failed()) {
        rooms.OnShopBan(client, slot, name,
                        action == MiniRoomAction::kPspBan
                            ? MiniRoomLeaveReason::kKicked
                            : MiniRoomLeaveReason::kKickedTimeOver);
      }
      return;
    }
    case MiniRoomAction::kPspDeliverBlackList:
    case MiniRoomAction::kEspAdminChangeTitle:
      return;
    case MiniRoomAction::kMgrpTieResult:
    case MiniRoomAction::kMgrpRetreatResult: {
      const uint8_t accept = packet.Decode1();
      if (!packet.failed() && packet.remaining() == 0 &&
          accept <= kMiniRoomFlagSet) {
        rooms.OnMiniGameAction(client, action, accept != kMiniRoomFlagClear,
                               now);
      }
      return;
    }
    case MiniRoomAction::kMgrpTieRequest:
    case MiniRoomAction::kMgrpGiveUpRequest:
    case MiniRoomAction::kMgrpRetreatRequest:
    case MiniRoomAction::kMgrpLeaveEngage:
    case MiniRoomAction::kMgrpLeaveEngageCancel:
    case MiniRoomAction::kMgrpUserReady:
    case MiniRoomAction::kMgrpUserCancelReady:
    case MiniRoomAction::kMgrpUserBan:
    case MiniRoomAction::kMgrpUserStart:
    case MiniRoomAction::kMgrpTimeOver:
      if (packet.remaining() == 0) {
        rooms.OnMiniGameAction(client, action, false, now);
      }
      return;
    case MiniRoomAction::kMemoryTurnUpCard: {
      const uint8_t first = packet.Decode1();
      const uint8_t position = packet.Decode1();
      if (!packet.failed() && packet.remaining() == 0 &&
          first <= kMiniRoomFlagSet) {
        rooms.OnMemoryTurnUpCard(client, first == kMiniRoomFlagSet, position,
                                 now);
      }
      return;
    }
    case MiniRoomAction::kOmokPutStoneChecker: {
      const auto x = static_cast<int32_t>(packet.Decode4());
      const auto y = static_cast<int32_t>(packet.Decode4());
      const uint8_t stone = packet.Decode1();
      if (!packet.failed() && packet.remaining() == 0) {
        rooms.OnOmokPutStone(client, x, y, stone, now);
      }
      return;
    }
    default:
      if (OnBoardGamePacket(client, action, packet)) {
        return;
      }
      break;
  }
  util::LogDebug("[MiniRoom] {} sent CP 321 action {} ({} bytes left)",
                 client.character_id(), raw, packet.remaining());
}

}  // namespace lonems::server

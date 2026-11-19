#include "net/packets/mini_room/mini_room_packet.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/mini_room_constants.h"
#include "game/item/item_slot.h"
#include "game/mini_room/mini_room.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "user/user.h"

namespace lonems::net::packets::mini_room {

namespace {

using game::constants::MiniRoomAction;
using game::constants::MiniRoomType;

// CUser::OnMiniRoomBalloon 0x1434180 u8 type 0 destroys the balloon
constexpr uint8_t kNoBalloon = 0;
// OnEnterResultStatic 0xAA21F0 type 0 means a refusal follows
constexpr uint8_t kEnterRefused = 0;
// OnEnterResultBase 0xAA1C30 ends the slot list at a negative slot
constexpr uint8_t kSlotListEnd = 0xFF;
// OnRefresh 0xBB3CA0 n: a shop with no rows
constexpr uint8_t kNoShopItems = 0;
// OnRefresh 0xBB3CA0 purchase rows. The server lists none
constexpr uint8_t kNoPurchaseItems = 0;
// OnRefresh 0xBB3CA0 last u8: nonzero runs SetExclRequestSent(0), SetTab(1)
constexpr uint8_t kRefreshUnlock = 1;
constexpr uint8_t kRefreshKeepLock = 0;
// OnMoveItemToInventory 0xBB3E70 u8 0: the item list, no unlock
constexpr uint8_t kMoveItemList = 0;
// OnCheckSSN2Static 0xAA08F0 ok != 0 resends the request it wrapped
constexpr uint8_t kSsn2Correct = 1;
// OnCheckSSN2Static 0xAA08F0 action 19 flag: 0 adds no remote fields
constexpr uint8_t kEnterNoRemoteControl = 0;
// CEntrustedShopDlg::OnEnterResult 0x706990 font of a repeated chat line
constexpr uint8_t kEntrustedChatFont = 0;
// CMemoryGameDlg 0x69 first flip u8 1, the second carries the match result
constexpr uint8_t kTurnUpFirst = 1;
constexpr uint8_t kTurnUpSecond = 0;

OutPacket Action(const MiniRoomAction action) {
  OutPacket packet(opcode::Server::kMiniPacketBase);
  packet.Encode1(std::to_underlying(action));
  return packet;
}

uint8_t BalloonUsers(const game::mini_room::MiniRoom& room) {
  if (room.type() == MiniRoomType::kEntrustedShop) {
    return static_cast<uint8_t>(room.user_count() -
                                (room.user(0) != 0 ? 1 : 0));
  }
  return room.user_count();
}

void EncodeAvatar(OutPacket& packet, const lonems::user::User& user,
                  const MiniRoomType type) {
  const game::character::CharacterData& character = user.character_data();
  character
      .MakeAvatarLook(type == MiniRoomType::kMemoryGame &&
                      user.remote_state().dress_changed)
      .Encode(packet);
  packet.EncodeStr(character.character_stat().character_name);
  packet.Encode2(static_cast<uint16_t>(character.character_stat().job));
}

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

void EncodeMiniRoomBalloon(OutPacket& packet,
                           const game::mini_room::MiniRoom* room) {
  if (room == nullptr || !room->open() ||
      room->type() == MiniRoomType::kEntrustedShop) {
    packet.Encode1(kNoBalloon);
    return;
  }
  packet.Encode1(std::to_underlying(room->type()));
  packet.Encode4(room->sn());
  packet.EncodeStr(room->title());
  packet.Encode1(room->password().empty() ? 0 : 1);
  packet.Encode1(room->spec());
  packet.Encode1(BalloonUsers(*room));
  packet.Encode1(room->max_users());
  packet.Encode1(room->game_on() ? 1 : 0);
}

OutPacket UserMiniRoomBalloon(const uint32_t character_id,
                              const game::mini_room::MiniRoom* room) {
  OutPacket packet(opcode::Server::kUserMiniRoomBalloon);
  packet.Encode4(character_id);
  EncodeMiniRoomBalloon(packet, room);
  return packet;
}

OutPacket EnterResultRefused(
    const game::constants::MiniRoomEnterResult result) {
  OutPacket packet = Action(MiniRoomAction::kEnterResult);
  packet.Encode1(kEnterRefused);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket EnterResult(
    const game::mini_room::MiniRoom& room, const uint8_t my_slot,
    const std::span<const lonems::user::User* const> slot_users,
    const int64_t now) {
  OutPacket packet = Action(MiniRoomAction::kEnterResult);
  packet.Encode1(std::to_underlying(room.type()));
  packet.Encode1(room.max_users());
  packet.Encode1(my_slot);
  const game::mini_room::EntrustedShop* entrusted = room.entrusted_shop();
  for (size_t index = 0; index < slot_users.size(); ++index) {
    const auto slot = static_cast<uint8_t>(index);
    if (entrusted != nullptr && slot == 0) {
      packet.Encode1(slot);
      packet.Encode4(static_cast<uint32_t>(entrusted->template_id));
      packet.EncodeStr(entrusted->employer_name);
      continue;
    }
    if (slot_users[slot] == nullptr) {
      continue;
    }
    packet.Encode1(slot);
    EncodeAvatar(packet, *slot_users[slot], room.type());
  }
  packet.Encode1(kSlotListEnd);
  switch (room.type()) {
    case MiniRoomType::kOmok:
    case MiniRoomType::kMemoryGame:
      for (size_t index = 0; index < slot_users.size(); ++index) {
        if (const auto* player = slot_users[index]) {
          packet.Encode1(static_cast<uint8_t>(index));
          player->MiniGameRecordOf(room.game_id()).Encode(packet);
        }
      }
      packet.Encode1(kSlotListEnd);
      packet.EncodeStr(room.title());
      packet.Encode1(room.spec());
      packet.Encode1(game::constants::kMiniGameTournamentOff);
      break;
    case MiniRoomType::kPersonalShop:
      packet.Encode4(room.sn());
      packet.EncodeStr(room.title());
      packet.Encode1(ShopSlotCount(room));
      EncodeShopBody(packet, room, false);
      break;
    case MiniRoomType::kEntrustedShop:
      EncodeEntrustedTail(packet, room, my_slot, now);
      break;
    default:
      break;
  }
  return packet;
}

OutPacket Enter(const uint8_t slot, const lonems::user::User& user,
                const game::mini_room::MiniRoom& room) {
  OutPacket packet = Action(MiniRoomAction::kEnter);
  packet.Encode1(slot);
  EncodeAvatar(packet, user, room.type());
  if (room.IsMiniGame()) {
    user.MiniGameRecordOf(room.game_id()).Encode(packet);
  }
  return packet;
}

OutPacket Leave(const uint8_t slot) {
  OutPacket packet = Action(MiniRoomAction::kLeave);
  packet.Encode1(slot);
  return packet;
}

OutPacket Leave(const uint8_t slot,
                const game::constants::MiniRoomLeaveReason reason) {
  OutPacket packet = Leave(slot);
  packet.Encode1(std::to_underlying(reason));
  return packet;
}

OutPacket Avatar(const uint8_t slot, const lonems::user::User& user) {
  OutPacket packet = Action(MiniRoomAction::kAvatar);
  packet.Encode1(slot);
  user.character_data()
      .MakeAvatarLook(user.remote_state().dress_changed)
      .Encode(packet);
  return packet;
}

OutPacket UserChat(const uint8_t slot, const std::string_view name,
                   const std::string_view text) {
  OutPacket packet = Action(MiniRoomAction::kChat);
  packet.Encode1(std::to_underlying(MiniRoomAction::kUserChat));
  packet.Encode1(slot);
  std::string line;
  line.reserve(name.size() + text.size() + 3);
  line.append(name).append(" : ").append(text);
  packet.EncodeStr(line);
  return packet;
}

OutPacket GameMessage(const game::constants::MiniRoomGameMessage type,
                      const std::string_view argument) {
  OutPacket packet = Action(MiniRoomAction::kChat);
  packet.Encode1(std::to_underlying(MiniRoomAction::kGameMessage));
  packet.Encode1(std::to_underlying(type));
  packet.EncodeStr(argument);
  return packet;
}

OutPacket Invite(const game::constants::MiniRoomType type,
                 const std::string_view inviter, const uint32_t sn) {
  OutPacket packet = Action(MiniRoomAction::kInvite);
  packet.Encode1(std::to_underlying(type));
  packet.EncodeStr(inviter);
  packet.Encode4(sn);
  return packet;
}

OutPacket InviteResult(const game::constants::MiniRoomInviteResult result,
                       const std::string_view name) {
  using game::constants::MiniRoomInviteResult;
  OutPacket packet = Action(MiniRoomAction::kInviteResult);
  packet.Encode1(std::to_underlying(result));
  if (result == MiniRoomInviteResult::kSuccess) {
    return packet;
  }
  packet.Encode1(game::constants::kInviteResultNotice);
  switch (result) {
    case MiniRoomInviteResult::kCannotInvite:
    case MiniRoomInviteResult::kRejected:
    case MiniRoomInviteResult::kBlocked:
      packet.EncodeStr(name);
      break;
    default:
      break;
  }
  return packet;
}

OutPacket CheckSsn2Enter(const game::constants::MiniRoomType type,
                         const uint32_t sn) {
  OutPacket packet = Action(MiniRoomAction::kCheckSsn2);
  packet.Encode1(std::to_underlying(MiniRoomAction::kEnter));
  packet.Encode1(std::to_underlying(type));
  packet.Encode1(kSsn2Correct);
  packet.Encode4(sn);
  packet.Encode1(kEnterNoRemoteControl);
  return packet;
}

OutPacket TradePutItem(const uint8_t side, const uint8_t index,
                       const game::item::ItemSlot& item) {
  OutPacket packet = Action(MiniRoomAction::kTrpPutItem);
  packet.Encode1(side);
  packet.Encode1(index);
  game::item::Encode(packet, item);
  return packet;
}

OutPacket TradePutMoney(const uint8_t side, const int64_t money) {
  OutPacket packet = Action(MiniRoomAction::kTrpPutMoney);
  packet.Encode1(side);
  packet.Encode8(static_cast<uint64_t>(money));
  return packet;
}

OutPacket Trade() { return Action(MiniRoomAction::kTrpTrade); }

OutPacket TradeRestraintItem() {
  return Action(MiniRoomAction::kTrpTradeRestraintItem);
}

OutPacket TradeMoneyLimit() {
  return Action(MiniRoomAction::kTrpTradeMoneyLimit);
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

OutPacket MiniGameTieRequest() {
  return Action(MiniRoomAction::kMgrpTieRequest);
}

OutPacket MiniGameTieResult() { return Action(MiniRoomAction::kMgrpTieResult); }

OutPacket MiniGameRetreatRequest() {
  return Action(MiniRoomAction::kMgrpRetreatRequest);
}

OutPacket MiniGameRetreatResult(const bool accepted, const uint8_t removed,
                                const uint8_t next_slot) {
  OutPacket packet = Action(MiniRoomAction::kMgrpRetreatResult);
  packet.Encode1(accepted ? 1 : 0);
  if (accepted) {
    packet.Encode1(removed);
    packet.Encode1(next_slot);
  }
  return packet;
}

OutPacket MiniGameUserReady() { return Action(MiniRoomAction::kMgrpUserReady); }

OutPacket MiniGameUserCancelReady() {
  return Action(MiniRoomAction::kMgrpUserCancelReady);
}

OutPacket OmokUserStart(const uint8_t second_slot) {
  OutPacket packet = Action(MiniRoomAction::kMgrpUserStart);
  packet.Encode1(second_slot);
  return packet;
}

OutPacket MemoryGameUserStart(const uint8_t second_slot,
                              const std::span<const int32_t> faces) {
  OutPacket packet = Action(MiniRoomAction::kMgrpUserStart);
  packet.Encode1(second_slot);
  packet.Encode1(static_cast<uint8_t>(faces.size()));
  for (const int32_t face : faces) {
    packet.Encode4(static_cast<uint32_t>(face));
  }
  return packet;
}

OutPacket MiniGameResult(const game::constants::MiniGameResult result,
                         const uint8_t winner_slot,
                         const std::span<const game::character::MiniGameRecord,
                                         game::constants::kMiniGameMaxUsers>
                             records) {
  OutPacket packet = Action(MiniRoomAction::kMgrpGameResult);
  packet.Encode1(std::to_underlying(result));
  if (result != game::constants::MiniGameResult::kTie) {
    packet.Encode1(winner_slot);
  }
  for (const game::character::MiniGameRecord& record : records) {
    record.Encode(packet);
  }
  return packet;
}

OutPacket MiniGameTimeOver(const uint8_t next_slot) {
  OutPacket packet = Action(MiniRoomAction::kMgrpTimeOver);
  packet.Encode1(next_slot);
  return packet;
}

OutPacket OmokPutStoneChecker(const int32_t x, const int32_t y,
                              const uint8_t stone) {
  OutPacket packet = Action(MiniRoomAction::kOmokPutStoneChecker);
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  packet.Encode1(stone);
  return packet;
}

OutPacket OmokPutStoneCheckerErr(const game::constants::OmokStoneError error) {
  OutPacket packet = Action(MiniRoomAction::kOmokPutStoneCheckerErr);
  packet.Encode1(std::to_underlying(error));
  return packet;
}

OutPacket MemoryTurnUpCardFirst(const uint8_t position) {
  OutPacket packet = Action(MiniRoomAction::kMemoryTurnUpCard);
  packet.Encode1(kTurnUpFirst);
  packet.Encode1(position);
  return packet;
}

OutPacket MemoryTurnUpCardSecond(
    const uint8_t position, const uint8_t first_position, const uint8_t mover,
    const game::mini_room::MemoryCardResult result) {
  OutPacket packet = Action(MiniRoomAction::kMemoryTurnUpCard);
  packet.Encode1(kTurnUpSecond);
  packet.Encode1(position);
  packet.Encode1(first_position);
  packet.Encode1(result == game::mini_room::MemoryCardResult::kMatch
                     ? game::constants::kMiniGameMaxUsers + mover
                     : mover);
  return packet;
}

}  // namespace lonems::net::packets::mini_room

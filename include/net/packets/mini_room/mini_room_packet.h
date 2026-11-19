#ifndef LONEMS_NET_PACKETS_MINI_ROOM_MINI_ROOM_PACKET_H_
#define LONEMS_NET_PACKETS_MINI_ROOM_MINI_ROOM_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/constants/mini_room_constants.h"
#include "game/item/item_slot.h"
#include "game/mini_room/mini_room.h"
#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::character {
struct MiniGameRecord;
}  // namespace lonems::game::character

namespace lonems::net::packets::mini_room {

// The balloon CUserRemote::Init and CUser::OnMiniRoomBalloon 0x1434180 read
void EncodeMiniRoomBalloon(OutPacket& packet,
                           const game::mini_room::MiniRoom* room);

// LP 443 CUser::OnMiniRoomBalloon 0x1434180. A null room removes it
[[nodiscard]] OutPacket UserMiniRoomBalloon(
    uint32_t character_id, const game::mini_room::MiniRoom* room);

// LP 1094/20 type 0. Never while the client has a room open
[[nodiscard]] OutPacket EnterResultRefused(
    game::constants::MiniRoomEnterResult result);

// LP 1094/20, the room as the user in my_slot sees it. slot_users by slot
[[nodiscard]] OutPacket EnterResult(
    const game::mini_room::MiniRoom& room, uint8_t my_slot,
    std::span<const lonems::user::User* const> slot_users, int64_t now);

// LP 1094/19 OnEnterBase 0xAA1E80. The slot must be empty on the client
[[nodiscard]] OutPacket Enter(uint8_t slot, const lonems::user::User& user,
                              const game::mini_room::MiniRoom& room);

// LP 1094/28 OnLeaveBase 0xAA04B0. The slot must be occupied on the client
[[nodiscard]] OutPacket Leave(uint8_t slot,
                              game::constants::MiniRoomLeaveReason reason);
[[nodiscard]] OutPacket Leave(uint8_t slot);

// LP 1094/27 OnAvatar
[[nodiscard]] OutPacket Avatar(uint8_t slot, const lonems::user::User& user);

// LP 1094/24 sub 25: the client splits "name : text" itself
[[nodiscard]] OutPacket UserChat(uint8_t slot, std::string_view name,
                                 std::string_view text);

// LP 1094/24 sub 23, MakeGameMessage 0xAA12C0
[[nodiscard]] OutPacket GameMessage(game::constants::MiniRoomGameMessage type,
                                    std::string_view argument);

// LP 1094/21 OnInviteStatic 0xAA19D0
[[nodiscard]] OutPacket Invite(game::constants::MiniRoomType type,
                               std::string_view inviter, uint32_t sn);

// LP 1094/22 OnInviteResultStatic 0xAA3100, the name for codes that show it
[[nodiscard]] OutPacket InviteResult(
    game::constants::MiniRoomInviteResult result, std::string_view name);

// LP 1094/31 OnCheckSSN2Static 0xAA08F0 accepting a CP 31 for an Enter
[[nodiscard]] OutPacket CheckSsn2Enter(game::constants::MiniRoomType type,
                                       uint32_t sn);

// LP 1094/0 CTradingRoomDlg OnPutItem: side 0 is the receiver's own
[[nodiscard]] OutPacket TradePutItem(uint8_t side, uint8_t index,
                                     const game::item::ItemSlot& item);
// LP 1094/4 OnPutMoney
[[nodiscard]] OutPacket TradePutMoney(uint8_t side, int64_t money);
// LP 1094/8 OnTrade CTradingRoomDlg::OnTrade 0xD98B30: the partner confirmed
[[nodiscard]] OutPacket Trade();
// LP 1094/15 SP 11252
[[nodiscard]] OutPacket TradeRestraintItem();
// LP 1094/32 CTradingRoomDlg::OnTradeMesoLimitNotice 0xD98D70: SP 4773, unlock
[[nodiscard]] OutPacket TradeMoneyLimit();

// LP 1094/77 OnRefresh 0xBB3CA0. unlock clears the exclusive flag
[[nodiscard]] OutPacket ShopRefresh(const game::mini_room::MiniRoom& room,
                                    bool unlock);
// LP 1094/71 OnBuyResult 0xBB5E80. Leaves the exclusive flag set
[[nodiscard]] OutPacket ShopBuyResult(game::constants::ShopBuyResult result);
// LP 1094/78 OnSoldItemResult 0xBB9C30
[[nodiscard]] OutPacket ShopSoldItem(uint8_t index, uint16_t bundles,
                                     std::string_view buyer);
// LP 1094/79 OnMoveItemToInventory 0xBB3E70 for the item list
[[nodiscard]] OutPacket ShopMoveItemToInventory(uint8_t count, uint16_t index);
// LP 1094/86 SP 11252
[[nodiscard]] OutPacket ShopTradeRestraintItem();

// LP 1094/51 OnArrangeItemResult 0x7043B0
[[nodiscard]] OutPacket EntrustedArrangeItem(int64_t money);
// LP 1094/53 OnWithdrawAllResult 0x705670
[[nodiscard]] OutPacket EntrustedWithdrawAll(
    game::constants::WithdrawAllResult result);
// LP 1094/55 OnWithdrawMoneyResult 0x703C50
[[nodiscard]] OutPacket EntrustedWithdrawMoney(int64_t money);
// LP 1094/57 OnVisitListResult 0x707620
[[nodiscard]] OutPacket EntrustedVisitList(
    std::span<const game::mini_room::EntrustedShopVisit> visits, int64_t now);
// LP 1094/58 OnBlackListResult 0x707AC0
[[nodiscard]] OutPacket EntrustedBlackList(std::span<const std::string> names);

// LP 1094/87 to 106 for COmokDlg 0xB8C960 and CMemoryGameDlg 0xA83F00
[[nodiscard]] OutPacket MiniGameTieRequest();
[[nodiscard]] OutPacket MiniGameTieResult();
[[nodiscard]] OutPacket MiniGameRetreatRequest();
[[nodiscard]] OutPacket MiniGameRetreatResult(bool accepted, uint8_t removed,
                                              uint8_t next_slot);
[[nodiscard]] OutPacket MiniGameUserReady();
[[nodiscard]] OutPacket MiniGameUserCancelReady();
[[nodiscard]] OutPacket OmokUserStart(uint8_t second_slot);
[[nodiscard]] OutPacket MemoryGameUserStart(uint8_t second_slot,
                                            std::span<const int32_t> faces);
[[nodiscard]] OutPacket MiniGameResult(
    game::constants::MiniGameResult result, uint8_t winner_slot,
    std::span<const game::character::MiniGameRecord,
              game::constants::kMiniGameMaxUsers> records);
[[nodiscard]] OutPacket MiniGameTimeOver(uint8_t next_slot);
[[nodiscard]] OutPacket OmokPutStoneChecker(int32_t x, int32_t y,
                                            uint8_t stone);
[[nodiscard]] OutPacket OmokPutStoneCheckerErr(
    game::constants::OmokStoneError error);
[[nodiscard]] OutPacket MemoryTurnUpCardFirst(uint8_t position);
[[nodiscard]] OutPacket MemoryTurnUpCardSecond(uint8_t position,
                                               uint8_t first_position,
                                               uint8_t result);

}  // namespace lonems::net::packets::mini_room

#endif  // LONEMS_NET_PACKETS_MINI_ROOM_MINI_ROOM_PACKET_H_

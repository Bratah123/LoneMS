#ifndef LONEMS_GAME_FIELD_POOL_MINI_ROOM_POOL_H_
#define LONEMS_GAME_FIELD_POOL_MINI_ROOM_POOL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "db/entrusted_shop_rows.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/field/object_slots.h"
#include "game/mini_room/mini_room.h"
#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::game::mini_room {

class ShopDirectory;

using MiniRoomClock = std::chrono::steady_clock;

// A Hired Merchant as one write: every row of the store
struct EntrustedShopSnapshot {
  db::EntrustedShopRows rows;
  // Inserts the row first. A second shop of the account fails it
  bool create = false;
  // The shop is empty and closed, so its row goes
  bool remove = false;
};

// The characters and store rows a change must write in one transaction
struct MiniRoomSave {
  uint64_t shard_key = 0;
  std::array<uint32_t, constants::kTradingRoomMaxUsers> character_ids{};
  size_t character_count = 0;
  std::optional<EntrustedShopSnapshot> shop;
};

// CMiniRoomBaseDlg rooms. Every request is answered, refusals included
class MiniRoomPool {
 public:
  explicit MiniRoomPool(field::Field& field) : field_(field) {}
  ~MiniRoomPool();
  MiniRoomPool(const MiniRoomPool&) = delete;
  MiniRoomPool& operator=(const MiniRoomPool&) = delete;
  MiniRoomPool(MiniRoomPool&&) = delete;
  MiniRoomPool& operator=(MiniRoomPool&&) = delete;
  void SetShopDirectory(ShopDirectory* directory);

  [[nodiscard]] MiniRoom* Find(field::ObjectId sn) { return rooms_.Find(sn); }
  [[nodiscard]] const MiniRoom* Find(field::ObjectId sn) const {
    return rooms_.Find(sn);
  }
  [[nodiscard]] std::span<const MiniRoom> rooms() const {
    return rooms_.objects();
  }
  [[nodiscard]] const MiniRoom* FindEntrusted(uint32_t employer_id) const;
  [[nodiscard]] const MiniRoom* FindEntrustedOfAccount(
      uint32_t account_id) const;
  [[nodiscard]] field::Field& field() const { return field_; }
  // A user of this field, or the owner managing a merchant here remotely
  [[nodiscard]] user::User* FindMember(uint32_t character_id) const;
  // The pool of the user's room, a remote owner's too. Drops a stale link
  [[nodiscard]] static MiniRoomPool* Of(user::User& user);

  // CP 321/16 and 17
  void OnCreateTrade(user::User& user);
  void OnCreateMiniGame(user::User& user, MiniRoomType type,
                        const MiniGameCreateRequest& request,
                        MiniRoomClock::time_point now);
  void OnCreateShop(user::User& user, const ShopCreateRequest& request,
                    MiniRoomClock::time_point now);
  static void OnCreateRefused(user::User& user, MiniRoomType type);
  // CP 321/19, and the owner's CP 321/31 wrap of it
  void OnEnter(user::User& user, field::ObjectId sn, std::string_view password,
               MiniRoomClock::time_point now);
  void OnCheckSsn2Enter(user::User& user, field::ObjectId sn);
  // CP 321/19 with the Store Remote Controller, from another field
  void OnRemoteEnter(user::User& user, field::ObjectId sn,
                     MiniRoomClock::time_point now);
  // CP 321/21 and 22
  void OnInvite(user::User& user, uint32_t target_id,
                MiniRoomClock::time_point now);
  void OnInviteResult(user::User& user, field::ObjectId sn, uint8_t code);
  // CP 321/24
  void OnChat(user::User& user, std::string_view text,
              MiniRoomClock::time_point now);
  // CP 321/26: a shop opens. A Hired Merchant's open is written
  [[nodiscard]] std::optional<MiniRoomSave> OnBalloon(
      user::User& user, MiniRoomClock::time_point now);
  // CP 321/28
  void OnLeave(user::User& user);
  void OnMiniGameAction(user::User& user, constants::MiniRoomAction action,
                        bool accepted, MiniRoomClock::time_point now);
  void OnOmokPutStone(user::User& user, int32_t x, int32_t y, uint8_t stone,
                      MiniRoomClock::time_point now);
  void EndMiniGamesForShutdown();
  void UpdateMemoryGameAvatar(const user::User& user) const;
  void OnMemoryTurnUpCard(user::User& user, bool first, uint8_t position,
                          MiniRoomClock::time_point now);

  // Trade, CP 321/0-14
  void OnTradePutItem(user::User& user, const TradePutItemRequest& request,
                      MiniRoomClock::time_point now);
  void OnTradePutMoney(user::User& user, int64_t money,
                       MiniRoomClock::time_point now);
  [[nodiscard]] std::optional<MiniRoomSave> OnTrade(
      user::User& user, std::span<const TradeItemCheck> items,
      MiniRoomClock::time_point now);
  [[nodiscard]] std::optional<MiniRoomSave> OnItemCrc(
      user::User& user, std::span<const TradeItemCheck> items,
      MiniRoomClock::time_point now);

  // Personal Shop and Hired Merchant
  [[nodiscard]] std::optional<MiniRoomSave> OnShopPutItem(
      user::User& user, const ShopPutItemRequest& request,
      MiniRoomClock::time_point now);
  [[nodiscard]] std::optional<MiniRoomSave> OnShopBuyItem(
      user::User& buyer, uint8_t index, uint16_t bundles,
      MiniRoomClock::time_point now);
  [[nodiscard]] std::optional<MiniRoomSave> OnShopMoveItemToInventory(
      user::User& user, uint16_t index, MiniRoomClock::time_point now);
  // A purchase listing is not supported: answered with the unlock
  void OnShopRefused(user::User& user);
  void OnShopBan(user::User& user, uint8_t slot, std::string_view name,
                 constants::MiniRoomLeaveReason reason);
  void OnShopBlackList(user::User& user, std::string_view name, bool add);
  void OnShopSetTitle(user::User& user, std::string_view title);

  // Hired Merchant owner tools
  void OnEntrustedGoOut(user::User& user);
  [[nodiscard]] std::optional<MiniRoomSave> OnEntrustedArrange(
      user::User& user);
  [[nodiscard]] std::optional<MiniRoomSave> OnEntrustedClose(
      user::User& user, MiniRoomClock::time_point now);
  [[nodiscard]] std::optional<MiniRoomSave> OnEntrustedWithdrawMoney(
      user::User& user);
  void OnEntrustedVisitList(user::User& user);
  void OnEntrustedBlackList(user::User& user);

  // Seat = index. Skips CanUseRoom, which refuses Star Planet fields
  [[nodiscard]] std::optional<field::ObjectId> OpenBoardGame(
      MiniRoomType type, std::span<user::User* const> users,
      MiniRoomDetail detail);
  // Takes every seat out of a board game with no packet, then removes it
  void CloseBoardGame(field::ObjectId sn);
  // Field::RemoveUser: a trade cancels, a shop closes, a merchant stays
  void OnUserLeave(user::User& user);
  // A Hired Merchant past its time closes. Its goods wait at Fredrick
  void Update(MiniRoomClock::time_point now);
  [[nodiscard]] bool has_entrusted_shops() const;
  // !closeshop. The store's rows are rewritten closed
  [[nodiscard]] std::optional<MiniRoomSave> CloseEntrustedShop(
      uint32_t employer_id, constants::MiniRoomLeaveReason reason);

 private:
  [[nodiscard]] static bool HasMiniGameDialogConflict(const user::User& user);
  void UpdateEntrustedShops(MiniRoomClock::time_point now);
  void EndMiniGame(MiniRoom& room, constants::MiniGameResult result,
                   uint8_t winner, const user::User* leaver = nullptr);
  void LeaveMiniGame(MiniRoom& room, uint8_t slot,
                     constants::MiniRoomLeaveReason reason, bool tell_self);
  void UpdateMiniGames(MiniRoomClock::time_point now);
  [[nodiscard]] bool StartMemoryGame(MiniRoom& room, MemoryGameRoom& game,
                                     MiniRoomClock::time_point now) const;
  void PassMemoryTurn(MiniRoom& room, MemoryGameRoom& game,
                      MiniRoomClock::time_point now);
  void CancelMiniGameTie(MiniRoom& room, MiniGameRoom& game);
  void OnOmokRetreat(user::User& user, MiniRoom& room, OmokRoom& game,
                     uint8_t slot, constants::MiniRoomAction action,
                     bool accepted, MiniRoomClock::time_point now);
  void PassOmokTurn(MiniRoom& room, MiniRoomClock::time_point now);
  void CancelOmokAsks(MiniRoom& room);
  // The room the user is in and its slot, nullptr after clearing a stale link
  [[nodiscard]] MiniRoom* RoomOf(user::User& user, uint8_t* slot = nullptr);
  [[nodiscard]] user::User* UserAt(const MiniRoom& room, uint8_t slot) const;
  [[nodiscard]] std::array<const user::User*, constants::kShopMaxUsers>
  SlotUsers(const MiniRoom& room) const;
  void SendToRoom(const MiniRoom& room, const net::OutPacket& packet,
                  const user::User* except = nullptr) const;
  static void RefuseEnter(user::User& user,
                          constants::MiniRoomEnterResult result,
                          std::string_view reason);
  [[nodiscard]] bool CanUseRoom(const user::User& user) const;
  [[nodiscard]] static bool CanUseRoomIn(const user::User& user,
                                         const field::Field& field);
  // The owner takes slot 0 of the Hired Merchant, its visitors leave
  void StartManage(MiniRoom& room, user::User& user,
                   MiniRoomClock::time_point now);
  // LP 1094/28 reason 19 (4217) to the remote owner, who left its field
  void EndRemoteManage(user::User& user);
  // Puts the user in the slot and tells the room, after EnterResult
  void Join(MiniRoom& room, user::User& user, uint8_t slot,
            MiniRoomClock::time_point now);
  // Sends the balloon where the room shows it, or removes it
  void UpdateBalloon(const MiniRoom& room) const;
  void RemoveBalloon(const MiniRoom& room) const;
  // Takes the user out of a slot: the others get LP 28, holds are released
  void RemoveFromRoom(MiniRoom& room, uint8_t slot,
                      constants::MiniRoomLeaveReason reason, bool tell_self);
  // Ends the room: every member gets LP 28 with reason, holds are released
  void Destroy(field::ObjectId sn, constants::MiniRoomLeaveReason reason);
  void ReleaseHolds(MiniRoom& room, uint8_t slot);
  // A seat leaves a board game silently: the game sends its own notice
  void LeaveBoardGame(MiniRoom& room, uint8_t slot, user::User& user);

  // Every member but leaver gets LP 28, and holds are released
  void CancelTrade(MiniRoom& room, constants::MiniRoomLeaveReason reason,
                   const user::User* leaver);
  [[nodiscard]] std::optional<MiniRoomSave> CommitTrade(
      MiniRoom& room, MiniRoomClock::time_point now);

  // Unlocks the client after a refused shop request
  static void RefuseShop(user::User& user, const MiniRoom* room,
                         std::string_view reason);
  void SendRefresh(const MiniRoom& room, const user::User* unlock) const;
  [[nodiscard]] bool IsShopTooClose(int16_t x, int16_t y) const;
  [[nodiscard]] std::optional<MiniRoomSave> BuyPersonalShopItem(
      MiniRoom& room, user::User& buyer, uint8_t index, uint16_t bundles);
  [[nodiscard]] std::optional<MiniRoomSave> BuyEntrustedShopItem(
      MiniRoom& room, user::User& buyer, uint8_t index, uint16_t bundles);
  [[nodiscard]] std::optional<MiniRoomSave> OpenEntrustedShop(
      MiniRoom& room, user::User& owner, MiniRoomClock::time_point now);
  [[nodiscard]] EntrustedShopSnapshot SnapshotEntrustedShop(MiniRoom& room);
  void EndManage(MiniRoom& room);
  void RemoveEntrustedShop(MiniRoom& room,
                           constants::MiniRoomLeaveReason reason);

  field::Field& field_;
  ShopDirectory* shop_directory_ = nullptr;
  void PublishShop(const MiniRoom& room) const;
  void UnpublishShop(const MiniRoom& room) const;
  field::ObjectSlots<MiniRoom> rooms_;
  std::vector<std::pair<field::ObjectId, MiniRoomClock::time_point>>
      entrusted_expiry_;
};

[[nodiscard]] db::EntrustedShopRows ToRows(const EntrustedShop& shop,
                                           const MiniRoom& room,
                                           uint8_t channel, int32_t field_id);

// Rows loaded at Fredrick back into a closed shop's memory
[[nodiscard]] EntrustedShop EntrustedShopFromRows(
    const db::EntrustedShopRows& rows);

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_FIELD_POOL_MINI_ROOM_POOL_H_

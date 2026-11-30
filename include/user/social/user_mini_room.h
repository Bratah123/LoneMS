#ifndef LONEMS_USER_SOCIAL_USER_MINI_ROOM_H_
#define LONEMS_USER_SOCIAL_USER_MINI_ROOM_H_

#include <cassert>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/character/character_records.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/field/field_state.h"
#include "game/inventory/inventory.h"
#include "game/mini_room/held_offer.h"
#include "game/mini_room/mini_games/mini_game.h"
#include "game/mini_room/shop/shop.h"
#include "game/mini_room/shop/shop_scanner.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserMiniRoom {
 public:
  explicit UserMiniRoom(User& user);
  UserMiniRoom(const UserMiniRoom&) = delete;
  UserMiniRoom& operator=(const UserMiniRoom&) = delete;
  UserMiniRoom(UserMiniRoom&&) = delete;
  UserMiniRoom& operator=(UserMiniRoom&&) = delete;
  ~UserMiniRoom() = default;

  // Mini room (CMiniRoomBaseDlg). The room lives in the field's pool
  [[nodiscard]] uint32_t mini_room_sn() const { return mini_room_sn_; }
  [[nodiscard]] game::mini_room::ShopScanResults& shop_scanner() {
    return shop_scanner_;
  }
  void set_mini_room_sn(const uint32_t sn) {
    mini_room_sn_ = sn;
    remote_field_.reset();
  }
  // Set while the user manages a Hired Merchant of another field
  [[nodiscard]] const std::optional<game::field::FieldKey>& remote_field()
      const {
    return remote_field_;
  }
  void set_remote_mini_room(const uint32_t sn,
                            const game::field::FieldKey field) {
    mini_room_sn_ = sn;
    remote_field_ = field;
  }
  void set_remote_shop_permit(
      std::optional<game::mini_room::RemoteShopPermit> permit) {
    remote_shop_permit_ = permit;
  }
  [[nodiscard]] const std::optional<game::mini_room::RemoteShopPermit>&
  remote_shop_permit() const {
    return remote_shop_permit_;
  }
  [[nodiscard]] game::character::MiniGameRecord MiniGameRecordOf(
      int32_t game_id) const;
  void AddMiniGameResult(int32_t game_id,
                         game::mini_room::MiniGameOutcome outcome);
  [[nodiscard]] bool mini_room_save_in_flight() const {
    return mini_room_saves_in_flight_ != 0;
  }
  // One spend of the shared room request budget (chat, actions)
  [[nodiscard]] bool TryMiniRoomRequest(
      std::chrono::steady_clock::time_point now);
  // CWvsContext::IsLimitTradeRequest 0x16CC9E0 keeps invites 2 s apart
  [[nodiscard]] bool TryMiniRoomInvite(
      std::chrono::steady_clock::time_point now);
  // Holds units at a main slot for an offer. LP 42 hides them, unlocking
  void HoldItem(game::inventory::InventoryType tab, int16_t position,
                int32_t count);
  // Ends holds and shows the items again in one LP 42
  void ReleaseHeldItems(std::span<const game::mini_room::HeldOffer> offers,
                        bool excl_request_sent);
  // Takes units of a held offer. A part of a stack gets a new serial
  [[nodiscard]] std::optional<game::inventory::InventoryItem> TakeHeldItem(
      const game::mini_room::HeldOffer& offer, int32_t take);
  // Whole items to the lowest empty slots, keeping their serials
  [[nodiscard]] bool PlaceItems(
      std::span<const game::inventory::InventoryItem> items,
      bool excl_request_sent);
  // A CP 140 check that passed, for the CP 321 create that follows
  void set_entrusted_shop_permit(const int16_t position,
                                 const int32_t item_id) {
    entrusted_shop_permit_ = {position, item_id};
  }
  [[nodiscard]] bool TakeEntrustedShopPermit(int16_t position, int32_t item_id);
  // An open Fredrick dialog, null when none
  [[nodiscard]] game::mini_room::StoreBankSession* store_bank() {
    return store_bank_ ? &*store_bank_ : nullptr;
  }
  void set_store_bank(std::optional<game::mini_room::StoreBankSession> bank) {
    store_bank_ = std::move(bank);
  }
  // The edit_seq a joint save covers. Autosave skips the user meanwhile
  [[nodiscard]] uint64_t BeginMiniRoomSave();
  // A failure closes the socket, so the logout save carries memory
  void FinishMiniRoomSave(uint64_t edit_seq, bool committed);
  // The plain resets of User::OnLeaveField
  void OnLeaveField();

  [[nodiscard]] game::mini_room::ShopScanResults& mutable_shop_scanner() {
    return shop_scanner_;
  }
  [[nodiscard]] const std::optional<game::mini_room::StoreBankSession>&
  store_bank_state() const {
    return store_bank_;
  }

 private:
  User& user_;
  uint32_t mini_room_sn_ = 0;
  game::mini_room::ShopScanResults shop_scanner_;
  uint32_t mini_room_saves_in_flight_ = 0;
  std::optional<game::mini_room::StoreBankSession> store_bank_;
  int64_t mini_room_request_budget_ = game::constants::kMiniRoomRequestBurst;
  std::chrono::steady_clock::time_point mini_room_request_refilled_;
  std::chrono::steady_clock::time_point last_mini_room_invite_;
  std::optional<std::pair<int16_t, int32_t>> entrusted_shop_permit_;
  std::optional<game::field::FieldKey> remote_field_;
  std::optional<game::mini_room::RemoteShopPermit> remote_shop_permit_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_SOCIAL_USER_MINI_ROOM_H_

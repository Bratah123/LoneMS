#ifndef LONEMS_USER_INVENTORY_USER_INVENTORY_H_
#define LONEMS_USER_INVENTORY_USER_INVENTORY_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "db/account_rows.h"
#include "game/inventory/bag.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "game/quest/quest_act.h"
#include "game/reward_box/reward_box.h"
#include "net/packets/wvs_context/message_packet.h"
#include "user/user.h"

namespace lonems::game::inventory {
class ItemSnAllocator;
}  // namespace lonems::game::inventory

namespace lonems::net::packets::wvs_context {
class InventoryPickupBatch;
}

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

struct ExchangePoints {
  int32_t maple_point = 0;
  int32_t vote_point = 0;
  int32_t donation_point = 0;
  int32_t nx_credit = 0;
};

// The one item a slot-addressed exchange takes, or only checks when keep
struct ItemSlotTake {
  game::inventory::InventoryType tab = game::inventory::InventoryType::kEquip;
  int16_t position = 0;
  int64_t sn = 0;
  bool keep = false;
};

class UserInventory {
 public:
  explicit UserInventory(User& user);
  UserInventory(const UserInventory&) = delete;
  UserInventory& operator=(const UserInventory&) = delete;
  UserInventory(UserInventory&&) = delete;
  UserInventory& operator=(UserInventory&&) = delete;
  ~UserInventory() = default;

  // Takes a balance the database just saved and shows its Maple Points
  void SetCashBalance(const db::CashBalance& balance);
  [[nodiscard]] bool cash_refresh_pending() const {
    return cash_refresh_pending_;
  }
  void set_cash_refresh_pending(const bool pending) {
    cash_refresh_pending_ = pending;
  }
  bool IncMaplePoint(int32_t amount, bool show_message);

  // False when delta is 0 or the mesos would leave [0, kMaxMoney]
  [[nodiscard]] bool CanIncMoney(int64_t delta) const;
  // False leaves the character unchanged and sends nothing
  [[nodiscard]] bool IncMoney(int64_t delta, bool show_message);

  // Sets the allocator new items take their serial numbers from
  void set_item_sn_allocator(game::inventory::ItemSnAllocator* allocator) {
    item_sn_allocator_ = allocator;
  }
  [[nodiscard]] size_t available_item_sns() const;
  [[nodiscard]] bool SetBitsCase(int32_t item_id);
  // The only inventory writer, one LP 42. Adds take restored items in order
  void ApplyInventoryChange(
      const game::inventory::InventoryChange& change, bool excl_request_sent,
      const game::item::ItemSlot* placed = nullptr,
      std::span<const game::inventory::InventoryItem> restored = {},
      net::packets::wvs_context::InventoryPickupBatch* pickup_batch = nullptr);
  // Where a picked up item would go, nothing changed yet
  [[nodiscard]] std::expected<game::inventory::InventoryChange,
                              game::inventory::InventoryError>
  PlanPickUp(const game::item::ItemSlot& item) const;
  // Applies a PlanPickUp the field kept, then LP 58 and the unlock
  void ApplyPickUp(
      const game::inventory::InventoryChange& change,
      const game::item::ItemSlot& item, bool excl_request_sent = true,
      std::span<const game::inventory::InventoryItem> restored = {},
      net::packets::wvs_context::InventoryPickupBatch* pickup_batch = nullptr);
  // False when the mesos do not fit, with nothing changed
  [[nodiscard]] bool PickUpMoney(int32_t amount, bool excl_request_sent = true);
  // Unlocks the client, with the LP 58 refusal line when one is given
  void RefusePickUp(
      std::optional<net::packets::message::DropPickUpMessageType> message);
  // The pickup message of a runOnPickup item, which never enters a bag
  void PickUpScriptItem(int32_t item_id, bool excl_request_sent);
  // Plans and applies item gains (count > 0) and losses as one change
  [[nodiscard]] std::optional<game::inventory::InventoryError> ExchangeItems(
      std::span<const ItemDelta> items, int64_t money, bool show_effect,
      ExchangePoints points = {});
  // As above, plus the whole unheld, unexpired, unprotected item at take
  [[nodiscard]] std::optional<game::inventory::InventoryError> ExchangeItems(
      const ItemSlotTake& take, std::span<const ItemDelta> items,
      bool show_effect);
  [[nodiscard]] bool TransferDonationPoints(uint8_t destination,
                                            int32_t amount);
  [[nodiscard]] std::optional<game::inventory::InventoryError> CanExchangeItems(
      std::span<const ItemDelta> items) const;
  // For a count the database already has, the client learns it from LP 1107
  void SetInventorySlotCount(game::inventory::InventoryType tab, uint8_t count);
  // Grows a tab up to 96 and sends LP 43, false if it is already full
  [[nodiscard]] bool IncInventorySlotCount(game::inventory::InventoryType tab,
                                           int32_t delta);
  void SetEquipExtExpire(int64_t expire);
  [[nodiscard]] const game::inventory::InventoryItem* FindBaggedCashItem(
      game::inventory::InventoryType tab, int32_t position) const;
  [[nodiscard]] std::expected<game::inventory::InventoryChange,
                              std::string_view>
  PlanCashItemDrop(int32_t item_id, int32_t position, int64_t sn,
                   int32_t count) const;
  // CP 155 with to == 0, always answered. The items taken, or nullopt
  [[nodiscard]] std::optional<game::item::ItemSlot> TakeItemToDrop(
      const game::inventory::ChangeSlotPositionRequest& request,
      std::chrono::steady_clock::time_point now);
  // Always answered. Whether the mesos were taken
  [[nodiscard]] bool TakeMoneyToDrop(int32_t amount,
                                     std::chrono::steady_clock::time_point now);
  void ReturnFailedDrop(const std::optional<game::item::ItemSlot>& item,
                        int32_t meso);
  // CP 155 move, merge, swap, equip or unequip, always answered
  void OnChangeSlotPositionRequest(
      const game::inventory::ChangeSlotPositionRequest& request,
      std::chrono::steady_clock::time_point now);
  // Wears a bag copy, also an unchangeable one WearEquipItem 0x713670 refuses
  [[nodiscard]] bool WearEquip(int32_t item_id);
  // CP 153 gather and CP 154 sort, always answered with LP 42 and LP 82 / 83
  void OnArrangeItemRequest(game::inventory::InventoryType tab,
                            game::inventory::ArrangeOrder order,
                            std::chrono::steady_clock::time_point now);
  // Resends the bag item with its new bag index, then opens the bag window
  void OnBagItemUseRequest(game::inventory::InventoryType tab, int16_t position,
                           int32_t item_id,
                           std::chrono::steady_clock::time_point now);
  // Positions are the wire ones, 0 when the mode sends none
  void OnPopOrPushBagItemRequest(game::inventory::PopOrPushBagMode mode,
                                 game::inventory::InventoryType tab,
                                 int32_t bag_position, int16_t position,
                                 std::chrono::steady_clock::time_point now);
  void OnBagToBagItemRequest(game::inventory::InventoryType tab,
                             int32_t from_bag_position, int32_t to_bag_position,
                             std::chrono::steady_clock::time_point now);
  void OnPourInBagToBagRequest(game::inventory::InventoryType tab,
                               int32_t receive_bag_index,
                               int32_t send_bag_index,
                               std::chrono::steady_clock::time_point now);
  // LP 42 op 10 applied: the BagData record goes with its bag item
  void CloseBag(game::inventory::InventoryType tab, uint8_t bag_index);

  // Locker moves the client applies itself, so no LP 42. Returns the new SN
  [[nodiscard]] std::optional<int64_t> PlaceCashItem(
      game::inventory::InventoryType tab, int16_t position,
      game::item::ItemSlot item);
  [[nodiscard]] std::optional<game::inventory::InventoryItem> TakeCashItem(
      game::inventory::InventoryType tab, int64_t cash_item_sn);
  void RestoreCashItem(game::inventory::InventoryType tab,
                       game::inventory::InventoryItem item);
  // A unique serial number for a row written before the reply, such as a charge
  [[nodiscard]] std::optional<int64_t> TakeSerialNumber();

  // The CWvsContext+31840 reward box list, loaded on entering a channel
  [[nodiscard]] const game::reward_box::RewardBox& reward_box() const {
    return reward_box_;
  }
  [[nodiscard]] game::reward_box::RewardBox& mutable_reward_box() {
    return reward_box_;
  }
  // Set by the channel the user entered, unset in the cash shop
  void set_reward_box_giver(game::reward_box::RewardBoxGiver* giver) {
    reward_box_giver_ = giver;
  }
  // Stores the reward and shows it. Why it is refused, nullopt once queued
  [[nodiscard]] std::optional<std::string_view> GiveRewardBox(
      game::reward_box::RewardBoxItem item,
      std::optional<game::reward_box::DojangRankingGift> ranking_gift =
          std::nullopt);
  // Replaces the equip at the position with an edit of itself, one LP 42
  [[nodiscard]] bool ReplaceEquip(int16_t equip_position,
                                  const game::item::ItemSlotEquip& updated);
  // A new equip worn in place of its body part's item, which is destroyed
  [[nodiscard]] bool WearNewEquip(int32_t item_id);
  void SendItemEffect(std::span<const game::quest::QuestActItemDelta> items);
  void ExpireGeneralItems(int64_t now_unix_millis);
  void ScheduleGeneralItemExpiryCheck() { next_general_item_expiry_check_ = 0; }

  [[nodiscard]] game::inventory::ItemSnAllocator*& mutable_item_sn_allocator() {
    return item_sn_allocator_;
  }

 private:
  User& user_;
  bool cash_refresh_pending_ = false;
  [[nodiscard]] bool ApplyPointCharges(std::span<const db::CashCharge> charges);
  [[nodiscard]] std::optional<game::inventory::InventoryError> FinishExchange(
      game::inventory::PlanBuilder& builder, std::span<const ItemDelta> items,
      game::quest::QuestActItemDelta taken, int64_t money, bool show_effect,
      ExchangePoints points);
  // A move's newly worn equips: equipTradeBlock binds and the trait EXP
  void ApplyFirstEquip(const game::inventory::InventoryChange& moved);
  // CP 155's move after its rate limit, answered with LP 42 either way
  [[nodiscard]] bool MoveSlotPosition(
      const game::inventory::ChangeSlotPositionRequest& request);
  // WearEquipItem 0x713670's BasicStat::SetFrom totals without left_out
  [[nodiscard]] game::inventory::EquipStatTotals EquipCheckTotals(
      const game::inventory::LeftOutEquips& left_out, int64_t now) const;
  std::chrono::steady_clock::time_point last_change_slot_position_;
  std::chrono::steady_clock::time_point last_arrange_item_;
  std::chrono::steady_clock::time_point last_bag_request_;
  game::inventory::ItemSnAllocator* item_sn_allocator_ = nullptr;
  int64_t next_general_item_expiry_check_ = 0;
  game::reward_box::RewardBox reward_box_;
  game::reward_box::RewardBoxGiver* reward_box_giver_ = nullptr;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_INVENTORY_USER_INVENTORY_H_

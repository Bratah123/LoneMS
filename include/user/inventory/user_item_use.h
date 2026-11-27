#ifndef LONEMS_USER_INVENTORY_USER_ITEM_USE_H_
#define LONEMS_USER_INVENTORY_USER_ITEM_USE_H_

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

#include "game/item/item_mixer.h"
#include "game/item/lottery_item.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::game::shop {
class ShopInfo;
}  // namespace lonems::game::shop

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserItemUse {
 public:
  explicit UserItemUse(User& user);
  UserItemUse(const UserItemUse&) = delete;
  UserItemUse& operator=(const UserItemUse&) = delete;
  UserItemUse(UserItemUse&&) = delete;
  UserItemUse& operator=(UserItemUse&&) = delete;
  ~UserItemUse() = default;
  [[nodiscard]] const std::optional<game::item::PendingLottery>&
  pending_lottery() const {
    return pending_lottery_;
  }
  void set_pending_lottery(std::optional<game::item::PendingLottery> pending) {
    pending_lottery_ = std::move(pending);
  }
  [[nodiscard]] std::optional<game::item::PendingLottery>
  take_pending_lottery() {
    return std::exchange(pending_lottery_, std::nullopt);
  }
  // Always answers LP 72 so the client unlocks
  void OnSkillLearnItemUseRequest(int16_t position, int32_t item_id);
  void OnMixerRequest(const game::item::MixerRequest& request,
                      const game::shop::ShopInfo& shops);
  void OpenLotteryBook(int16_t position, int32_t item_id);
  // CP 180 or CP 172 type 78. Always answers LP 73 so the client unlocks
  void OnSkillResetItemUseRequest(int16_t position, int32_t item_id);
  // CP 181 or CP 172 type 110. Always answers LP 74 so the client unlocks
  void OnAbilityResetItemUseRequest(int16_t position, int32_t item_id);
  // CP 182 or CP 172 type 23. Always answers LP 44 so the client unlocks
  void OnAbilityChangeItemUseRequest(int16_t position, int32_t item_id,
                                     uint64_t to, uint64_t from);
  // Always answers LP 49 so the client unlocks
  void OnSkillChangeItemUseRequest(int16_t position, int32_t item_id,
                                   int32_t to_skill, int32_t from_skill);
  // LP 61 with the list on a change
  void OnMapTransferRequest(bool add, uint8_t client_type, int32_t field_id,
                            std::chrono::steady_clock::time_point now);
  // The item stays, it lasts its period
  void OnADBoardItemUse(int16_t position, int32_t item_id,
                        std::string_view message,
                        std::chrono::steady_clock::time_point now);
  // Refusals leave the item, the exclusive lock is answered
  void OnWeatherItemUse(int16_t position, int32_t item_id,
                        std::string_view message,
                        std::chrono::steady_clock::time_point now);
  // CP 114, sent by CUserLocal::HandleLButtonClk 0x1509826 on the board
  void OnADBoardClose();
  // CUserLocal::Init 0x152E232 redraws CWvsContext's board on a channel change
  [[nodiscard]] std::string TakeADBoard() {
    return std::exchange(user_.mutable_remote_state().ad_board, {});
  }
  void RestoreADBoard(std::string message) {
    user_.mutable_remote_state().ad_board = std::move(message);
  }
  // The field to warp to, or nullopt after the LP 61 refusal
  [[nodiscard]] std::optional<int32_t> OnHyperTeleportRockUse(
      int16_t position, std::optional<int32_t> target_field, bool by_name,
      std::chrono::steady_clock::time_point now);
  // Trades a 553 box for one of its Item.wz reward lines
  void OnRewardBoxCashItemUse(int16_t position, int32_t item_id);
  // CUIKarmaDlg::_SendConsumeCashItemUseRequest 0x10438E0: Scissors of Karma
  void OnKarmaScissorsUse(int16_t position, int32_t item_id,
                          uint32_t target_tab, uint32_t target_position);
  // CP 194's refusal, nullopt when the coupon may raise the character slots
  [[nodiscard]] std::optional<std::string_view> CheckCharSlotIncItemUse(
      int16_t position, int32_t item_id) const;
  // CP 172 megaphones: false when no unexpired one is at the cash position
  [[nodiscard]] bool HasSpeakerItem(int16_t position, int32_t item_id) const;
  // Takes one and unlocks the client either way. False when it was not there
  bool TakeSpeakerItem(int16_t position, int32_t item_id);
  // Uses one of item_id at position, in the Consume or Cash tab
  [[nodiscard]] bool UseResetItem(int16_t position, int32_t item_id);
  // Refusals answer LP 42 with byte 1. A meso pouch may return a notice
  std::optional<std::string> OnStatChangeItemUseRequest(
      int16_t position, int32_t item_id,
      std::chrono::steady_clock::time_point now);
  bool ApplyStatChangeItemEffect(int32_t item_id,
                                 std::chrono::steady_clock::time_point now);
  [[nodiscard]] bool BuyItemBuff(int32_t item_id, int32_t price,
                                 std::chrono::steady_clock::time_point now);
  // Always answered by LP 42. The field to warp to, or nullopt
  [[nodiscard]] std::optional<int32_t> OnPortalScrollUse(
      int16_t position, int32_t item_id,
      std::chrono::steady_clock::time_point now);
  // Always answered. A catch swaps the item for its create item
  void OnBridleItemUse(int16_t position, int32_t item_id, uint32_t mob_id,
                       std::chrono::steady_clock::time_point now);
  // CP 166 box items. Why the request is refused, or nullopt to run the script
  [[nodiscard]] std::optional<std::string_view> CheckScriptItemUse(
      int16_t position, int32_t item_id,
      std::chrono::steady_clock::time_point now);
  // exclusive: a lucky item's set on the weapons, LP 42 every path
  void OnLuckyItemUseRequest(int16_t position, int16_t equip_position,
                             std::chrono::steady_clock::time_point now);

  void BlockConsumablesUntil(std::chrono::steady_clock::time_point until) {
    consumables_blocked_until_ = std::max(consumables_blocked_until_, until);
  }
  [[nodiscard]] bool AreConsumablesBlocked(
      const std::chrono::steady_clock::time_point now) const {
    return now < consumables_blocked_until_;
  }

 private:
  // An Imp fruit, diamond or meso pouch: one reward line by prob
  std::optional<std::string> OpenItemPotRewardPouch(int16_t position,
                                                    int32_t item_id);
  [[nodiscard]] std::optional<std::string_view> CheckStatChangeItem(
      int32_t item_id, std::chrono::steady_clock::time_point now) const;
  User& user_;
  struct MixerSelection {
    std::array<int64_t, 3> serials;
    std::array<game::item::MixerSlot, 3> slots;
    bool operator==(const MixerSelection&) const = default;
  };
  std::optional<MixerSelection> mixer_selection_;
  std::optional<game::item::PendingLottery> pending_lottery_;
  std::chrono::steady_clock::time_point last_ad_board_open_;
  std::chrono::steady_clock::time_point last_stat_change_item_use_;
  std::chrono::steady_clock::time_point last_portal_scroll_use_;
  std::chrono::steady_clock::time_point last_script_item_use_;
  std::chrono::steady_clock::time_point last_consume_item_use_;
  std::chrono::steady_clock::time_point consumables_blocked_until_;
  std::chrono::steady_clock::time_point last_map_transfer_request_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_INVENTORY_USER_ITEM_USE_H_

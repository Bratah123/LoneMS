#include "game/item/piece_item.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/piece_item_info.h"

namespace lonems::game::item {

namespace {

// Above the two v162.4 entries of four pieces each, plus the reward
constexpr size_t kMaxPieceExchangeItems = 16;

constexpr user::UserActivities kPieceExchangeBlockers{
    user::UserActivity::kConversation,   user::UserActivity::kShop,
    user::UserActivity::kTrunk,          user::UserActivity::kTrunkMove,
    user::UserActivity::kMiniRoom,       user::UserActivity::kMiniRoomSave,
    user::UserActivity::kRewardBoxClaim, user::UserActivity::kStoreBank,
    user::UserActivity::kGachapon};

}  // namespace

bool ExchangePieceItems(user::User& user, const int32_t reward_item_id) {
  const wz::PieceItem* entry = wz::PieceItemInfo::Get().Find(reward_item_id);
  if (entry == nullptr ||
      entry->piece_item_ids.size() + 1 > kMaxPieceExchangeItems) {
    return false;
  }
  if (user.dead() || user.field() == nullptr ||
      user.Busy(kPieceExchangeBlockers)) {
    return false;
  }
  std::array<user::ItemDelta, kMaxPieceExchangeItems> deltas{};
  size_t count = 0;
  for (const int32_t piece : entry->piece_item_ids) {
    if (inventory::GetItemCount(user.character_data(), piece) <= 0) {
      return false;
    }
    deltas[count++] = {.item_id = piece, .count = -1};
  }
  deltas[count++] = {.item_id = reward_item_id, .count = 1};
  if (const std::optional<inventory::InventoryError> error =
          user.inventory().ExchangeItems(std::span(deltas).first(count), 0,
                                         false)) {
    util::LogDebug("[Item] {} piece reward {} refused by the inventory",
                   user.character_id(), reward_item_id);
    return false;
  }
  util::LogInfo("[Item] {} exchanged {} pieces for {}", user.character_id(),
                entry->piece_item_ids.size(), reward_item_id);
  return true;
}

}  // namespace lonems::game::item

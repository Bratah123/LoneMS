#include "user/social/user_mini_room.h"

#include <algorithm>
#include <chrono>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "net/client_socket.h"
#include "user/inventory/user_inventory.h"
#include "user/migration/user_save.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rate_limit.h"
#include "util/time.h"

namespace lonems::user {

namespace {

using util::TakeRequestBudget;

}  // namespace

bool UserMiniRoom::TryMiniRoomRequest(
    const std::chrono::steady_clock::time_point now) {
  return TakeRequestBudget(
      {.burst = game::constants::kMiniRoomRequestBurst,
       .refill_per_second = game::constants::kMiniRoomRequestRefillPerSecond},
      mini_room_request_budget_, mini_room_request_refilled_, now);
}

game::character::MiniGameRecord UserMiniRoom::MiniGameRecordOf(
    const int32_t game_id) const {
  using game::character::MiniGameRecord;
  const auto& records = user_.character_data().records().mini_game_records;
  const auto it = std::ranges::find(records, game_id, &MiniGameRecord::game_id);
  return it == records.end() ? MiniGameRecord{.game_id = game_id} : *it;
}

void UserMiniRoom::AddMiniGameResult(
    const int32_t game_id, const game::mini_room::MiniGameOutcome outcome) {
  using game::character::MiniGameRecord;
  using game::mini_room::MiniGameOutcome;
  auto& records =
      user_.mutable_character_data().mutable_records().mini_game_records;
  const auto it = std::ranges::find(records, game_id, &MiniGameRecord::game_id);
  MiniGameRecord& record =
      it == records.end()
          ? records.emplace_back(MiniGameRecord{.game_id = game_id})
          : *it;
  const auto add = [](int32_t& value, const int32_t amount) {
    value = util::ClampToInt32(static_cast<int64_t>(value) + amount);
  };
  switch (outcome) {
    case MiniGameOutcome::kWin:
      add(record.win, 1);
      add(record.score, game::constants::kMiniGameWinScore);
      break;
    case MiniGameOutcome::kDraw:
      add(record.draw, 1);
      add(record.score, game::constants::kMiniGameDrawScore);
      break;
    case MiniGameOutcome::kLose:
      add(record.lose, 1);
      break;
  }
  user_.MarkDirty();
}

bool UserMiniRoom::TryMiniRoomInvite(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_mini_room_invite_ < game::constants::kMiniRoomInviteInterval) {
    return false;
  }
  last_mini_room_invite_ = now;
  return true;
}

void UserMiniRoom::HoldItem(const game::inventory::InventoryType tab,
                            const int16_t position, const int32_t count) {
  using game::inventory::InventoryOperationType;
  game::inventory::Inventory& inventory =
      user_.mutable_character_data().mutable_inventory(tab);
  const game::inventory::InventoryItem* slot = inventory.Find(position);
  if (slot == nullptr) {
    user_.inventory().ApplyInventoryChange({}, true);
    return;
  }
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot->item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  inventory.Hold(position, count);
  game::inventory::InventoryChange change;
  std::ignore = change.Push(
      {.type = count < number ? InventoryOperationType::kUpdateQuantity
                              : InventoryOperationType::kRemove,
       .tab = tab,
       .position = position,
       .value = number - count,
       .client_only = true});
  user_.inventory().ApplyInventoryChange(change, true);
}

void UserMiniRoom::ReleaseHeldItems(
    const std::span<const game::mini_room::HeldOffer> offers,
    const bool excl_request_sent) {
  using game::inventory::InventoryOperationType;
  game::inventory::InventoryChange change;
  for (const game::mini_room::HeldOffer& offer : offers) {
    game::inventory::Inventory& inventory =
        user_.mutable_character_data().mutable_inventory(offer.tab);
    if (inventory.held(offer.position) == 0) {
      continue;
    }
    inventory.Release(offer.position);
    const game::inventory::InventoryItem* slot = inventory.Find(offer.position);
    if (slot == nullptr) {
      continue;
    }
    const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot->item);
    const int32_t number = bundle != nullptr ? bundle->number : 1;
    std::ignore = change.Push(
        {.type = offer.count < number ? InventoryOperationType::kUpdateQuantity
                                      : InventoryOperationType::kAdd,
         .tab = offer.tab,
         .position = offer.position,
         .value = number,
         .item_id = offer.item_id,
         .client_only = true});
  }
  if (!change.empty() || excl_request_sent) {
    user_.inventory().ApplyInventoryChange(change, excl_request_sent);
  }
}

std::optional<game::inventory::InventoryItem> UserMiniRoom::TakeHeldItem(
    const game::mini_room::HeldOffer& offer, const int32_t take) {
  if (!game::mini_room::IsOfferIntact(user_.character_data(), offer,
                                      util::NowUnixMillis())) {
    return std::nullopt;
  }
  game::inventory::Inventory& inventory =
      user_.mutable_character_data().mutable_inventory(offer.tab);
  game::inventory::InventoryItem stored = *inventory.Find(offer.position);
  auto* bundle = std::get_if<game::item::ItemSlotBundle>(&stored.item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  if (take <= 0 || take > offer.count) {
    return std::nullopt;
  }
  if (take >= number) {
    inventory.Remove(offer.position);
    user_.MarkDirty();
    return stored;
  }
  const std::optional<int64_t> sn = user_.inventory().TakeSerialNumber();
  if (!sn) {
    return std::nullopt;
  }
  game::inventory::InventoryItem rest = stored;
  std::get<game::item::ItemSlotBundle>(rest.item).number =
      static_cast<uint16_t>(number - take);
  inventory.Put(std::move(rest));
  if (offer.count > take) {
    inventory.Hold(offer.position, offer.count - take);
  } else {
    inventory.Release(offer.position);
  }
  stored.sn = *sn;
  bundle->sn = *sn;
  bundle->number = static_cast<uint16_t>(take);
  user_.MarkDirty();
  return stored;
}

bool UserMiniRoom::PlaceItems(
    const std::span<const game::inventory::InventoryItem> items,
    const bool excl_request_sent) {
  std::vector<game::item::ItemSlot> slots;
  slots.reserve(items.size());
  for (const game::inventory::InventoryItem& item : items) {
    slots.push_back(item.item);
  }
  const auto change =
      game::inventory::PlanPlaceMany(user_.character_data(), slots);
  if (!change) {
    return false;
  }
  user_.inventory().ApplyInventoryChange(*change, excl_request_sent, nullptr,
                                         items);
  return true;
}

bool UserMiniRoom::TakeEntrustedShopPermit(const int16_t position,
                                           const int32_t item_id) {
  const bool matches = entrusted_shop_permit_ &&
                       entrusted_shop_permit_->first == position &&
                       entrusted_shop_permit_->second == item_id;
  entrusted_shop_permit_.reset();
  return matches;
}

uint64_t UserMiniRoom::BeginMiniRoomSave() {
  ++mini_room_saves_in_flight_;
  return user_.save().BeginSave();
}

void UserMiniRoom::FinishMiniRoomSave(const uint64_t edit_seq,
                                      const bool committed) {
  if (mini_room_saves_in_flight_ != 0) {
    --mini_room_saves_in_flight_;
  }
  user_.save().FinishSave(edit_seq, committed);
  if (committed) {
    return;
  }
  util::LogError("[MiniRoom] {} lost a save, closing so logout carries it",
                 user_.character_id());
  user_.socket().Close();
}

namespace {}  // namespace

void UserMiniRoom::OnLeaveField() {
  // A withdraw-all in flight keeps it, so the goods cannot be taken twice
  if (store_bank_ && !store_bank_->get_all_in_flight) {
    store_bank_.reset();
  }
  remote_shop_permit_.reset();
}

UserMiniRoom::UserMiniRoom(User& user) : user_(user) {}

}  // namespace lonems::user

#include "world/trunk/trunk.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <variant>

#include "db/character_repository.h"
#include "game/character/character_data.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/item/trunk_constants.h"
#include "game/donor/clone_item.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "util/log.h"
#include "wz/item_info.h"

namespace lonems::world::trunk {

namespace {

using game::constants::kTrunkItemTypeCount;
using game::constants::TrunkResult;
using game::inventory::InventoryItem;
using game::inventory::InventoryType;
using game::item::IsBinded;
using game::item::IsOpenBagWithItems;
using game::item::IsStorable;
using game::item::SetStorable;

[[nodiscard]] size_t TypeIndex(const uint8_t type) { return type - size_t{1}; }

[[nodiscard]] std::expected<TrunkPutPlan, TrunkRefusal> RefusePut(
    const TrunkResult result, const std::string_view reason) {
  return std::unexpected(TrunkRefusal{.result = result, .reason = reason});
}

[[nodiscard]] std::expected<TrunkGetPlan, TrunkRefusal> RefuseGet(
    const TrunkResult result, const std::string_view reason) {
  return std::unexpected(TrunkRefusal{.result = result, .reason = reason});
}

}  // namespace

db::TrunkRows ToRows(const TrunkSnapshot& snapshot) {
  db::TrunkRows rows{.account_id = snapshot.account_id,
                     .world_id = snapshot.world_id,
                     .slot_count = 0,
                     .money = snapshot.money,
                     .save_seq = snapshot.save_seq,
                     .items = {}};
  for (size_t index = 0; index < kTrunkItemTypeCount; ++index) {
    const auto type = static_cast<InventoryType>(index + 1);
    int16_t position = 0;
    for (InventoryItem item : snapshot.items[index]) {
      item.position = position++;
      rows.items.push_back(game::character::MakeItemRow(0, type, item));
    }
  }
  return rows;
}

Trunk::Trunk(const db::TrunkRows& rows)
    : account_id_(rows.account_id),
      world_id_(rows.world_id),
      slot_count_(rows.slot_count),
      money_(rows.money),
      save_seq_(rows.save_seq) {
  for (const db::Item& row : rows.items) {
    if (row.inventory_type == 0 || row.inventory_type > kTrunkItemTypeCount) {
      util::LogError("[Trunk] Item {} of account {} has type {}.", row.sn,
                     account_id_, row.inventory_type);
      continue;
    }
    items_[TypeIndex(row.inventory_type)].push_back(
        game::character::MakeInventoryItem(row));
  }
}

size_t Trunk::item_count() const {
  size_t count = 0;
  for (const auto& list : items_) {
    count += list.size();
  }
  return count;
}

std::span<const InventoryItem> Trunk::items(const uint8_t type) const {
  return items_[TypeIndex(type)];
}

void Trunk::Add(const uint8_t type, InventoryItem item) {
  items_[TypeIndex(type)].push_back(std::move(item));
}

void Trunk::Remove(const uint8_t type, const size_t index) {
  auto& list = items_[TypeIndex(type)];
  list.erase(list.begin() + static_cast<ptrdiff_t>(index));
}

void Trunk::Sort() {
  for (auto& list : items_) {
    std::ranges::sort(list, {}, [](const InventoryItem& item) {
      return std::tuple(game::item::Base(item.item).item_id, item.sn);
    });
  }
}

TrunkSnapshot Trunk::Snapshot() {
  return TrunkSnapshot{.account_id = account_id_,
                       .world_id = world_id_,
                       .money = money_,
                       .save_seq = ++save_seq_,
                       .items = items_};
}

bool IsTrunkBlocked(const game::item::ItemSlot& item,
                    const game::character::CharacterData& character) {
  const game::item::ItemSlotBase& base = game::item::Base(item);
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(base.item_id);
  if (source == nullptr || source->cash() != 0 || base.IsCashItem()) {
    return true;
  }
  const bool trade_blocked = IsBinded(item) || source->trade_block() != 0;
  if ((source->quest() != 0 || trade_blocked) && !IsStorable(item)) {
    return true;
  }
  return IsOpenBagWithItems(item, character);
}

std::expected<TrunkPutPlan, TrunkRefusal> PlanTrunkPut(
    const game::character::CharacterData& character, const Trunk& trunk,
    const TrunkPutRequest& request, const int64_t cost,
    const size_t sns_available, const int64_t now) {
  const std::optional<InventoryType> tab =
      game::item::GetInventoryType(request.item_id);
  if (!tab || request.slot <= 0) {
    return RefusePut(TrunkResult::kPutIncorrectRequest, "bad slot or item");
  }
  const InventoryItem* slot = character.inventory(*tab).Find(request.slot);
  if (slot == nullptr ||
      game::item::Base(slot->item).item_id != request.item_id) {
    return RefusePut(TrunkResult::kPutIncorrectRequest, "no such item");
  }
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot->item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  const int32_t count = request.count;
  const bool singly = game::item::IsTreatSingly(request.item_id);
  if (singly ? count != 1 : count < 1 || count > number) {
    return RefusePut(TrunkResult::kPutIncorrectRequest, "bad count");
  }
  if (IsTrunkBlocked(slot->item, character) ||
      game::donor::IsCloneSoda(*slot)) {
    return RefusePut(TrunkResult::kPutIncorrectRequest, "blocked item");
  }
  if (request.item_id == game::item::kGreedPendant) {
    const auto* equip = std::get_if<game::item::ItemSlotEquip>(&slot->item);
    if (equip == nullptr ||
        !equip->HasAttribute(game::item::kAccountShareTagAttribute)) {
      return RefusePut(TrunkResult::kPutIncorrectRequest,
                       "Greed Pendant needs Vega's scissors");
    }
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(request.item_id);
  const bool sharable_once = source != nullptr && source->sharable_once() != 0;
  if (sharable_once && IsStorable(slot->item)) {
    return RefusePut(TrunkResult::kPutIncorrectRequest, "already shared");
  }
  if (!trunk.HasFreeSlot()) {
    return RefusePut(TrunkResult::kPutNoSpace, "the trunk is full");
  }
  if (cost > character.character_stat().money) {
    return RefusePut(TrunkResult::kPutNoMoney, "not enough money");
  }
  const int32_t moved = singly ? number : count;
  const bool split = moved < number;
  if (split && sns_available == 0) {
    return RefusePut(TrunkResult::kPutUnknown, "no serial left");
  }
  auto change = game::inventory::PlanRemoveAt(character, *tab, request.slot,
                                              request.item_id, moved, now);
  if (!change) {
    return RefusePut(TrunkResult::kPutIncorrectRequest, "cannot remove");
  }
  TrunkPutPlan plan{.change = *change,
                    .item = *slot,
                    .split = split,
                    .type = std::to_underlying(*tab)};
  if (auto* stored = std::get_if<game::item::ItemSlotBundle>(&plan.item.item)) {
    stored->number = static_cast<uint16_t>(moved);
  }
  if (sharable_once) {
    SetStorable(plan.item.item, true);
  }
  if (request.item_id == game::item::kGreedPendant) {
    std::get<game::item::ItemSlotEquip>(plan.item.item).item.attribute &=
        ~game::item::kAccountShareTagAttribute;
  }
  return plan;
}

std::expected<TrunkGetPlan, TrunkRefusal> PlanTrunkGet(
    const game::character::CharacterData& character, const Trunk& trunk,
    const uint8_t type, const uint8_t index, const int64_t cost,
    const size_t sns_available, const int64_t now) {
  if (type == 0 || type > kTrunkItemTypeCount ||
      index >= trunk.items(type).size()) {
    return RefuseGet(TrunkResult::kGetUnknown, "bad type or index");
  }
  InventoryItem item = trunk.items(type)[index];
  if (IsTrunkBlocked(item.item, character)) {
    return RefuseGet(TrunkResult::kGetUnknown, "blocked item");
  }
  const int32_t item_id = game::item::Base(item.item).item_id;
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (game::item::IsOnlyItem(*source) &&
      game::inventory::GetItemCount(character, item_id) > 0) {
    return RefuseGet(TrunkResult::kGetHavingOnlyItem, "only item");
  }
  const int64_t date_expire = game::item::Base(item.item).date_expire;
  const bool expired = game::item::Base(item.item).IsExpired(now);
  const int64_t charged = expired ? 0 : cost;
  if (charged > character.character_stat().money) {
    return RefuseGet(TrunkResult::kGetNoMoney, "not enough money");
  }
  if (source->sharable_once() == 0) {
    SetStorable(item.item, false);
  }
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&item.item);
  auto change = bundle != nullptr && game::item::CanMergeBundle(
                                         *bundle, item_id, date_expire)
                    ? [&] {
                        game::inventory::PlanBuilder builder(character);
                        builder.Add(item_id, bundle->number, date_expire);
                        return builder.Finish(sns_available);
                      }()
                    : game::inventory::PlanPlace(character, item.item);
  if (!change) {
    return RefuseGet(TrunkResult::kGetUnknown, "no space");
  }
  return TrunkGetPlan{
      .change = *change, .item = std::move(item), .cost = charged};
}

std::expected<int64_t, TrunkRefusal> PlanTrunkMoney(
    const int64_t character_money, const int64_t trunk_money,
    const int64_t amount) {
  const auto refuse = [](const TrunkResult result,
                         const std::string_view reason) {
    return std::unexpected(TrunkRefusal{.result = result, .reason = reason});
  };
  if (amount == 0 || amount == std::numeric_limits<int64_t>::min()) {
    return refuse(TrunkResult::kMoneyUnknown, "bad amount");
  }
  if (amount > 0) {
    if (amount > trunk_money) {
      return refuse(TrunkResult::kMoneyUnknown, "the trunk has less");
    }
    if (amount > game::constants::kMaxMoney - character_money) {
      return refuse(TrunkResult::kBlockFunction, "the character is full");
    }
    return amount;
  }
  const int64_t stored = -amount;
  if (stored > character_money) {
    return refuse(TrunkResult::kPutNoMoney, "the character has less");
  }
  if (stored > game::constants::kMaxMoney - trunk_money) {
    return refuse(TrunkResult::kBlockFunction, "the trunk is full");
  }
  return amount;
}

}  // namespace lonems::world::trunk

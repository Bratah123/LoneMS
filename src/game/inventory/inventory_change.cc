#include "game/inventory/inventory_change.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/instance/commerce_constants.h"
#include "game/constants/item/item_constants.h"
#include "game/constants/mob/monster_book_constants.h"
#include "game/donor/clone_item.h"
#include "game/evolving/evolving_system.h"
#include "game/inventory/bag.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/quest/quest_demand.h"
#include "util/time.h"
#include "wz/item_info.h"

namespace lonems::game::inventory {

namespace {

struct InventorySearchRange {
  int16_t first = 0;
  int16_t last = 0;
};

}  // namespace

bool InventoryChange::Push(const InventoryOperation& operation) {
  if (count_ == operations_.size()) {
    return false;
  }
  operations_[count_++] = operation;
  if (operation.type == InventoryOperationType::kAdd) {
    ++new_item_count_;
  }
  // 0x170906B sets the trailer flag for a move, 0x1709524 for a removal
  if (operation.tab == InventoryType::kEquip &&
      ((operation.type == InventoryOperationType::kMove &&
        (operation.position < 0 || operation.value < 0)) ||
       (operation.type == InventoryOperationType::kRemove &&
        operation.position < 0))) {
    touches_equipped_ = true;
  }
  return true;
}

void PlanBuilder::Remove(const int32_t item_id, const int32_t count) {
  if (count <= 0 || !item::GetInventoryType(item_id)) {
    error_ = error_.value_or(InventoryError::kInvalidCount);
    return;
  }
  if (remove_count_ == removes_.size()) {
    error_ = error_.value_or(InventoryError::kTooManyOperations);
    return;
  }
  removes_[remove_count_++] = {
      .item_id = item_id, .count = count, .date_expire = 0};
}

void PlanBuilder::RemoveAt(const InventoryType tab, const int16_t position,
                           const int32_t item_id, const int32_t count) {
  if (item::GetInventoryType(item_id) != tab || position < 1) {
    error_ = error_.value_or(InventoryError::kInvalidPosition);
    return;
  }
  Remove(item_id, count);
  if (!error_) {
    removes_[remove_count_ - 1].position = position;
  }
}

void PlanBuilder::Add(const int32_t item_id, const int32_t count,
                      const int64_t date_expire) {
  if (count <= 0 || !item::GetInventoryType(item_id)) {
    error_ = error_.value_or(InventoryError::kInvalidCount);
    return;
  }
  if (add_count_ == adds_.size()) {
    error_ = error_.value_or(InventoryError::kTooManyOperations);
    return;
  }
  adds_[add_count_++] = {
      .item_id = item_id, .count = count, .date_expire = date_expire};
}

void PlanBuilder::Adjust(const ItemDelta delta) {
  if (delta.count == std::numeric_limits<int32_t>::min()) {
    error_ = InventoryError::kInvalidCount;
  } else if (delta.count < 0) {
    Remove(delta.item_id, -delta.count);
  } else if (delta.count > 0) {
    Add(delta.item_id, delta.count, delta.date_expire);
  }
}

std::expected<InventoryChange, InventoryError> PlanBuilder::Finish(
    const size_t sns_available) {
  const auto add_core_change = [&](const int32_t item_id, const int32_t count) {
    if (change_.core_change_count_ == change_.core_changes_.size()) {
      error_ = InventoryError::kTooManyOperations;
      return;
    }
    change_.core_changes_[change_.core_change_count_++] = {.item_id = item_id,
                                                           .count = count};
  };
  for (size_t i = 0; i < remove_count_ && !error_; ++i) {
    const Request& request = removes_[i];
    if (request.position == 0 && evolving::IsCoreItem(request.item_id)) {
      add_core_change(request.item_id, -request.count);
    } else {
      error_ = PlanRemove(request);
    }
  }
  for (size_t i = 0; i < add_count_ && !error_; ++i) {
    const Request& request = adds_[i];
    if (evolving::IsCoreItem(request.item_id)) {
      add_core_change(request.item_id, request.count);
    } else {
      error_ = PlanAdd(request);
    }
  }
  if (!error_ && change_.new_item_count() > sns_available) {
    error_ = InventoryError::kServerBusy;
  }
  if (!error_ && !change_.core_changes().empty()) {
    if (const auto invalid = evolving::FirstInvalidCoreChange(
            character_.records().cores, change_.core_changes())) {
      error_ = change_.core_changes()[*invalid].count > 0
                   ? InventoryError::kInventoryFull
                   : InventoryError::kNotEnoughItems;
    }
  }
  if (error_) {
    return std::unexpected(*error_);
  }
  return change_;
}

PlanBuilder::SlotState PlanBuilder::Current(const InventoryType tab,
                                            const int16_t position) const {
  for (size_t i = 0; i < touched_count_; ++i) {
    if (touched_[i].tab == tab && touched_[i].position == position) {
      return touched_[i];
    }
  }
  SlotState state{.tab = tab, .position = position};
  const Inventory& inventory = character_.inventory(tab);
  const InventoryItem* slot = inventory.Find(position);
  if (slot == nullptr) {
    return state;
  }
  state.occupied = true;
  if (inventory.held(position) != 0) {
    return state;
  }
  const item::ItemSlotBase& base = item::Base(slot->item);
  if (base.item_id == donor::kCloneSoda && donor::IsCloneSoda(*slot)) {
    return state;
  }
  state.item_id = base.item_id;
  state.date_expire = base.date_expire;
  state.number = 1;
  if (const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item)) {
    state.number = bundle->number;
    state.plain_bundle =
        item::CanMergeBundle(*bundle, base.item_id, base.date_expire);
  }
  return state;
}

bool PlanBuilder::Store(const SlotState& state) {
  for (size_t i = 0; i < touched_count_; ++i) {
    if (touched_[i].tab == state.tab &&
        touched_[i].position == state.position) {
      touched_[i] = state;
      return true;
    }
  }
  if (touched_count_ == touched_.size()) {
    return false;
  }
  touched_[touched_count_++] = state;
  return true;
}

std::optional<InventoryError> PlanBuilder::PlanRemove(const Request& request) {
  const std::optional<InventoryType> found_tab =
      item::GetInventoryType(request.item_id);
  if (!found_tab) {
    return InventoryError::kUnknownItem;
  }
  const InventoryType tab = *found_tab;
  const Inventory& inventory = character_.inventory(tab);
  const uint8_t slot_count = inventory.slot_count();
  const bool goods = IsCommerceGoodsItem(request.item_id);
  const int16_t last_position =
      goods ? constants::kCargoHoldSlotLast : int16_t{slot_count};
  if (request.position > last_position) {
    return InventoryError::kInvalidPosition;
  }
  std::array<InventorySearchRange, 2 + kEtcBagCount> ranges{
      {{.first = 1, .last = slot_count}}};
  size_t range_count = 1;
  if (request.position != 0) {
    ranges[0] = {.first = request.position, .last = request.position};
  } else if (goods) {
    ranges[range_count++] = {.first = constants::kCargoHoldSlotFirst,
                             .last = constants::kCargoHoldSlotLast};
  } else {
    for (uint8_t bag = 0; bag < GetMaxBagIndex(tab); ++bag) {
      ranges[range_count++] = {.first = BagItemPosition(bag, 0),
                               .last = BagItemPosition(bag, kBagSlotCount - 1)};
    }
  }
  const int64_t now = util::NowUnixMillis();
  int32_t remaining = request.count;
  for (const InventorySearchRange& range :
       std::span(ranges).first(range_count)) {
    for (int16_t position = range.first;
         position <= range.last && remaining > 0; ++position) {
      SlotState state = Current(tab, position);
      if (!state.occupied || state.item_id != request.item_id) {
        continue;
      }
      const InventoryItem* original = inventory.Find(position);
      if (original != nullptr &&
          item::IsExpiredGeneralItem(original->item, now)) {
        continue;
      }
      const int32_t take = std::min(state.number, remaining);
      remaining -= take;
      state.number -= take;
      const bool in_bag = IsBagPosition(position);
      InventoryOperation operation{
          .type = in_bag ? InventoryOperationType::kBagRemove
                         : InventoryOperationType::kRemove,
          .tab = tab,
          .position = position};
      if (state.number > 0) {
        operation.type = in_bag ? InventoryOperationType::kUpdateBagQuantity
                                : InventoryOperationType::kUpdateQuantity;
        operation.value = state.number;
      } else {
        state = SlotState{.tab = tab, .position = position};
      }
      if (!Store(state) || !change_.Push(operation)) {
        return InventoryError::kTooManyOperations;
      }
    }
  }
  return remaining > 0 ? std::optional(InventoryError::kNotEnoughItems)
                       : std::nullopt;
}

int32_t PlanBuilder::CountAfterPlan(const int32_t item_id) const {
  const std::optional<InventoryType> found_tab =
      item::GetInventoryType(item_id);
  if (!found_tab) {
    return 0;
  }
  const InventoryType tab = *found_tab;
  const Inventory& inventory = character_.inventory(tab);
  int32_t count = 0;
  inventory.ForEachItem([&](const InventoryItem& slot) {
    if (slot.position >= 1 &&
        std::cmp_less_equal(slot.position, inventory.slot_count())) {
      return;
    }
    if (item::Base(slot.item).item_id == item_id) {
      const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot.item);
      count += bundle != nullptr ? bundle->number : 1;
    }
  });
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    const SlotState state = Current(tab, position);
    count += state.occupied && state.item_id == item_id ? state.number : 0;
  }
  return count;
}

std::optional<InventoryError> PlanBuilder::PlanAdd(const Request& request) {
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(request.item_id);
  if (source == nullptr) {
    return InventoryError::kUnknownItem;
  }
  if (item::IsOnlyItem(*source) &&
      (request.count > 1 || CountAfterPlan(request.item_id) > 0)) {
    return InventoryError::kOnlyItem;
  }
  const std::optional<InventoryType> found_tab =
      item::GetInventoryType(request.item_id);
  if (!found_tab) {
    return InventoryError::kUnknownItem;
  }
  const InventoryType tab = *found_tab;
  const bool goods = IsCommerceGoodsItem(request.item_id);
  const int16_t first_position = goods ? constants::kCargoHoldSlotFirst : 1;
  const int16_t last_position =
      goods ? constants::kCargoHoldSlotLast
            : int16_t{character_.inventory(tab).slot_count()};
  const int32_t slot_max = item::GetSlotMax(*source);
  const bool stacks =
      item::GetItemSlotType(request.item_id) == item::ItemSlotType::kBundle &&
      !item::IsRechargeableItem(request.item_id);
  int32_t remaining = request.count;
  for (int16_t position = first_position;
       stacks && position <= last_position && remaining > 0; ++position) {
    SlotState state = Current(tab, position);
    if (!state.occupied || !state.plain_bundle ||
        state.item_id != request.item_id ||
        state.date_expire != request.date_expire || state.number >= slot_max) {
      continue;
    }
    const int32_t give = std::min(slot_max - state.number, remaining);
    remaining -= give;
    state.number += give;
    if (!Store(state) ||
        !change_.Push({.type = InventoryOperationType::kUpdateQuantity,
                       .tab = tab,
                       .position = position,
                       .value = state.number})) {
      return InventoryError::kTooManyOperations;
    }
  }
  for (int16_t position = first_position;
       position <= last_position && remaining > 0; ++position) {
    if (Current(tab, position).occupied) {
      continue;
    }
    const int32_t give = std::min(slot_max, remaining);
    remaining -= give;
    const SlotState state{.tab = tab,
                          .position = position,
                          .occupied = true,
                          .item_id = request.item_id,
                          .number = give,
                          .date_expire = request.date_expire,
                          .plain_bundle = stacks};
    if (!Store(state) || !change_.Push({.type = InventoryOperationType::kAdd,
                                        .tab = tab,
                                        .position = position,
                                        .value = give,
                                        .item_id = request.item_id,
                                        .date_expire = request.date_expire})) {
      return InventoryError::kTooManyOperations;
    }
  }
  return remaining > 0 ? std::optional(InventoryError::kInventoryFull)
                       : std::nullopt;
}

namespace {

using item::BodyPart;
using item::EquipCategory;

constexpr int16_t kFirstNonBpPart = 1000;
// is_commerce_goods_item 0x6A06D0 and is_ship_gear_item 0x6A06A0
constexpr int32_t kCommerceGoodsIdDivisor = 10000;
constexpr int32_t kCommerceGoodsIdPrefix = 310;
constexpr int32_t kShipGearIdDivisor = 1000;
constexpr int32_t kShipGearIdPrefix = 3102;

struct EquipTarget {
  int16_t part = 0;
  bool cash = false;
  // NonBPEquip: the position is -part with no cash offset
  bool non_bp = false;
};

[[nodiscard]] std::unexpected<InventoryError> Fail(const InventoryError error) {
  return std::unexpected(error);
}

bool IsExpired(const item::ItemSlot& item, const int64_t now) {
  return item::Base(item).IsExpired(now);
}

EquipCategory CategoryOf(const int32_t item_id) {
  return static_cast<EquipCategory>(item::ItemSubType(item_id));
}

bool IsBitsPart(const int16_t part) {
  return part >= std::to_underlying(BodyPart::kBits) &&
         part <= std::to_underlying(BodyPart::kBitsLast);
}

bool IsBitsStorage(const InventoryType tab, const int16_t position) {
  return tab == InventoryType::kEquip && position >= kVirtualEquipFirst &&
         position < kVirtualEquipEnd;
}

bool FitsBitsStorage(const Inventory& inventory, const int16_t from,
                     const int16_t to) {
  if (!IsBitsStorage(InventoryType::kEquip, to)) {
    return true;
  }
  const InventoryItem* slot = inventory.Find(from);
  return slot == nullptr ||
         CategoryOf(item::Base(slot->item).item_id) == EquipCategory::kBits;
}

std::optional<EquipTarget> ToEquipTarget(const int16_t position) {
  if (position >= 0) {
    return std::nullopt;
  }
  const auto part = static_cast<int16_t>(-position);
  if (IsAndroidCostumePart(part)) {
    return EquipTarget{.part = part, .cash = false, .non_bp = true};
  }
  // EquipHelper::WearEquipItem 0x713670 sends a totem as a normal part
  if (IsTotemPart(part) || IsBitsPart(part)) {
    return EquipTarget{.part = part, .cash = false};
  }
  if (part >= kFirstNonBpPart) {
    return std::nullopt;
  }
  if (part > kCashEquipOffset) {
    return EquipTarget{.part = static_cast<int16_t>(part - kCashEquipOffset),
                       .cash = true};
  }
  return EquipTarget{.part = part, .cash = false};
}

std::optional<int16_t> FindFreeSlot(const Inventory& inventory,
                                    const int16_t freed) {
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    if (position == freed || inventory.Find(position) == nullptr) {
      return position;
    }
  }
  return std::nullopt;
}

bool HasMatchingDonorRing(const character::CharacterData& character,
                          const int32_t id) {
  constexpr std::array kDonorRings{1112908, 1112909, 1112910, 1113003, 1112757};
  if (!std::ranges::contains(kDonorRings, id)) {
    return false;
  }
  constexpr std::array kRingSlots{
      item::BodyPart::kRing1, item::BodyPart::kRing2, item::BodyPart::kRing3,
      item::BodyPart::kRing4};
  return std::ranges::any_of(kRingSlots, [&](const item::BodyPart part) {
    const auto* ring =
        character.GetItem(InventoryType::kEquip, EquippedPosition(part, true));
    return ring != nullptr && item::Base(*ring).item_id == id;
  });
}

bool IsPocketSlotOpen(const character::CharacterData& character) {
  return quest::GetQuestState(character, constants::kPocketSlotQuest) ==
             quest::QuestState::kComplete ||
         quest::GetQuestState(character,
                              constants::kPocketSlotQuestAlternate) ==
             quest::QuestState::kComplete;
}

// Whether equip may sit at target: the right part, cash slots for cash items
std::optional<InventoryError> CheckEquip(
    const character::CharacterData& character, const EquipStatTotals& stats,
    const InventoryItem& slot, const EquipTarget& target, const int64_t now) {
  const auto* equip = std::get_if<item::ItemSlotEquip>(&slot.item);
  if (equip == nullptr) {
    return InventoryError::kCannotEquip;
  }
  const wz::ItemTemplate* source =
      wz::ItemInfo::Get().GetItem(equip->base.item_id);
  if (source == nullptr) {
    return InventoryError::kUnknownItem;
  }
  if (IsExpired(slot.item, now)) {
    return InventoryError::kExpired;
  }
  if (IsBitsPart(target.part) &&
      target.part - std::to_underlying(BodyPart::kBits) >=
          ActiveBitsCaseSlots(character, now)) {
    return InventoryError::kCannotEquip;
  }
  if (target.part == std::to_underlying(item::BodyPart::kPendant2) &&
      character.ex().equip_ext_expire <= now) {
    return InventoryError::kCannotEquip;
  }
  if (!target.cash && !target.non_bp &&
      target.part == std::to_underlying(item::BodyPart::kPocket) &&
      !IsPocketSlotOpen(character)) {
    return InventoryError::kCannotEquip;
  }
  if (target.cash && HasMatchingDonorRing(character, equip->base.item_id)) {
    return InventoryError::kCannotEquip;
  }
  // WearEquipItem 0x713670 wears one copy of a CItemInfo::IsOnlyEquipItem item
  if (source->only_equip() != 0 && IsEquiped(character, equip->base.item_id)) {
    return InventoryError::kCannotEquip;
  }
  // EquipHelper::WearEquipItem 0x713A72: the android wears cash items only
  if (target.non_bp) {
    if (source->cash() == 0 ||
        !IsCorrectBodyPart(equip->base.item_id, target.part,
                           character::Gender::kNone, false) ||
        !CanEquip(character, stats, *source, *equip, target.part, false)) {
      return InventoryError::kCannotEquip;
    }
    return std::nullopt;
  }
  const auto gender =
      static_cast<character::Gender>(character.character_stat().gender);
  if ((source->cash() != 0) != target.cash ||
      !IsCorrectBodyPart(equip->base.item_id, target.part, gender, false) ||
      !CanEquip(character, stats, *source, *equip, target.part, target.cash)) {
    return InventoryError::kCannotEquip;
  }
  return std::nullopt;
}

// CItemInfo::GetExclusiveClothesAndroidPart 0x70B7D0
std::optional<int16_t> DisplacedOnAndroid(const Inventory& equipped,
                                          const int32_t item_id,
                                          const EquipTarget& target) {
  const auto worn = [&](const BodyPart part) -> const InventoryItem* {
    return equipped.Find(EquippedPosition(part, false));
  };
  const EquipCategory category = CategoryOf(item_id);
  if (target.part == std::to_underlying(BodyPart::kAndroidClothes) &&
      category == EquipCategory::kLongcoat &&
      worn(BodyPart::kAndroidPants) != nullptr) {
    return EquippedPosition(BodyPart::kAndroidPants, false);
  }
  if (target.part == std::to_underlying(BodyPart::kAndroidPants) &&
      category == EquipCategory::kPants) {
    const InventoryItem* clothes = worn(BodyPart::kAndroidClothes);
    if (clothes != nullptr && CategoryOf(item::Base(clothes->item).item_id) ==
                                  EquipCategory::kLongcoat) {
      return EquippedPosition(BodyPart::kAndroidClothes, false);
    }
  }
  return std::nullopt;
}

// An overall pushes off pants, a two-handed weapon a shield
std::optional<int16_t> DisplacedBy(const Inventory& equipped,
                                   const int32_t item_id,
                                   const EquipTarget& target) {
  if (target.non_bp) {
    return DisplacedOnAndroid(equipped, item_id, target);
  }
  if (target.cash) {
    return std::nullopt;
  }
  const auto worn = [&](const BodyPart part) -> std::optional<int16_t> {
    const int16_t position = EquippedPosition(part, false);
    return equipped.Find(position) != nullptr ? std::optional(position)
                                              : std::nullopt;
  };
  const EquipCategory category = CategoryOf(item_id);
  if (category == EquipCategory::kLongcoat) {
    return worn(BodyPart::kPants);
  }
  if (category == EquipCategory::kPants) {
    const InventoryItem* clothes =
        equipped.Find(EquippedPosition(BodyPart::kClothes, false));
    if (clothes != nullptr && CategoryOf(item::Base(clothes->item).item_id) ==
                                  EquipCategory::kLongcoat) {
      return EquippedPosition(BodyPart::kClothes, false);
    }
    return std::nullopt;
  }
  if (target.part == std::to_underlying(BodyPart::kWeapon) &&
      IsTwoHandWeapon(item_id)) {
    const InventoryItem* shield =
        equipped.Find(EquippedPosition(BodyPart::kShield, false));
    if (shield != nullptr && CategoryOf(item::Base(shield->item).item_id) ==
                                 EquipCategory::kShield) {
      return EquippedPosition(BodyPart::kShield, false);
    }
    return std::nullopt;
  }
  if (category == EquipCategory::kShield) {
    const InventoryItem* weapon =
        equipped.Find(EquippedPosition(BodyPart::kWeapon, false));
    if (weapon != nullptr &&
        IsTwoHandWeapon(item::Base(weapon->item).item_id)) {
      return EquippedPosition(BodyPart::kWeapon, false);
    }
  }
  return std::nullopt;
}

std::expected<InventoryChange, InventoryError> PlanEquip(
    const character::CharacterData& character, const EquipStatTotals& stats,
    const ChangeSlotPositionRequest& request, const InventoryItem& slot,
    const int64_t now) {
  const std::optional<EquipTarget> target = ToEquipTarget(request.to);
  if (!target) {
    return Fail(InventoryError::kNotSupported);
  }
  if (const auto error = CheckEquip(character, stats, slot, *target, now)) {
    return Fail(*error);
  }
  const Inventory& equipped = character.inventory(InventoryType::kEquip);
  InventoryChange change;
  if (!change.Push({.type = InventoryOperationType::kMove,
                    .tab = InventoryType::kEquip,
                    .position = request.from,
                    .value = request.to})) {
    return Fail(InventoryError::kTooManyOperations);
  }
  const std::optional<int16_t> displaced =
      DisplacedBy(equipped, item::Base(slot.item).item_id, *target);
  if (!displaced) {
    return change;
  }
  const bool swapped = equipped.Find(request.to) != nullptr;
  const std::optional<int16_t> free =
      FindFreeSlot(equipped, swapped ? int16_t{0} : request.from);
  if (!free) {
    return Fail(InventoryError::kInventoryFull);
  }
  if (!change.Push({.type = InventoryOperationType::kMove,
                    .tab = InventoryType::kEquip,
                    .position = *displaced,
                    .value = *free})) {
    return Fail(InventoryError::kTooManyOperations);
  }
  return change;
}

std::expected<InventoryChange, InventoryError> PlanUnequip(
    const character::CharacterData& character, const EquipStatTotals& stats,
    const ChangeSlotPositionRequest& request, const int64_t now) {
  const Inventory& equipped = character.inventory(InventoryType::kEquip);
  if (std::cmp_greater(request.to, equipped.slot_count()) &&
      !IsBitsStorage(request.tab, request.to)) {
    return Fail(InventoryError::kInvalidPosition);
  }
  const InventoryItem* incoming = equipped.Find(request.to);
  if (incoming != nullptr) {
    const std::optional<EquipTarget> target = ToEquipTarget(request.from);
    if (!target) {
      return Fail(InventoryError::kNotSupported);
    }
    if (const auto error =
            CheckEquip(character, stats, *incoming, *target, now)) {
      return Fail(*error);
    }
    if (DisplacedBy(equipped, item::Base(incoming->item).item_id, *target)) {
      return Fail(InventoryError::kCannotEquip);
    }
  }
  InventoryChange change;
  if (!change.Push({.type = InventoryOperationType::kMove,
                    .tab = InventoryType::kEquip,
                    .position = request.from,
                    .value = request.to})) {
    return Fail(InventoryError::kTooManyOperations);
  }
  return change;
}

std::expected<InventoryChange, InventoryError> PlanSlotMove(
    const character::CharacterData& character,
    const ChangeSlotPositionRequest& request, const InventoryItem& slot) {
  const Inventory& inventory = character.inventory(request.tab);
  InventoryChange change;
  const InventoryItem* target = inventory.Find(request.to);
  const auto* source = std::get_if<item::ItemSlotBundle>(&slot.item);
  const auto* stack = target != nullptr
                          ? std::get_if<item::ItemSlotBundle>(&target->item)
                          : nullptr;
  if (source != nullptr && stack != nullptr &&
      item::CanMergeBundle(*source, stack->base.item_id,
                           stack->base.date_expire) &&
      item::CanMergeBundle(*stack, source->base.item_id,
                           source->base.date_expire)) {
    const wz::ItemTemplate* item =
        wz::ItemInfo::Get().GetItem(source->base.item_id);
    const int32_t slot_max = item != nullptr ? item::GetSlotMax(*item) : 0;
    const int32_t moved = std::clamp(slot_max - int32_t{stack->number}, 0,
                                     int32_t{source->number});
    if (moved > 0) {
      const int32_t rest = source->number - moved;
      const bool pushed =
          change.Push({.type = InventoryOperationType::kUpdateQuantity,
                       .tab = request.tab,
                       .position = request.to,
                       .value = stack->number + moved}) &&
          change.Push({.type = rest > 0
                                   ? InventoryOperationType::kUpdateQuantity
                                   : InventoryOperationType::kRemove,
                       .tab = request.tab,
                       .position = request.from,
                       .value = rest});
      if (!pushed) {
        return Fail(InventoryError::kTooManyOperations);
      }
      return change;
    }
  }
  if (!change.Push({.type = InventoryOperationType::kMove,
                    .tab = request.tab,
                    .position = request.from,
                    .value = request.to})) {
    return Fail(InventoryError::kTooManyOperations);
  }
  return change;
}

enum class InstallSlotKind : uint8_t { kNormal, kHold, kGear, kInvalid };

InstallSlotKind GetInstallSlotKind(const Inventory& install,
                                   const int16_t position) {
  if (position >= constants::kCargoHoldSlotFirst &&
      position <= constants::kCargoHoldSlotLast) {
    return InstallSlotKind::kHold;
  }
  if (position >= constants::kVesselGearSlotFirst &&
      position <= constants::kVesselGearSlotLast) {
    return InstallSlotKind::kGear;
  }
  return position >= 1 && std::cmp_less_equal(position, install.slot_count())
             ? InstallSlotKind::kNormal
             : InstallSlotKind::kInvalid;
}

int32_t ItemIdAt(const InventoryItem* slot) {
  return slot != nullptr ? item::Base(slot->item).item_id : 0;
}

// CCtrlItemSlotBase::PutVesselItem 0x6A3900, CDraggableItem::OnDoubleClicked
std::expected<InventoryChange, InventoryError> PlanCommerceSlotMove(
    const character::CharacterData& character,
    const ChangeSlotPositionRequest& request) {
  const Inventory& install = character.inventory(InventoryType::kInstall);
  const InstallSlotKind from = GetInstallSlotKind(install, request.from);
  const InstallSlotKind to = GetInstallSlotKind(install, request.to);
  if (from == InstallSlotKind::kInvalid || to == InstallSlotKind::kInvalid) {
    return Fail(InventoryError::kInvalidPosition);
  }
  const InventoryItem* slot = install.Find(request.from);
  if (slot == nullptr) {
    return Fail(InventoryError::kItemMismatch);
  }
  // A move swaps, so the target's item lands where the moved one was
  const int32_t moved_id = ItemIdAt(slot);
  const int32_t displaced_id = ItemIdAt(install.Find(request.to));
  if (from == InstallSlotKind::kHold || to == InstallSlotKind::kHold) {
    const bool goods = IsCommerceGoodsItem(moved_id) &&
                       (displaced_id == 0 || IsCommerceGoodsItem(displaced_id));
    if (from != to || !goods) {
      return Fail(InventoryError::kNotSupported);
    }
    return PlanSlotMove(character, request, *slot);
  }
  if (character.ex().voyage_vessel.has_vessel == 0) {
    return Fail(InventoryError::kNotSupported);
  }
  if ((to == InstallSlotKind::kGear && !IsShipGearItem(moved_id)) ||
      (from == InstallSlotKind::kGear && displaced_id != 0 &&
       !IsShipGearItem(displaced_id))) {
    return Fail(InventoryError::kNotSupported);
  }
  // CharacterData::HasCommerceSlotItem 0x6C01D0 keeps one of each gear id
  std::array<int32_t, constants::kVesselGearSlotLast -
                          constants::kVesselGearSlotFirst + 1>
      gear{};
  for (size_t index = 0; index < gear.size(); ++index) {
    const auto position =
        static_cast<int16_t>(constants::kVesselGearSlotFirst + index);
    if (position == request.to) {
      gear[index] = moved_id;
    } else if (position == request.from) {
      gear[index] = displaced_id;
    } else {
      gear[index] = ItemIdAt(install.Find(position));
    }
  }
  for (size_t index = 0; index < gear.size(); ++index) {
    if (gear[index] != 0 &&
        std::ranges::contains(std::span(gear).subspan(index + 1),
                              gear[index])) {
      return Fail(InventoryError::kNotSupported);
    }
  }
  return PlanSlotMove(character, request, *slot);
}

}  // namespace

std::expected<InventoryChange, InventoryError> PlanMove(
    const character::CharacterData& character, const EquipStatTotals& stats,
    const ChangeSlotPositionRequest& request, const int64_t now) {
  if (request.tab < InventoryType::kEquip ||
      request.tab > InventoryType::kCash || request.from == request.to ||
      request.from == 0) {
    return Fail(InventoryError::kInvalidPosition);
  }
  if (request.to == 0) {
    return Fail(InventoryError::kNotSupported);
  }
  if ((request.from < 0 || request.to < 0) &&
      request.tab != InventoryType::kEquip) {
    return Fail(InventoryError::kInvalidPosition);
  }
  // Body part 55 has no equip window slot, so only a forged move names it
  if (request.from == constants::kCodexPosition ||
      request.to == constants::kCodexPosition) {
    return Fail(InventoryError::kNotSupported);
  }
  const Inventory& inventory = character.inventory(request.tab);
  if (inventory.held(request.from) != 0 ||
      (request.to > 0 && inventory.held(request.to) != 0)) {
    return Fail(InventoryError::kInvalidPosition);
  }
  if (MovesCommerceSlot(request)) {
    return PlanCommerceSlotMove(character, request);
  }
  if (request.tab == InventoryType::kEquip &&
      (!FitsBitsStorage(inventory, request.from, request.to) ||
       !FitsBitsStorage(inventory, request.to, request.from))) {
    return Fail(InventoryError::kCannotEquip);
  }
  if (std::cmp_greater(request.from, inventory.slot_count()) &&
      !IsBitsStorage(request.tab, request.from)) {
    return Fail(InventoryError::kInvalidPosition);
  }
  const InventoryItem* slot = inventory.Find(request.from);
  if (slot == nullptr) {
    return Fail(InventoryError::kItemMismatch);
  }
  if (request.from < 0 && request.to < 0) {
    return Fail(InventoryError::kNotSupported);
  }
  if (request.to < 0) {
    return PlanEquip(character, stats, request, *slot, now);
  }
  if (request.from < 0) {
    return PlanUnequip(character, stats, request, now);
  }
  if (std::cmp_greater(request.to, inventory.slot_count()) &&
      !IsBitsStorage(request.tab, request.to)) {
    return Fail(InventoryError::kInvalidPosition);
  }
  return PlanSlotMove(character, request, *slot);
}

LeftOutEquips FindReplacedEquips(const character::CharacterData& character,
                                 const ChangeSlotPositionRequest& request) {
  LeftOutEquips replaced{};
  if (request.tab != InventoryType::kEquip) {
    return replaced;
  }
  const Inventory& equipped = character.inventory(InventoryType::kEquip);
  if (request.from > 0 && request.to < 0) {
    const InventoryItem* slot = equipped.Find(request.from);
    const std::optional<EquipTarget> target = ToEquipTarget(request.to);
    if (slot == nullptr || !target) {
      return replaced;
    }
    if (equipped.Find(request.to) != nullptr) {
      replaced[0] = request.to;
    }
    replaced[1] = DisplacedBy(equipped, item::Base(slot->item).item_id, *target)
                      .value_or(0);
  } else if (request.from < 0 && request.to > 0 &&
             equipped.Find(request.to) != nullptr) {
    replaced[0] = request.from;
  }
  return replaced;
}

bool IsCommerceGoodsItem(const int32_t item_id) {
  return item_id / kCommerceGoodsIdDivisor == kCommerceGoodsIdPrefix &&
         !IsShipGearItem(item_id);
}

bool IsShipGearItem(const int32_t item_id) {
  return item_id / kShipGearIdDivisor == kShipGearIdPrefix;
}

bool MovesCommerceSlot(const ChangeSlotPositionRequest& request) {
  const auto commerce = [](const int16_t position) {
    return position >= constants::kCargoHoldSlotFirst &&
           position <= constants::kVesselGearSlotLast;
  };
  return request.tab == InventoryType::kInstall &&
         (commerce(request.from) || commerce(request.to));
}

bool MovesUnchangeableEquip(const character::CharacterData& character,
                            const ChangeSlotPositionRequest& request) {
  if (request.tab != InventoryType::kEquip ||
      (request.from >= 0 && request.to >= 0)) {
    return false;
  }
  const Inventory& equipped = character.inventory(InventoryType::kEquip);
  const auto unchangeable = [&](const int16_t position) {
    const InventoryItem* slot =
        position != 0 ? equipped.Find(position) : nullptr;
    const wz::ItemTemplate* item =
        slot != nullptr
            ? wz::ItemInfo::Get().GetItem(item::Base(slot->item).item_id)
            : nullptr;
    return item != nullptr && item->unchangeable() != 0;
  };
  const LeftOutEquips replaced = FindReplacedEquips(character, request);
  return unchangeable(request.from) || unchangeable(request.to) ||
         std::ranges::any_of(replaced, unchangeable);
}

std::expected<InventoryChange, InventoryError> PlanUse(
    const character::CharacterData& character, const InventoryType tab,
    const int16_t position, const int32_t item_id, const int32_t count,
    const int64_t now) {
  const Inventory& inventory = character.inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count()) ||
      count <= 0 || inventory.held(position) != 0) {
    return Fail(InventoryError::kInvalidPosition);
  }
  const InventoryItem* slot = inventory.Find(position);
  const auto* bundle = slot != nullptr
                           ? std::get_if<item::ItemSlotBundle>(&slot->item)
                           : nullptr;
  if (bundle == nullptr || bundle->base.item_id != item_id) {
    return Fail(InventoryError::kItemMismatch);
  }
  if (IsExpired(slot->item, now)) {
    return Fail(InventoryError::kExpired);
  }
  if (std::cmp_less(bundle->number, count)) {
    return Fail(InventoryError::kNotEnoughItems);
  }
  const int32_t rest = bundle->number - count;
  // A spent star or bullet stack stays in its slot for the shop to recharge
  const bool kept = rest > 0 || item::IsRechargeableItem(item_id);
  InventoryChange change;
  if (!change.Push({.type = kept ? InventoryOperationType::kUpdateQuantity
                                 : InventoryOperationType::kRemove,
                    .tab = tab,
                    .position = position,
                    .value = rest})) {
    return Fail(InventoryError::kTooManyOperations);
  }
  return change;
}

std::expected<InventoryChange, InventoryError> RemoveItemAcrossStacks(
    const character::CharacterData& character, const int32_t item_id,
    const int32_t count, const int64_t now) {
  const std::optional<InventoryType> tab = item::GetInventoryType(item_id);
  if (!tab || count <= 0) {
    return Fail(InventoryError::kInvalidCount);
  }
  const Inventory& inventory = character.inventory(*tab);
  const bool rechargeable = item::IsRechargeableItem(item_id);
  int32_t remaining = count;
  InventoryChange change;
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()) && remaining > 0;
       ++position) {
    const InventoryItem* slot = inventory.Find(position);
    const auto* bundle = slot != nullptr
                             ? std::get_if<item::ItemSlotBundle>(&slot->item)
                             : nullptr;
    if (bundle == nullptr || bundle->base.item_id != item_id ||
        bundle->number == 0 || IsExpired(slot->item, now) ||
        inventory.held(position) != 0 ||
        (item_id == donor::kCloneSoda && donor::IsCloneSoda(*slot))) {
      continue;
    }
    const int32_t take = std::min<int32_t>(bundle->number, remaining);
    remaining -= take;
    const int32_t rest = bundle->number - take;
    if (!change.Push({.type = rest > 0 || rechargeable
                                  ? InventoryOperationType::kUpdateQuantity
                                  : InventoryOperationType::kRemove,
                      .tab = *tab,
                      .position = position,
                      .value = rest})) {
      return Fail(InventoryError::kTooManyOperations);
    }
  }
  if (remaining > 0) {
    return Fail(InventoryError::kNotEnoughItems);
  }
  return change;
}

std::expected<InventoryChange, InventoryError> PlanAddToStack(
    const character::CharacterData& character, const InventoryType tab,
    const int16_t position, const int32_t item_id, const int32_t count,
    const int32_t slot_max, const int64_t now) {
  const Inventory& inventory = character.inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count()) ||
      count <= 0 || inventory.held(position) != 0) {
    return Fail(InventoryError::kInvalidPosition);
  }
  const InventoryItem* slot = inventory.Find(position);
  const auto* bundle = slot != nullptr
                           ? std::get_if<item::ItemSlotBundle>(&slot->item)
                           : nullptr;
  if (bundle == nullptr || bundle->base.item_id != item_id) {
    return Fail(InventoryError::kItemMismatch);
  }
  if (IsExpired(slot->item, now)) {
    return Fail(InventoryError::kExpired);
  }
  const int32_t room =
      std::min(slot_max, item::kMaxBundleNumber) - bundle->number;
  if (room <= 0) {
    return Fail(InventoryError::kInventoryFull);
  }
  InventoryChange change;
  if (!change.Push({.type = InventoryOperationType::kUpdateQuantity,
                    .tab = tab,
                    .position = position,
                    .value = bundle->number + std::min(room, count)})) {
    return Fail(InventoryError::kTooManyOperations);
  }
  return change;
}

bool IsVisibleEquipPosition(const int16_t position) {
  return position < 0 && (-position < kCashEquipOffset * 2 ||
                          IsTotemPart(static_cast<int16_t>(-position)));
}

std::expected<InventoryChange, InventoryError> PlanRemoveAt(
    const character::CharacterData& character, const InventoryType tab,
    const int16_t position, const int32_t item_id, const int32_t count,
    const int64_t now) {
  const Inventory& inventory = character.inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count()) ||
      count <= 0 || inventory.held(position) != 0) {
    return Fail(InventoryError::kInvalidPosition);
  }
  const InventoryItem* slot = inventory.Find(position);
  if (slot == nullptr || item::Base(slot->item).item_id != item_id) {
    return Fail(InventoryError::kItemMismatch);
  }
  if (IsExpired(slot->item, now)) {
    return Fail(InventoryError::kExpired);
  }
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  if (number < count) {
    return Fail(InventoryError::kNotEnoughItems);
  }
  const int32_t rest = number - count;
  InventoryChange change;
  if (!change.Push({.type = rest > 0 ? InventoryOperationType::kUpdateQuantity
                                     : InventoryOperationType::kRemove,
                    .tab = tab,
                    .position = position,
                    .value = rest})) {
    return Fail(InventoryError::kTooManyOperations);
  }
  return change;
}

std::expected<InventoryChange, InventoryError> PlanPlaceMany(
    const character::CharacterData& character,
    const std::span<const item::ItemSlot> items) {
  InventoryChange change;
  std::array<int16_t, kInventoryTypeCount> next{};
  next.fill(1);
  for (size_t index = 0; index < items.size(); ++index) {
    const item::ItemSlotBase& base = item::Base(items[index]);
    const std::optional<InventoryType> tab =
        item::GetInventoryType(base.item_id);
    const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(base.item_id);
    if (!tab || source == nullptr) {
      return Fail(InventoryError::kUnknownItem);
    }
    if (item::IsOnlyItem(*source) &&
        (GetItemCount(character, base.item_id) > 0 ||
         std::ranges::any_of(items.first(index),
                             [&](const item::ItemSlot& other) {
                               return item::Base(other).item_id == base.item_id;
                             }))) {
      return Fail(InventoryError::kOnlyItem);
    }
    const Inventory& inventory = character.inventory(*tab);
    int16_t& position = next[std::to_underlying(*tab)];
    while (std::cmp_less_equal(position, inventory.slot_count()) &&
           inventory.Find(position) != nullptr) {
      ++position;
    }
    if (std::cmp_greater(position, inventory.slot_count())) {
      return Fail(InventoryError::kInventoryFull);
    }
    const auto* bundle = std::get_if<item::ItemSlotBundle>(&items[index]);
    if (!change.Push({.type = InventoryOperationType::kAdd,
                      .tab = *tab,
                      .position = position,
                      .value = bundle != nullptr ? bundle->number : 1,
                      .item_id = base.item_id,
                      .date_expire = base.date_expire})) {
      return Fail(InventoryError::kTooManyOperations);
    }
    ++position;
  }
  return change;
}

std::expected<InventoryChange, InventoryError> PlanPlace(
    const character::CharacterData& character, const item::ItemSlot& item) {
  const item::ItemSlotBase& base = item::Base(item);
  const std::optional<InventoryType> tab = item::GetInventoryType(base.item_id);
  if (!tab) {
    return Fail(InventoryError::kUnknownItem);
  }
  const Inventory& inventory = character.inventory(*tab);
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&item);
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    if (inventory.Find(position) != nullptr) {
      continue;
    }
    InventoryChange change;
    if (!change.Push({.type = InventoryOperationType::kAdd,
                      .tab = *tab,
                      .position = position,
                      .value = bundle != nullptr ? bundle->number : 1,
                      .item_id = base.item_id,
                      .date_expire = base.date_expire})) {
      return Fail(InventoryError::kTooManyOperations);
    }
    return change;
  }
  return Fail(InventoryError::kInventoryFull);
}

std::expected<InventoryChange, InventoryError> PlanRemoveAndPlace(
    const character::CharacterData& character, const int32_t item_id,
    const int32_t count, const item::ItemSlot& placed, const int64_t now) {
  const item::ItemSlotBase& base = item::Base(placed);
  const std::optional<InventoryType> from = item::GetInventoryType(item_id);
  const std::optional<InventoryType> to = item::GetInventoryType(base.item_id);
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(base.item_id);
  if (!from || !to || source == nullptr) {
    return Fail(InventoryError::kUnknownItem);
  }
  if (count <= 0) {
    return Fail(InventoryError::kInvalidCount);
  }
  if (item::IsOnlyItem(*source) && GetItemCount(character, base.item_id) > 0) {
    return Fail(InventoryError::kOnlyItem);
  }
  const Inventory& taken = character.inventory(*from);
  InventoryChange change;
  std::optional<int16_t> freed;
  bool removed = false;
  for (int16_t position = 1; std::cmp_less_equal(position, taken.slot_count());
       ++position) {
    const InventoryItem* slot = taken.Find(position);
    if (slot == nullptr || item::Base(slot->item).item_id != item_id ||
        IsExpired(slot->item, now) || taken.held(position) != 0) {
      continue;
    }
    const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item);
    const int32_t number = bundle != nullptr ? bundle->number : 1;
    if (number < count) {
      return Fail(InventoryError::kNotEnoughItems);
    }
    const int32_t rest = number - count;
    const bool kept = rest > 0 || item::IsRechargeableItem(item_id);
    if (!change.Push({.type = kept ? InventoryOperationType::kUpdateQuantity
                                   : InventoryOperationType::kRemove,
                      .tab = *from,
                      .position = position,
                      .value = rest})) {
      return Fail(InventoryError::kTooManyOperations);
    }
    if (!kept) {
      freed = position;
    }
    removed = true;
    break;
  }
  if (!removed) {
    return Fail(InventoryError::kNotEnoughItems);
  }
  const Inventory& target = character.inventory(*to);
  const auto* placed_bundle = std::get_if<item::ItemSlotBundle>(&placed);
  for (int16_t position = 1; std::cmp_less_equal(position, target.slot_count());
       ++position) {
    const bool reused = *to == *from && freed == position;
    if (target.Find(position) != nullptr && !reused) {
      continue;
    }
    if (!change.Push(
            {.type = InventoryOperationType::kAdd,
             .tab = *to,
             .position = position,
             .value = placed_bundle != nullptr ? placed_bundle->number : 1,
             .item_id = base.item_id,
             .date_expire = base.date_expire})) {
      return Fail(InventoryError::kTooManyOperations);
    }
    return change;
  }
  return Fail(InventoryError::kInventoryFull);
}

std::expected<InventoryChange, InventoryError> PlanRecharge(
    const character::CharacterData& character, const int16_t position,
    const int32_t item_id, const int32_t number, const int64_t now) {
  const Inventory& inventory = character.inventory(InventoryType::kConsume);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count()) ||
      !item::IsRechargeableItem(item_id) || number <= 0 ||
      number > item::kMaxBundleNumber || inventory.held(position) != 0) {
    return Fail(InventoryError::kInvalidPosition);
  }
  const InventoryItem* slot = inventory.Find(position);
  const auto* bundle = slot != nullptr
                           ? std::get_if<item::ItemSlotBundle>(&slot->item)
                           : nullptr;
  if (bundle == nullptr || bundle->base.item_id != item_id) {
    return Fail(InventoryError::kItemMismatch);
  }
  if (IsExpired(slot->item, now)) {
    return Fail(InventoryError::kExpired);
  }
  if (std::cmp_greater_equal(bundle->number, number)) {
    return Fail(InventoryError::kInvalidCount);
  }
  InventoryChange change;
  if (!change.Push({.type = InventoryOperationType::kUpdateQuantity,
                    .tab = InventoryType::kConsume,
                    .position = position,
                    .value = number})) {
    return Fail(InventoryError::kTooManyOperations);
  }
  return change;
}

namespace {

constexpr size_t kMaxArrangeSlots = std::numeric_limits<uint8_t>::max() + 1;
constexpr uint8_t kNoArrangeSlot = std::numeric_limits<uint8_t>::max();

struct ArrangeSlot {
  int32_t item_id = 0;
  int32_t number = 0;
  int64_t date_expire = 0;
  int16_t position = 0;
  bool mergeable = false;
  bool removed = false;
};

// A group whose stack is already past slotMax keeps its counts
std::optional<InventoryError> PlanArrangeMerge(const InventoryType tab,
                                               std::span<ArrangeSlot> slots,
                                               InventoryChange& change) {
  std::array<uint8_t, kMaxArrangeSlots> stacks{};
  size_t stack_count = 0;
  for (size_t i = 0; i < slots.size(); ++i) {
    if (slots[i].mergeable) {
      stacks[stack_count++] = static_cast<uint8_t>(i);
    }
  }
  const std::span<uint8_t> order = std::span(stacks).first(stack_count);
  std::ranges::sort(order, {}, [&](const uint8_t index) {
    const ArrangeSlot& slot = slots[index];
    return std::tuple(slot.item_id, slot.date_expire, -slot.number,
                      slot.position);
  });
  for (size_t first = 0; first < order.size();) {
    const ArrangeSlot& head = slots[order[first]];
    size_t last = first + 1;
    while (last < order.size() && slots[order[last]].item_id == head.item_id &&
           slots[order[last]].date_expire == head.date_expire) {
      ++last;
    }
    const std::span<uint8_t> group = order.subspan(first, last - first);
    first = last;
    if (group.size() < 2) {
      continue;
    }
    const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(head.item_id);
    if (source == nullptr) {
      continue;
    }
    const int32_t slot_max = item::GetSlotMax(*source);
    int32_t total = 0;
    bool over_max = false;
    for (const uint8_t index : group) {
      total += slots[index].number;
      over_max = over_max || slots[index].number > slot_max;
    }
    if (over_max) {
      continue;
    }
    const auto kept = static_cast<size_t>((total + slot_max - 1) / slot_max);
    for (size_t rank = 0; rank < group.size(); ++rank) {
      ArrangeSlot& slot = slots[group[rank]];
      int32_t number = 0;
      if (rank + 1 < kept) {
        number = slot_max;
      } else if (rank + 1 == kept) {
        number = total - (static_cast<int32_t>(rank) * slot_max);
      }
      if (number == slot.number) {
        continue;
      }
      slot.number = number;
      slot.removed = number == 0;
      if (!change.Push({.type = slot.removed
                                    ? InventoryOperationType::kRemove
                                    : InventoryOperationType::kUpdateQuantity,
                        .tab = tab,
                        .position = slot.position,
                        .value = number})) {
        return InventoryError::kTooManyOperations;
      }
    }
  }
  return std::nullopt;
}

// Swaps each item into place once, so a cycle of n items costs n - 1 moves
std::optional<InventoryError> PlanArrangeMove(
    const InventoryType tab, const ArrangeOrder arrange_order,
    std::span<const ArrangeSlot> slots, InventoryChange& change) {
  std::array<uint8_t, kMaxArrangeSlots> items{};
  size_t item_count = 0;
  std::array<uint8_t, kMaxArrangeSlots> at{};
  at.fill(kNoArrangeSlot);
  std::array<int16_t, kMaxArrangeSlots> where{};
  for (size_t i = 0; i < slots.size(); ++i) {
    if (!slots[i].removed) {
      items[item_count++] = static_cast<uint8_t>(i);
      at[slots[i].position] = static_cast<uint8_t>(i);
      where[i] = slots[i].position;
    }
  }
  const std::span<uint8_t> order = std::span(items).first(item_count);
  if (arrange_order == ArrangeOrder::kSort) {
    std::ranges::sort(order, {}, [&](const uint8_t index) {
      return std::pair(slots[index].item_id, slots[index].position);
    });
  }
  for (size_t rank = 0; rank < order.size(); ++rank) {
    const uint8_t index = order[rank];
    const auto target = static_cast<int16_t>(rank + 1);
    const int16_t source = where[index];
    if (source == target) {
      continue;
    }
    if (!change.Push({.type = InventoryOperationType::kMove,
                      .tab = tab,
                      .position = source,
                      .value = target})) {
      return InventoryError::kTooManyOperations;
    }
    const uint8_t displaced = at[target];
    at[source] = displaced;
    if (displaced != kNoArrangeSlot) {
      where[displaced] = source;
    }
    at[target] = index;
    where[index] = target;
  }
  return std::nullopt;
}

}  // namespace

std::expected<ArrangeChange, InventoryError> PlanArrangeItem(
    const character::CharacterData& character, const InventoryType tab,
    const ArrangeOrder order) {
  if (tab <= InventoryType::kHeld || tab > InventoryType::kCash ||
      character.inventory(tab).has_held()) {
    return Fail(InventoryError::kInvalidPosition);
  }
  const Inventory& inventory = character.inventory(tab);
  std::array<ArrangeSlot, kMaxArrangeSlots> snapshot{};
  size_t count = 0;
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    const InventoryItem* slot = inventory.Find(position);
    if (slot == nullptr) {
      continue;
    }
    const item::ItemSlotBase& base = item::Base(slot->item);
    ArrangeSlot& entry = snapshot[count++];
    entry = {.item_id = base.item_id,
             .number = 1,
             .date_expire = base.date_expire,
             .position = position};
    if (const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item)) {
      entry.number = bundle->number;
      entry.mergeable =
          item::CanMergeBundle(*bundle, base.item_id, base.date_expire);
    }
  }
  const std::span<ArrangeSlot> slots = std::span(snapshot).first(count);
  ArrangeChange change;
  if (const auto error = PlanArrangeMerge(tab, slots, change.merge)) {
    return Fail(*error);
  }
  if (const auto error = PlanArrangeMove(tab, order, slots, change.move)) {
    return Fail(*error);
  }
  return change;
}

}  // namespace lonems::game::inventory

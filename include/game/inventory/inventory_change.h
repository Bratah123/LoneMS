#ifndef LONEMS_GAME_INVENTORY_INVENTORY_CHANGE_H_
#define LONEMS_GAME_INVENTORY_INVENTORY_CHANGE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"

namespace lonems::game::inventory {

// CWvsContext::OnInventoryOperation 0x1708820 operation types
enum class InventoryOperationType : uint8_t {
  kAdd = 0,
  kUpdateQuantity = 1,
  kMove = 2,
  kRemove = 3,
  kItemExp = 4,
  kUpdateBagPos = 5,
  kUpdateBagQuantity = 6,
  kBagRemove = 7,
  kBagToBag = 8,
  kBagNewItem = 9,
  kBagRemoveSlot = 10,
};

// One LP 42 operation. A kAdd also names the item Apply creates there
struct InventoryOperation {
  InventoryOperationType type = InventoryOperationType::kAdd;
  InventoryType tab = InventoryType::kEquip;
  int16_t position = 0;
  // kUpdateQuantity number, kMove new position, kItemExp exp, kAdd number
  int64_t value = 0;
  int32_t item_id = 0;
  int64_t date_expire = 0;
  // Memory already holds the change, so Apply only tells the client
  bool client_only = false;
};

// A sort of a full 128-slot tab is the largest op list
inline constexpr size_t kMaxInventoryOperations = 128;

enum class InventoryError : uint8_t {
  kInventoryFull,
  kOnlyItem,
  kNotEnoughItems,
  kUnknownItem,
  kInvalidCount,
  kTooManyOperations,
  kServerBusy,
  kInvalidPosition,
  kItemMismatch,
  kCannotEquip,
  kExpired,
  kNotSupported,
};

struct ItemDelta {
  int32_t item_id = 0;
  int32_t count = 0;
  // A gain's expiry in Unix milliseconds, 0 for none
  int64_t date_expire = 0;
};

inline constexpr size_t kMaxPlanRequests = 32;

// Bag operations are in LP 42 order. Core changes go through LP 263
class InventoryChange {
 public:
  [[nodiscard]] std::span<const InventoryOperation> operations() const {
    return std::span(operations_).first(count_);
  }
  [[nodiscard]] std::span<const ItemDelta> core_changes() const {
    return std::span(core_changes_).first(core_change_count_);
  }
  [[nodiscard]] bool empty() const {
    return count_ == 0 && core_change_count_ == 0;
  }
  [[nodiscard]] size_t new_item_count() const { return new_item_count_; }
  // An equipped item moved or went, so LP 42 ends with the extra byte
  [[nodiscard]] bool touches_equipped() const { return touches_equipped_; }

  [[nodiscard]] bool Push(const InventoryOperation& operation);

 private:
  friend class PlanBuilder;
  std::array<ItemDelta, kMaxPlanRequests * 2> core_changes_{};
  size_t core_change_count_ = 0;
  std::array<InventoryOperation, kMaxInventoryOperations> operations_{};
  size_t count_ = 0;
  size_t new_item_count_ = 0;
  bool touches_equipped_ = false;
};

// Plans every remove before any add, so an add may use a freed slot
class PlanBuilder {
 public:
  explicit PlanBuilder(const character::CharacterData& character)
      : character_(character) {}

  // Takes count copies from the main slots, lowest position first
  void Remove(int32_t item_id, int32_t count);
  // Takes count from the stack at a main slot, which must hold item_id
  void RemoveAt(InventoryType tab, int16_t position, int32_t item_id,
                int32_t count);
  // Fills matching stacks to slotMax, then the lowest empty slots
  void Add(int32_t item_id, int32_t count, int64_t date_expire);
  void Adjust(ItemDelta delta);

  // Fails as a whole. sns_available is what the SN allocator holds now
  [[nodiscard]] std::expected<InventoryChange, InventoryError> Finish(
      size_t sns_available);

 private:
  struct Request {
    int32_t item_id = 0;
    int32_t count = 0;
    int64_t date_expire = 0;
    // A RemoveAt slot, 0 for any slot
    int16_t position = 0;
  };

  struct SlotState {
    InventoryType tab = InventoryType::kEquip;
    int16_t position = 0;
    bool occupied = false;
    int32_t item_id = 0;
    int32_t number = 0;
    int64_t date_expire = 0;
    bool plain_bundle = false;
  };

  [[nodiscard]] SlotState Current(InventoryType tab, int16_t position) const;
  [[nodiscard]] bool Store(const SlotState& state);
  [[nodiscard]] std::optional<InventoryError> PlanRemove(
      const Request& request);
  [[nodiscard]] std::optional<InventoryError> PlanAdd(const Request& request);
  [[nodiscard]] int32_t CountAfterPlan(int32_t item_id) const;

  const character::CharacterData& character_;
  std::array<Request, kMaxPlanRequests> removes_{};
  std::array<Request, kMaxPlanRequests> adds_{};
  size_t remove_count_ = 0;
  size_t add_count_ = 0;
  std::optional<InventoryError> error_;
  std::array<SlotState, kMaxInventoryOperations> touched_{};
  size_t touched_count_ = 0;
  InventoryChange change_;
};

// CP 155 after the update time (SendChangeSlotPositionRequest 0x16A3360)
struct ChangeSlotPositionRequest {
  InventoryType tab = InventoryType::kEquip;
  int16_t from = 0;
  int16_t to = 0;
  int16_t count = 0;
};

// Move, merge, swap, equip, unequip. to == 0 is UserInventory::TakeItemToDrop
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanMove(
    const character::CharacterData& character, const EquipStatTotals& stats,
    const ChangeSlotPositionRequest& request, int64_t now);
// WearEquipItem 0x713670: the worn items an equip takes off, 0 for none
[[nodiscard]] LeftOutEquips FindReplacedEquips(
    const character::CharacterData& character,
    const ChangeSlotPositionRequest& request);
// GetOffEquipItem 0x70F7D0 and WearEquipItem refuse to move such an item
[[nodiscard]] bool MovesUnchangeableEquip(
    const character::CharacterData& character,
    const ChangeSlotPositionRequest& request);
// is_commerce_goods_item 0x6A06D0
[[nodiscard]] bool IsCommerceGoodsItem(int32_t item_id);
// is_ship_gear_item 0x6A06A0
[[nodiscard]] bool IsShipGearItem(int32_t item_id);
// An Install move from or to a VesselUI hold or gear slot
[[nodiscard]] bool MovesCommerceSlot(const ChangeSlotPositionRequest& request);

// Takes count from item_id's unexpired stack. A rechargeable one stays at 0
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanUse(
    const character::CharacterData& character, InventoryType tab,
    int16_t position, int32_t item_id, int32_t count, int64_t now);

// The same over every unexpired stack of item_id, lowest slot first
[[nodiscard]] std::expected<InventoryChange, InventoryError>
RemoveItemAcrossStacks(const character::CharacterData& character,
                       int32_t item_id, int32_t count, int64_t now);

// Adds up to count to an unexpired stack at position, never past slot_max
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanAddToStack(
    const character::CharacterData& character, InventoryType tab,
    int16_t position, int32_t item_id, int32_t count, int32_t slot_max,
    int64_t now);

// Whether an equipped item at this position is drawn by AvatarLook
[[nodiscard]] bool IsVisibleEquipPosition(int16_t position);

// NPC shops. Takes count from the item of any type at a main slot
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanRemoveAt(
    const character::CharacterData& character, InventoryType tab,
    int16_t position, int32_t item_id, int32_t count, int64_t now);

// Puts a whole item in the lowest empty main slot, so it keeps all its data
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanPlace(
    const character::CharacterData& character, const item::ItemSlot& item);

// Each whole item in its own lowest empty main slot, all or nothing
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanPlaceMany(
    const character::CharacterData& character,
    std::span<const item::ItemSlot> items);

// The placed item may take the slot the removal frees
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanRemoveAndPlace(
    const character::CharacterData& character, int32_t item_id, int32_t count,
    const item::ItemSlot& placed, int64_t now);

// Refills the rechargeable stack at a consume slot to number
[[nodiscard]] std::expected<InventoryChange, InventoryError> PlanRecharge(
    const character::CharacterData& character, int16_t position,
    int32_t item_id, int32_t number, int64_t now);

// CP 153 keeps the slot order, CP 154 orders the tab by item id
enum class ArrangeOrder : uint8_t {
  kGather,
  kSort,
};

// Each change fits one LP 42, so a full tab never passes the op cap
struct ArrangeChange {
  InventoryChange merge;
  InventoryChange move;
};

// Merges stacks to slotMax, then packs the main slots from 1 with swaps
[[nodiscard]] std::expected<ArrangeChange, InventoryError> PlanArrangeItem(
    const character::CharacterData& character, InventoryType tab,
    ArrangeOrder order);

}  // namespace lonems::game::inventory

#endif  // LONEMS_GAME_INVENTORY_INVENTORY_CHANGE_H_

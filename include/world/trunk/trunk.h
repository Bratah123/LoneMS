#ifndef LONEMS_WORLD_TRUNK_TRUNK_H_
#define LONEMS_WORLD_TRUNK_TRUNK_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>
#include <vector>

#include "db/character_repository.h"
#include "game/constants/item/trunk_constants.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::world::trunk {

using TrunkItems = std::array<std::vector<game::inventory::InventoryItem>,
                              game::constants::kTrunkItemTypeCount>;

// A copy for the database thread. It owns no state after the snapshot
struct TrunkSnapshot {
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  int64_t money = 0;
  uint64_t save_seq = 0;
  TrunkItems items;
};

[[nodiscard]] db::TrunkRows ToRows(const TrunkSnapshot& snapshot);

// One account's storage on one world, loaded for one dialog session
class Trunk {
 public:
  explicit Trunk(const db::TrunkRows& rows);

  [[nodiscard]] uint32_t account_id() const { return account_id_; }
  [[nodiscard]] uint8_t world_id() const { return world_id_; }
  [[nodiscard]] uint8_t slot_count() const { return slot_count_; }
  [[nodiscard]] int64_t money() const { return money_; }
  [[nodiscard]] size_t item_count() const;
  [[nodiscard]] bool HasFreeSlot() const { return item_count() < slot_count_; }
  // type is 1 to kTrunkItemTypeCount. The order is what Get's index addresses
  [[nodiscard]] std::span<const game::inventory::InventoryItem> items(
      uint8_t type) const;

  void Add(uint8_t type, game::inventory::InventoryItem item);
  void Remove(uint8_t type, size_t index);
  void AddMoney(int64_t delta) { money_ += delta; }
  void Sort();

  // Takes the trunk's own save_seq, since several characters share the row
  [[nodiscard]] TrunkSnapshot Snapshot();

 private:
  uint32_t account_id_ = 0;
  uint8_t world_id_ = 0;
  uint8_t slot_count_ = 0;
  int64_t money_ = 0;
  uint64_t save_seq_ = 0;
  TrunkItems items_;
};

// What the client's own ITEM+0x1C check refuses in both directions
[[nodiscard]] bool IsTrunkBlocked(
    const game::item::ItemSlot& item,
    const game::character::CharacterData& character);

// The refusal to send, with the reason for the debug log
struct TrunkRefusal {
  game::constants::TrunkResult result =
      game::constants::TrunkResult::kGetUnknown;
  std::string_view reason;
};

// CTrunkDlg::SendPutItemRequest 0xDA0DD0
struct TrunkPutRequest {
  int16_t slot = 0;
  int32_t item_id = 0;
  uint16_t count = 0;
};

struct TrunkPutPlan {
  game::inventory::InventoryChange change;
  // The stored item, whose position Trunk::Add rewrites
  game::inventory::InventoryItem item;
  // A partial stack needs a new serial for the stored part
  bool split = false;
  uint8_t type = 0;
};

struct TrunkGetPlan {
  game::inventory::InventoryChange change;
  game::inventory::InventoryItem item;
  int64_t cost = 0;
};

// Each plan checks everything and changes nothing
[[nodiscard]] std::expected<TrunkPutPlan, TrunkRefusal> PlanTrunkPut(
    const game::character::CharacterData& character, const Trunk& trunk,
    const TrunkPutRequest& request, int64_t cost, size_t sns_available,
    int64_t now);
[[nodiscard]] std::expected<TrunkGetPlan, TrunkRefusal> PlanTrunkGet(
    const game::character::CharacterData& character, const Trunk& trunk,
    uint8_t type, uint8_t index, int64_t cost, size_t sns_available,
    int64_t now);
// The change to the character's money: above 0 takes out, below 0 stores
[[nodiscard]] std::expected<int64_t, TrunkRefusal> PlanTrunkMoney(
    int64_t character_money, int64_t trunk_money, int64_t amount);

}  // namespace lonems::world::trunk

#endif  // LONEMS_WORLD_TRUNK_TRUNK_H_

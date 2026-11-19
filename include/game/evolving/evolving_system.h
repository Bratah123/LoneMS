#ifndef LONEMS_GAME_EVOLVING_EVOLVING_SYSTEM_H_
#define LONEMS_GAME_EVOLVING_EVOLVING_SYSTEM_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace lonems::game::character {
class CharacterData;
struct Core;
}  // namespace lonems::game::character

namespace lonems::game::inventory {
struct ItemDelta;
}  // namespace lonems::game::inventory

namespace lonems::game::quest {
struct QuestActSupplement;
}  // namespace lonems::game::quest

namespace lonems::game::evolving {

[[nodiscard]] quest::QuestActSupplement TrainingCourseReward(int32_t quest_id,
                                                             int32_t level);

// CharacterData::GetCore 0x6B9BE0 bounds m_aCoreCircuit and m_aCoreInven
inline constexpr size_t kMaxCoreCircuitSlots = 10;
inline constexpr size_t kMaxCoreInventorySlots = 96;
using Circuit = std::array<int32_t, kMaxCoreCircuitSlots>;

// CharacterData::GetCore 0x6B9BE0 selects the array by slot type
enum class SlotType : uint8_t { kCircuit = 0, kInventory = 1 };

struct CoreSlot {
  SlotType type = SlotType::kInventory;
  uint8_t pos = 0;
  bool operator==(const CoreSlot&) const = default;
};

[[nodiscard]] bool IsCoreItem(int32_t id);
[[nodiscard]] bool RestoreInventoryCores(character::CharacterData& data);
[[nodiscard]] int32_t CoreCount(std::span<const character::Core> records,
                                int32_t id);
[[nodiscard]] Circuit GetCircuit(const character::CharacterData& data);
[[nodiscard]] bool CheckCircuitCoreValid(const character::CharacterData& data,
                                         const Circuit& circuit);
[[nodiscard]] std::optional<size_t> FirstInvalidCoreChange(
    std::span<const character::Core> records,
    std::span<const inventory::ItemDelta> changes);

}  // namespace lonems::game::evolving

#endif  // LONEMS_GAME_EVOLVING_EVOLVING_SYSTEM_H_

#ifndef LONEMS_GAME_ITEM_ZERO_WEAPON_H_
#define LONEMS_GAME_ITEM_ZERO_WEAPON_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/constants/item/nebulite_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "util/rng.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// CUIEgoEquip::OnGaugeComplete 0xE9AF90: every window request names -10
inline constexpr int16_t kZeroLapisPosition = constants::kZeroEgoEquipPosition;
// The same function sends flames and item skill scrolls to -11 instead
inline constexpr int16_t kZeroLazuliPosition = -11;
// Character.wz Lazuli 1572000-1572007 and Lapis 1562000-1562007, tier = id % 10
inline constexpr int32_t kLazuliItemIdBase = 1'572'000;
inline constexpr int32_t kLapisItemIdBase = 1'562'000;
inline constexpr int32_t kZeroWeaponTierCount = 8;
// Tier 0 is the tutorial Shadow pair, without upgrade slots
inline constexpr int32_t kFirstZeroWeaponTier = 1;
// BlockedBehavior.img 101/quest/14 "Open WP Window": CUIEquipRenewal 1111
inline constexpr uint16_t kZeroWeaponWindowQuestId = 40'905;
// is_zero_lucky_item 0x709C10
[[nodiscard]] constexpr bool IsZeroLuckyItem(const int32_t item_id) {
  return item_id / 100 == 20'489;
}
// SetEquippedSetItem 0x168B570 joins the 156 / 157 joker to QR 41907's set
inline constexpr uint16_t kZeroJokerSetQuestId = 41'907;

[[nodiscard]] constexpr bool IsZeroWeaponPosition(const int32_t position) {
  return position == kZeroLapisPosition || position == kZeroLazuliPosition;
}

// The position that holds the other weapon of the pair
[[nodiscard]] constexpr int16_t GetZeroWeaponPairPosition(
    const int16_t position) {
  return position == kZeroLapisPosition ? kZeroLazuliPosition
                                        : kZeroLapisPosition;
}

// -1 for an id outside both tier ranges
[[nodiscard]] int32_t GetZeroWeaponTier(int32_t item_id);

struct ZeroWeaponIds {
  int32_t lazuli = 0;
  int32_t lapis = 0;
};
[[nodiscard]] ZeroWeaponIds GetZeroWeaponIds(int32_t tier);

// Character.wz reqLevel of the tier after current, nullopt past the last
[[nodiscard]] std::optional<int32_t> GetNextZeroWeaponLevel(int32_t tier);

// The worn Lazuli at -11 and Lapis at -10 of a Zero job
struct ZeroWeaponPair {
  const ItemSlotEquip& lazuli;
  const ItemSlotEquip& lapis;
};
[[nodiscard]] std::optional<ZeroWeaponPair> FindZeroWeaponPair(
    const character::CharacterData& character);

// Nullopt when the equip may take an upgrade the window sends to window_at
[[nodiscard]] UpgradeRefusal CheckZeroWeaponUpgrade(
    const character::CharacterData& character, int32_t position,
    int16_t window_at);

// CWvsContext::IsBlockedBehavior(14) 0x16DC620: the Weapon button's gate
[[nodiscard]] UpgradeRefusal CheckZeroWeaponWindow(
    const character::CharacterData& character);

// target with source's upgrades, scroll stats moved onto target's own base
[[nodiscard]] ItemSlotEquip MirrorZeroWeapon(
    const ItemSlotEquip& source, const wz::ItemTemplate& source_item,
    const ItemSlotEquip& target, const wz::ItemTemplate& target_item);

// CUIEgoEquip::OnCreateUpgradeItemCostInfo 0xE97530 cost slots
enum class EgoEquipCostIndex : uint32_t {
  kAdditionalOption = 0,
  kPotential = 1,
};

struct EgoEquipCost {
  int64_t mesos = 0;
  int32_t wp = 0;
};

// The KMS 1.2.197 costs: bonus potential and potential resets
inline constexpr EgoEquipCost kAdditionalOptionResetCost{.mesos = 50'000,
                                                         .wp = 500};
inline constexpr EgoEquipCost kPotentialResetCost{.mesos = 100'000, .wp = 600};

[[nodiscard]] std::optional<EgoEquipCost> GetEgoEquipCost(uint32_t index);

// CUIEgoEquip::CheckButton 0xE93AD0 for Change Potential on the Lapis
[[nodiscard]] UpgradeRefusal CheckEgoEquipPotentialReset(
    const UpgradeTarget& target);
// Every main line rolled again at its rank, the rank kept
[[nodiscard]] ItemSlotEquip RollEgoEquipPotentialReset(
    const UpgradeTarget& target, util::Rng& rng);

// CUIEgoEquip::DropItemOnUpgradeBox 0xE9AAE0, the items it sends CP 540 for
[[nodiscard]] UpgradeRefusal CheckEgoEquipUpgradeItem(
    const wz::ItemTemplate& item, const UpgradeTarget& lapis);

// Weapon window state that lives only for the session
struct ZeroWeaponSession {
  struct CheckedItem {
    inventory::InventoryType tab = inventory::InventoryType::kConsume;
    int16_t position = 0;
    int32_t item_id = 0;
  };
  // The last item CP 540 accepted
  std::optional<CheckedItem> checked_item;
  std::chrono::steady_clock::time_point last_gauge_complete;
};

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ZERO_WEAPON_H_

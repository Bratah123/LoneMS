#ifndef LONEMS_GAME_ITEM_EQUIPMENT_ENCHANT_H_
#define LONEMS_GAME_ITEM_EQUIPMENT_ENCHANT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "net/packet.h"

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// The equip level a scroll or Star Force reads: reqLevel + nIncReq
[[nodiscard]] int32_t GetUpgradeReqLevel(const ItemSlotEquip& equip,
                                         const wz::ItemTemplate& equip_item);

// CItemInfo::GetHyperUpgradeCapacity 0x98D0B0, 0 for a vestige
[[nodiscard]] uint8_t GetHyperUpgradeCapacity(
    const ItemSlotEquip& equip, const wz::ItemTemplate& equip_item);

// is_superior_non_weapon_item 0x95C830: a superior item that is not a weapon
[[nodiscard]] bool IsSuperiorArmor(const wz::ItemTemplate& equip_item);

// GetHyperUpgradeType 0x95C860. scroll_id 0 is the Star Force window
[[nodiscard]] int32_t GetHyperUpgradeType(int32_t scroll_id,
                                          const wz::ItemTemplate& equip_item);

// GW_ItemSlotEquip::IsAmazingHyperUpgradeUsed 0x6AFE40 without state bit 11
[[nodiscard]] bool IsAmazingHyperUpgradeUsed(
    const ItemSlotEquip& equip, const wz::ItemTemplate& equip_item);

// CItemInfo::CheckHyperUpgrade 0x98D1F0
[[nodiscard]] UpgradeRefusal CheckHyperUpgrade(
    int32_t type, const UpgradeTarget& target,
    std::optional<uint8_t> capacity = std::nullopt);

// EquipmentEnchantWithSingleUI::UpgradeOption::Decode 0x93B3F0 bits, low first
enum class EnchantStat : uint8_t {
  kPad,
  kMad,
  kStr,
  kDex,
  kInt,
  kLuk,
  kPdd,
  kMdd,
  kMhp,
  kMmp,
  kAcc,
  kEva,
  kJump,
  kSpeed,
};
inline constexpr size_t kEnchantStatCount = 14;

// EquipmentEnchantWithSingleUI::UpgradeOption::Decode: u32 mask, u32 per bit
struct UpgradeOption {
  std::array<int32_t, kEnchantStatCount> values{};

  void Add(EnchantStat stat, int32_t value);
  [[nodiscard]] int32_t Get(EnchantStat stat) const {
    return values[std::to_underlying(stat)];
  }
  void Encode(net::OutPacket& packet) const;
};

// A Spell Trace tier's option as the stats ApplyUpgradeStats adds
[[nodiscard]] UpgradeStats GetUpgradeStats(const UpgradeOption& option);

// The stats one Star Force step adds, step being the stars before it
[[nodiscard]] UpgradeOption GetHyperUpgradeStepStats(
    const ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
    int32_t step);

// The equip's stats as the client holds them: saved stats plus every star
[[nodiscard]] ItemSlotEquipBase GetEquipStats(
    const ItemSlotEquip& equip, const wz::ItemTemplate* equip_item);
[[nodiscard]] ItemSlotEquipBase GetEquipStats(const ItemSlotEquip& equip);

// One Star Force attempt's odds, all per 1000 of the attempt
struct HyperUpgradeRates {
  int32_t success = 0;
  int32_t destroy = 0;
  // A fail drops a star
  bool downgrade = false;
};

[[nodiscard]] HyperUpgradeRates GetHyperUpgradeRates(
    const ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
    int32_t fail_streak);

// The LP 319/52 destroy value: destruction per 1000 of the failures
[[nodiscard]] int32_t GetDestroyPermilleOfFailures(
    const HyperUpgradeRates& rates);

[[nodiscard]] int64_t GetHyperUpgradeCost(const ItemSlotEquip& equip,
                                          const wz::ItemTemplate& equip_item);

// CEquipmentEnchantTabHyper::_GenSecretCode 0x71A240 for a seed
[[nodiscard]] uint32_t GetMiniGameProof(uint32_t seed);

// What a Spell Trace tier does
enum class SpellTraceKind : uint8_t {
  kNormal,
  kInnocence,
  kCleanSlate,
};

// ScrollUnitDetail, CEquipmentEnchantTabScroll::_ResetScrollInfo 0x721AC0
struct ScrollUnit {
  SpellTraceKind kind = SpellTraceKind::kNormal;
  int32_t icon = 0;
  std::string_view name;
  UpgradeOption option;
  int32_t cost = 0;
  int32_t chance = 0;
};

// The Spell Trace tiers of an equip. Returns how many it wrote
[[nodiscard]] size_t GetScrollUpgradeInfos(const ItemSlotEquip& equip,
                                           const wz::ItemTemplate& equip_item,
                                           std::span<ScrollUnit> out);

// CEquipmentEnchantTabScroll IsValidEquip: the scroll tab takes the equip
[[nodiscard]] UpgradeRefusal CheckScrollUpgradeEquip(
    const UpgradeTarget& target);

// CEquipmentEnchantTabTransmission IsValidEquip 0x722990
[[nodiscard]] UpgradeRefusal CheckTransmissionEquip(
    const UpgradeTarget& target);

// _IsEnchantablePair 0x722880: item is used up to restore the trace
[[nodiscard]] UpgradeRefusal CheckEnchantablePair(const UpgradeTarget& item,
                                                  const UpgradeTarget& trace);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_EQUIPMENT_ENCHANT_H_

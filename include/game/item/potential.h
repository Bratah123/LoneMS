#ifndef LONEMS_GAME_ITEM_POTENTIAL_H_
#define LONEMS_GAME_ITEM_POTENTIAL_H_

#include <cstdint>
#include <string>
#include <vector>

#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "util/rng.h"
#include "wz/item_option_info.h"

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// The rank in the low nibble of nGrade, OnDropEnterField's aura 1 to 4
enum class PotentialGrade : uint8_t {
  kNone = 0,
  kRare = 1,
  kEpic = 2,
  kUnique = 3,
  kLegendary = 4,
};

// GetMagnifyingGlassesIDFromInsight 0x100F6B0 when Insight gives no glass
inline constexpr int32_t kNoMagnifyingGlass = -1;
// SendConsumeCashItemUseRequest 0x16B4700 opens AdvancedPotential
inline constexpr int32_t kTimsSecretLab = 5534000;
// CUIItem::ItemRelease 0x1014440: CP 217 glass slot 127 reveals by Insight
inline constexpr int16_t kInsightReleaseSlot = 127;
// UnReleaseEquipItem 0x716E30: the Hermes Cube refuses reqLevel above 99
inline constexpr int32_t kHermesCubeMaxLevel = 99;
// The same check's cube, 12441
inline constexpr int32_t kHermesCubeItemId = 2710005;

// ItemOption.img id / 10000, the grade band of an option line
[[nodiscard]] constexpr int32_t GetOptionGrade(const int32_t option_id) {
  return option_id / kOptionGradeDivisor;
}

// (id % 10000) / 1000 == 2: a bonus potential option
[[nodiscard]] constexpr bool IsAdditionalOption(const int32_t option_id) {
  return option_id % kOptionGradeDivisor / 1000 == 2;
}

// get_potential_option_count: the main lines in use
[[nodiscard]] int32_t GetPotentialOptionCount(const ItemSlotEquip& equip);
// get_additional_option_count: the revealed bonus lines in use
[[nodiscard]] int32_t GetAdditionalOptionCount(const ItemSlotEquip& equip);

// Template reqLevel + nIncReq, what the reveal cost and the lines read
[[nodiscard]] int32_t GetPotentialLevel(const ItemSlotEquip& equip,
                                        const wz::ItemTemplate& equip_item);

[[nodiscard]] wz::OptionPart GetOptionPart(int32_t item_id);

// get_bodypart_from_item's dragon, mechanic, totem and battle parts
[[nodiscard]] bool IsNoPotentialBodyPart(int32_t item_id);

// GetItemReleaseCost 0x100F8F0
[[nodiscard]] int64_t GetItemReleaseCost(int32_t level);
// GetItemReleaseCostAppliedGlass 0x100F950
[[nodiscard]] int64_t GetItemReleaseCostAppliedGlass(int32_t level,
                                                     int32_t glass_id);
// GetMagnifyingGlassesIDFromInsight 0x100F6B0
[[nodiscard]] int32_t GetMagnifyingGlassesIdFromInsight(int32_t insight);

// EquipHelper::CheckCanUnRelease 0x716810: an equip that may hold potential
[[nodiscard]] UpgradeRefusal CheckPotentialEquip(const UpgradeTarget& target);

// UnReleaseEquipItem 0x716E30, CheckUsableCubeAndEquip 0x16AB510
[[nodiscard]] UpgradeRefusal CheckUnReleaseEquipItem(
    const wz::ItemTemplate& cube, const UpgradeTarget& target);

// CUIAdditionalUnrelease::CheckItem 0xDB45F0 for the bonus cube
[[nodiscard]] UpgradeRefusal CheckAdditionalUnRelease(
    const UpgradeTarget& target);

// CheckCanUnRelease for a stamp, additional for CP 173
[[nodiscard]] UpgradeRefusal CheckItemOptionSlotExtend(
    bool additional, const UpgradeTarget& target);

// EquipHelper::ItemRelease 0x70D350. A glass of 0 is Insight
[[nodiscard]] UpgradeRefusal CheckItemRelease(int32_t glass_id,
                                              const UpgradeTarget& target);

// EquipHelper::CheckItemOptionModifyEquipItem 0x70C5F0
[[nodiscard]] UpgradeRefusal CheckItemOptionModifyEquipItem(
    const wz::ItemTemplate& scroll, bool scroll_protected,
    const UpgradeTarget& target);

// EquipHelper::CheckAdditionalOptModifyEquipItem 0x70C9F0
[[nodiscard]] UpgradeRefusal CheckAdditionalOptModifyEquipItem(
    const wz::ItemTemplate& scroll, bool scroll_protected,
    const UpgradeTarget& target);

// A cube's roll, nothing applied yet
struct CubeOutcome {
  ItemSlotEquip equip;
  bool grade_up = false;
};

// Tier up by the cube's rate, then new main (or bonus) lines
[[nodiscard]] CubeOutcome RollCube(int32_t cube_id, const UpgradeTarget& target,
                                   util::Rng& rng);

// Every option the cube can write on its part of the target, in pool order
[[nodiscard]] std::vector<int32_t> GetCubeOptionCandidates(
    int32_t cube_id, const UpgradeTarget& target);

// One option line as a player reads it
struct PotentialLine {
  // ItemOption.img string with each #key replaced by the level's value
  std::string text;
  // The same string with every value as N, equal for every tier of the stat
  std::string stat;
  // The last value that is not the line's prop chance
  int32_t value = 0;
  // GetOptionGrade, 0 for the lines below Rare
  int32_t grade = 0;
};

[[nodiscard]] PotentialLine DescribePotentialOption(int32_t option_id,
                                                    int32_t level);

// Each used line of the main or bonus part
[[nodiscard]] std::vector<PotentialLine> DescribePotentialLines(
    const ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
    bool additional);

// A hidden rank for a new mob drop, no lines until it is revealed
void RollDropPotential(ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
                       util::Rng& rng, bool guaranteed = false);

struct ReleaseOutcome {
  ItemSlotEquip equip;
  // LP 449's bonus byte: only the bonus lines were hidden
  bool additional_only = false;
};

// Rolls the lines of every hidden part and marks them revealed
[[nodiscard]] ReleaseOutcome ReleasePotential(const UpgradeTarget& target,
                                              util::Rng& rng);

// A stamp's result, success_percent from its info/success
struct SlotExtendOutcome {
  ItemSlotEquip equip;
  bool success = false;
  bool destroyed = false;
};

// One more line of the line 2 tier in the first empty main or bonus line
[[nodiscard]] SlotExtendOutcome UseItemOptionSlotExtend(
    const wz::ItemTemplate& stamp, bool additional, const UpgradeTarget& target,
    util::Rng& rng);

// A potential scroll: a hidden potential of the scroll's grade
[[nodiscard]] UpgradeOutcome UseItemOptionUpgradeItem(
    const wz::ItemTemplate& scroll, const UpgradeTarget& target,
    const UpgradeRates& rates, util::Rng& rng);

// A bonus potential scroll: a hidden Rare bonus potential
[[nodiscard]] UpgradeOutcome UseAdditionalOptUpgradeItem(
    const wz::ItemTemplate& scroll, const UpgradeTarget& target,
    const UpgradeRates& rates, util::Rng& rng);

// Replaces the part with a hidden potential of the rank, kNone clears it
void SetHiddenPotential(ItemSlotEquip& equip, PotentialGrade grade,
                        bool additional);

// Rolls every line of the part at its rank and marks it revealed
void RevealPotential(ItemSlotEquip& equip, const wz::ItemTemplate& equip_item,
                     bool additional, util::Rng& rng);

// Secondary weapon eligible for Stone Shield potential transfer
[[nodiscard]] UpgradeRefusal CheckSecondaryPotentialTransferEquip(
    const UpgradeTarget& target);

// Needs revealed potential and no hidden main or bonus potential
[[nodiscard]] UpgradeRefusal CheckTransferablePotential(
    const ItemSlotEquip& equip);

// Copies main and bonus potential (lines 0-5 and grade bits, never anvil 6)
void CopyPotential(const ItemSlotEquip& source, ItemSlotEquip& destination);

// Clears main and bonus potential (lines 0-5 and grade bits, never anvil 6)
void ClearPotential(ItemSlotEquip& equip);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_POTENTIAL_H_

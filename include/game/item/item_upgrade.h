#ifndef LONEMS_GAME_ITEM_ITEM_UPGRADE_H_
#define LONEMS_GAME_ITEM_ITEM_UPGRADE_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "game/constants/item/enchant_constants.h"
#include "game/item/item_slot.h"
#include "util/rng.h"

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// is_hubsvr_core_field 0x6A0AD0, which TryUseConsumeItemOnEquip refuses
[[nodiscard]] bool IsHubsvrCoreField(uint32_t field_id);

// CP 201 to 212 and the CP 172 upgrade cases: an item used on an equip
struct UpgradeItemUseRequest {
  // The scroll's slot: consume tab for CP 201 to 212, cash tab for CP 172
  int16_t scroll_position = 0;
  int32_t scroll_id = 0;
  // Negative for a worn equip, else an equip tab slot
  int16_t equip_position = 0;
  // CUIEnchantDlg::ShowEffect was used, LP 445 copies it back
  bool enchant_dlg = false;
};

// Why a client check refuses the request, nullopt when it passes
using UpgradeRefusal = std::optional<std::string_view>;

// The equip a scroll is used on, with its templates
struct UpgradeTarget {
  const ItemSlotEquip& equip;
  const wz::ItemTemplate& equip_item;
  // A worn Zero weapon pair: a destroy roll fails like a plain failure
  bool indestructible = false;
};

// The slots a scroll failure used up, which Clean Slate gives back
[[nodiscard]] int32_t FailedUpgradeSlots(const ItemSlotEquip& equip,
                                         const wz::ItemTemplate& equip_item);

// CheckAvailableInnocentItem 0x711B40
[[nodiscard]] UpgradeRefusal CheckAvailableInnocentItem(
    const UpgradeTarget& target);

// CItemInfo::CheckModifyEquipItem 0x711200 for a CP 201 scroll
[[nodiscard]] UpgradeRefusal CheckModifyEquipItem(
    const wz::ItemTemplate& scroll, bool scroll_protected,
    const UpgradeTarget& target);

inline constexpr int32_t kVegaSpell10 = 5610000;
inline constexpr int32_t kVegaSpell60 = 5610001;
[[nodiscard]] std::optional<int32_t> GetVegaScrollSuccess(
    const wz::ItemTemplate& scroll, int32_t spell_id);

// _CheckModifyEquipItem_UpgradeAssist 0x710E10 for a CP 202 or cash assist
[[nodiscard]] UpgradeRefusal CheckUpgradeAssist(int32_t assist_id,
                                                const UpgradeTarget& target);

// CheckHyperModifyEquipItem 0x711D80 for a CP 203 star scroll
[[nodiscard]] UpgradeRefusal CheckHyperModifyEquipItem(
    const wz::ItemTemplate& scroll, bool scroll_protected,
    const UpgradeTarget& target);

// CItemInfo::IsOnlyUpgradeItem 0x98A320
[[nodiscard]] bool IsOnlyUpgradeItem(int32_t scroll_id,
                                     const wz::ItemTemplate& equip_item);

// CItemInfo::IsAbilityTimeLimitedItem 0x98A090
[[nodiscard]] bool IsAbilityTimeLimitedItem(const UpgradeTarget& target);

// EquipHelper::CheckUpgradeToExItemEquipItem 0x70E860 for a CP 204 flame
[[nodiscard]] UpgradeRefusal CheckUpgradeToExItemEquipItem(
    const wz::ItemTemplate& flame, bool flame_protected,
    const UpgradeTarget& target, int32_t job_id);

// PutItem(CUIGoldHammer*) 0x6DD6C0, or CUIEgoEquip 0xE9AAE0 for Zero weapons
[[nodiscard]] std::optional<constants::HammerRefusal> CheckHammerUpgrade(
    const UpgradeTarget& target, bool zero_window);

// The guild skill rates (PassiveSkillData) a scroll roll reads, in percent
struct UpgradeRates {
  int32_t item_upgrade_bonus_r = 0;
  int32_t item_cursed_protect_r = 0;
  int32_t item_tuc_protect_r = 0;
  std::optional<int32_t> vega_success = std::nullopt;
};

// One scroll attempt: the result and the equip after it
struct UpgradeOutcome {
  constants::ItemUpgradeResult result = constants::ItemUpgradeResult::kFail;
  // False when a failed attempt kept the scroll (ScrollBarrier)
  bool consume_scroll = true;
  ItemSlotEquip equip;
};

// A CP 201 scroll that passed CheckModifyEquipItem
[[nodiscard]] UpgradeOutcome UseUpgradeItem(const wz::ItemTemplate& scroll,
                                            const UpgradeTarget& target,
                                            const UpgradeRates& rates,
                                            util::Rng& rng);

// The nAttribute bits an assist item sets
[[nodiscard]] int16_t GetUpgradeAssistAttribute(int32_t assist_id);

// A CP 203 star scroll that passed CheckHyperModifyEquipItem
[[nodiscard]] UpgradeOutcome UseHyperUpgradeItem(const wz::ItemTemplate& scroll,
                                                 const UpgradeTarget& target,
                                                 util::Rng& rng);

// A hammer that passed CheckHammerUpgrade. True adds a slot to equip
[[nodiscard]] bool UseHammer(const wz::ItemTemplate* hammer,
                             ItemSlotEquip& equip, util::Rng& rng);

// The inc stats one slot of a stat scroll or a Spell Trace tier adds
struct UpgradeStats {
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
  int32_t max_hp = 0;
  int32_t max_mp = 0;
  int32_t pad = 0;
  int32_t mad = 0;
  int32_t pdd = 0;
  int32_t mdd = 0;
  int32_t acc = 0;
  int32_t eva = 0;
  int32_t speed = 0;
  int32_t jump = 0;
};

// One slot of a stat scroll on the equip: inc stats, ruc - 1, cuc + 1
void ApplyUpgradeStats(const UpgradeStats& stats, ItemSlotEquipBase& equip);

// The inc stats of a scroll template
[[nodiscard]] UpgradeStats GetUpgradeStats(const wz::ItemTemplate& scroll);

// A Clean Slate success. False when no failed slot is left to recover
[[nodiscard]] bool RecoverUpgradeSlot(ItemSlotEquip& equip,
                                      const wz::ItemTemplate& equip_item);

// An Innocence success: template stats, every slot back, potential kept
void ResetUpgrade(ItemSlotEquip& equip, const wz::ItemTemplate& equip_item);

// The upgrades used on the equip, the slots Clean Slate or Innocence restore
[[nodiscard]] bool HasUsedUpgradeSlots(const ItemSlotEquip& equip,
                                       const wz::ItemTemplate& equip_item);

// The bits every slot using scroll clears after its attempt
inline constexpr int16_t kUpgradeAssistAttributes =
    kBarrierAttribute | kLuckyDayAttribute | kRucBarrierAttribute |
    kScrollBarrierAttribute;

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_UPGRADE_H_

#ifndef LONEMS_GAME_ITEM_ITEM_H_
#define LONEMS_GAME_ITEM_ITEM_H_

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>

#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "util/rng.h"

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::item {

// CItemInfo::GetBundleItemInfoData 0x996D5F: slotMax defaults to 100
inline constexpr int32_t kDefaultBundleSlotMax = 100;
// GW_ItemSlotBundle nNumber is a u16 on the wire, an i16 in places
inline constexpr int32_t kMaxBundleNumber = 32'767;

// Item id / 1000000 is the tab (1 equip to 5 cash), nullopt for any other
[[nodiscard]] std::optional<inventory::InventoryType> GetInventoryType(
    int32_t item_id);

// is_rechargeable_item: throwing stars (207) and bullets (233)
[[nodiscard]] bool IsRechargeableItem(int32_t item_id);

// Equips and pets never stack. Bundles hold Item.wz slotMax
[[nodiscard]] int32_t GetSlotMax(const wz::ItemTemplate& item);

[[nodiscard]] bool IsOnlyItem(const wz::ItemTemplate& item);

// What GW_ItemSlotBase::CreateItem would make for this id
[[nodiscard]] ItemSlotType GetItemSlotType(int32_t item_id);

// Copies Item.wz tuc and the inc* stats into a new equip
void ApplyEquipTemplate(const wz::ItemTemplate& source,
                        ItemSlotEquipBase& equip);

// A new item of the template, with its serial number and expiry
[[nodiscard]] ItemSlot MakeItem(const wz::ItemTemplate& source, int32_t item_id,
                                int32_t number, int64_t sn,
                                int64_t date_expire);

// Two stacks merge only when nothing but the count differs
[[nodiscard]] bool CanMergeBundle(const ItemSlotBundle& bundle, int32_t item_id,
                                  int64_t date_expire);

// is_portable_chair_item 0x6DA830: item id / 10000 of an install chair
inline constexpr int32_t kPortableChairCategory = 301;
// get_cashslot_item_type 0x55A1D0 case 520: id / 1000 5204 is type 115
inline constexpr int32_t kCashPortableChairGroup = 5204;

// is_portable_chair_item 0x6DA830
[[nodiscard]] constexpr bool IsPortableChairItem(const int32_t item_id) {
  return item_id / 10000 == kPortableChairCategory ||
         item_id / 1000 == kCashPortableChairGroup;
}

inline constexpr int32_t kItemTypeDivisor = 1'000'000;
inline constexpr int32_t kItemSubTypeDivisor = 10'000;
inline constexpr int32_t kItemGroupDivisor = 1'000;

[[nodiscard]] constexpr int32_t ItemSubType(const int32_t item_id) {
  return item_id / kItemSubTypeDivisor;
}

// is_bundle_item 0x1486280: consume, install and etc tabs
[[nodiscard]] constexpr bool IsBundleItem(const int32_t item_id) {
  const int32_t type = item_id / kItemTypeDivisor;
  return type == 2 || type == 3 || type == 4;
}

// is_pet_item 0x5B1A20
[[nodiscard]] constexpr bool IsPetItem(const int32_t item_id) {
  return ItemSubType(item_id) == 500;
}

// is_javelin_item 0x6D9220: throwing stars
[[nodiscard]] constexpr bool IsJavelinItem(const int32_t item_id) {
  return ItemSubType(item_id) == 207;
}

// is_pellet_item 0x6D9250: bullets
[[nodiscard]] constexpr bool IsPelletItem(const int32_t item_id) {
  return ItemSubType(item_id) == 233;
}

// is_bundle_treat_singly_item 0x4A8690
inline constexpr std::array<int32_t, 11> kBundleTreatSinglyItems = {
    2711003, 2711004, 2711005, 2711006, 2531005, 2711007,
    2710002, 2710003, 2710005, 2048716, 2048717};

// is_treat_singly 0x4A8760: a stack the client always moves whole
[[nodiscard]] constexpr bool IsTreatSingly(const int32_t item_id) {
  const int32_t sub_type = ItemSubType(item_id);
  return sub_type == 287 || sub_type == 288 || sub_type == 289 ||
         !IsBundleItem(item_id) || sub_type == 207 || sub_type == 233 ||
         std::ranges::contains(kBundleTreatSinglyItems, item_id);
}

// is_trunkcount_inc_item: the commodities that buy trunk slots
[[nodiscard]] constexpr bool IsTrunkCountIncItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 9110;
}

// is_slot_inc_item 0x547C40, its Special.wz half
[[nodiscard]] constexpr bool IsSlotIncItem(const int32_t item_id) {
  return ItemSubType(item_id) == 911;
}

// is_charslot_inc_cash_item 0x547B80
[[nodiscard]] constexpr bool IsCharSlotIncCashItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 5430;
}

// is_equipslot_ext_item 0x547BE0
[[nodiscard]] constexpr bool IsEquipSlotExtItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 5550;
}

// is_charslot_inc_item 0x6DA120
[[nodiscard]] constexpr bool IsCharSlotIncItem(const int32_t item_id) {
  return item_id == 2350000 || item_id == 2350001 || item_id == 2350003;
}

// sub_5D5690 0x5D5690: thousands digit 1 to 4 names the inventory tab
[[nodiscard]] constexpr int32_t SlotIncInventoryType(const int32_t item_id) {
  return item_id / kItemGroupDivisor % 10;
}

// is_bag_item 0x559F80
[[nodiscard]] constexpr bool IsBagItem(const int32_t item_id) {
  return ItemSubType(item_id) == 308 || ItemSubType(item_id) == 433;
}

// is_state_change_item 0x6A0610: the items OnDoubleClicked sends as CP 160
inline constexpr std::array<int32_t, 11> kStateChangeItemSubTypes = {
    200, 201, 202, 205, 221, 236, 238, 245, 290, 280, 291};
[[nodiscard]] constexpr bool IsStateChangeItem(const int32_t item_id) {
  return std::ranges::contains(kStateChangeItemSubTypes, ItemSubType(item_id));
}

// is_script_run_cash_item 0x6D9750
[[nodiscard]] constexpr bool IsScriptRunCashItem(const int32_t item_id) {
  return ItemSubType(item_id) == 568;
}

// is_hpmp_change_item 0x1486340: potions, food and drinks
[[nodiscard]] constexpr bool IsHpMpChangeItem(const int32_t item_id) {
  const int32_t sub_type = ItemSubType(item_id);
  return sub_type == 200 || sub_type == 201 || sub_type == 202;
}

// is_inflation_item 0x6D99B0
inline constexpr std::array<int32_t, 15> kInflationItems = {
    2003516, 2003517, 2003518, 2003519, 2003520, 2003552, 2003553, 2003561,
    2003566, 2003568, 2003570, 2003571, 2003572, 2003576, 2003591};
[[nodiscard]] constexpr bool IsInflationItem(const int32_t item_id) {
  return std::ranges::contains(kInflationItems, item_id);
}

// is_recovery_item_without_inflaction 0x6D9DA0 (client spelling)
[[nodiscard]] constexpr bool IsRecoveryItemWithoutInflation(
    const int32_t item_id) {
  return IsHpMpChangeItem(item_id) && !IsInflationItem(item_id);
}

// is_portal_scroll_item 0x6D92B0
[[nodiscard]] constexpr bool IsPortalScrollItem(const int32_t item_id) {
  return ItemSubType(item_id) == 203;
}

// is_script_run_item 0x6D9720
inline constexpr int32_t kScriptRunEtcItem = 3994225;
[[nodiscard]] constexpr bool IsScriptRunItem(const int32_t item_id) {
  return ItemSubType(item_id) == 243 || item_id == kScriptRunEtcItem;
}

// is_skill_cast_item 0x6D9280
[[nodiscard]] constexpr bool IsSkillCastItem(const int32_t item_id) {
  return ItemSubType(item_id) == 252;
}

// is_immediate_mobsummon_item 0x6D9FE0
inline constexpr int32_t kImmediateMobSummonItem = 2100067;
[[nodiscard]] constexpr bool IsImmediateMobSummonItem(const int32_t item_id) {
  const int32_t group = item_id / kItemGroupDivisor;
  return group == 2109 || group == 2103 || item_id == kImmediateMobSummonItem;
}

// sub_6DA620, the last test of is_shortcut_mappable_consume_item (unnamed)
inline constexpr std::array<int32_t, 2> kShortcutMappableExtraItems = {2431342,
                                                                       2431343};

// is_shortcut_mappable_consume_item 0x6DA640
[[nodiscard]] constexpr bool IsShortcutMappableConsumeItem(
    const int32_t item_id) {
  if (item_id / kItemTypeDivisor != 2) {
    return false;
  }
  const int32_t sub_type = ItemSubType(item_id);
  return IsStateChangeItem(item_id) || sub_type == 212 || sub_type == 226 ||
         sub_type == 227 || IsImmediateMobSummonItem(item_id) ||
         IsSkillCastItem(item_id) || IsScriptRunItem(item_id) ||
         item_id == kShortcutMappableExtraItems[0] ||
         item_id == kShortcutMappableExtraItems[1];
}

// is_unable_drop_item 0x6D9D80
inline constexpr int32_t kUnableDropItemFirst = 4032832;
inline constexpr int32_t kUnableDropItemLast = 4032834;
inline constexpr int32_t kUnableDropConsumeItem = 2430559;
[[nodiscard]] constexpr bool IsUnableDropItem(const int32_t item_id) {
  return (item_id >= kUnableDropItemFirst && item_id <= kUnableDropItemLast) ||
         item_id == kUnableDropConsumeItem;
}

// is_cash_package_item 0x5B1820
[[nodiscard]] constexpr bool IsCashPackageItem(const int32_t item_id) {
  return ItemSubType(item_id) == 910;
}

// CMonsterBookMan loads every Consume/0238.img entry as a card, 0xB188D0
[[nodiscard]] constexpr bool IsMonsterCard(const int32_t item_id) {
  return ItemSubType(item_id) == 238;
}

// is_zero_weapon_item 0x6A05E0: Lapis (156) and Lazuli (157)
[[nodiscard]] constexpr bool IsZeroWeaponItem(const int32_t item_id) {
  const int32_t sub_type = ItemSubType(item_id);
  return sub_type == 156 || sub_type == 157;
}

// is_9th_event_item_lv79 0x709FD0
inline constexpr std::array<int32_t, 31> k9thEventItemsLv79 = {
    1003529, 1052457, 1082430, 1072660, 1102394, 1152088, 1132151, 1112742,
    1302212, 1312114, 1322154, 1332186, 1362060, 1372131, 1382160, 1402145,
    1412102, 1422105, 1432135, 1442173, 1452165, 1462156, 1472177, 1482138,
    1492138, 1522068, 1532073, 1542058, 1552058, 1212068, 1222063};
[[nodiscard]] constexpr bool Is9thEventItemLv79(const int32_t item_id) {
  return std::ranges::contains(k9thEventItemsLv79, item_id);
}
// GetItemPotentialOptionLevel 0x9877E0 skips the cube level for this ring
inline constexpr int32_t k9thEventRingLv79 = 1112742;

// Option level indexes aLevelData, 0 is ItemOption.img level "1"
using PotentialOptionLevels = std::array<int32_t, kPotentialOptionCount>;

// CItemInfo::GetItemPotentialOptionLevel 0x9877E0, all 0 with no template
[[nodiscard]] PotentialOptionLevels GetItemPotentialOptionLevel(
    const ItemSlotEquip& equip, const wz::ItemTemplate* item);

// The soul option's level, (weapon reqLevel - 1) / 10 in BasicStat::SetFrom
[[nodiscard]] int32_t GetSoulOptionLevel(const wz::ItemTemplate& weapon);

// Why an item came to exist or changed hands, for the audit log
enum class ItemSource : uint8_t {
  kQuest,
  kScript,
  kMobDrop,
  kReactorDrop,
  kShop,
  kCommand,
  kCreation,
  kCashShop,
  kPickup,
  kTrade,
};

[[nodiscard]] constexpr std::string_view ItemSourceName(
    const ItemSource source) {
  switch (source) {
    case ItemSource::kQuest:
      return "quest";
    case ItemSource::kScript:
      return "script";
    case ItemSource::kMobDrop:
      return "mob drop";
    case ItemSource::kReactorDrop:
      return "reactor drop";
    case ItemSource::kShop:
      return "shop";
    case ItemSource::kCommand:
      return "command";
    case ItemSource::kCreation:
      return "creation";
    case ItemSource::kCashShop:
      return "cash shop";
    case ItemSource::kPickup:
      return "pickup";
    case ItemSource::kTrade:
      return "trade";
  }
  return "unknown";
}

enum class ItemVariance : uint8_t {
  kNone,
  kNormal,
};

// A request to make one item instance. Bundles: count is the stack size
struct ItemGrant {
  int32_t item_id = 0;
  int32_t count = 1;
  ItemSource source = ItemSource::kScript;
  // 0 keeps the item without an expiry
  int64_t period_millis = 0;
  ItemVariance variance = ItemVariance::kNone;
};

enum class ItemCreateError : uint8_t {
  kUnknownItem,
  kInvalidCount,
  kNoPetData,
};

[[nodiscard]] std::string_view ItemCreateErrorName(ItemCreateError error);

// Pure: the item has sn 0, the caller assigns one when the item really exists
[[nodiscard]] std::expected<ItemSlot, ItemCreateError> CreateItem(
    const wz::ItemTemplate& item, const ItemGrant& grant, int64_t now,
    util::Rng& rng);

// Looks the template up in ItemInfo first
[[nodiscard]] std::expected<ItemSlot, ItemCreateError> CreateItem(
    const ItemGrant& grant, int64_t now, util::Rng& rng);

// Template stats with each nonzero stat moved by the drop variance
void ApplyItemVariance(ItemSlotEquipBase& equip, util::Rng& rng);

// CUserLocal::SetActiveNickItemForFirstLocalUserLoading 0x14ABD90 QR 7290
inline constexpr uint16_t kActiveNickItemQuestId = 7290;
// is_nick_item 0x6DA0D0: item id / 10000 == 370
inline constexpr int32_t kNickItemCategory = 370;

[[nodiscard]] bool IsNickItem(int32_t item_id);

// CUser+44488, restored from QR 7290 on first load
[[nodiscard]] int32_t GetActiveNickItem(
    const character::CharacterData& character);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_H_

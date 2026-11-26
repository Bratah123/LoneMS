#ifndef LONEMS_GAME_ITEM_ITEM_H_
#define LONEMS_GAME_ITEM_ITEM_H_

#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>

#include "game/character/character_stat.h"
#include "game/constants/social/mini_room_constants.h"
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

inline constexpr int32_t kGreedPendant = 1122219;

// CItemInfo::GetBundleItemInfoData 0x996D5F: slotMax defaults to 100
inline constexpr int32_t kDefaultBundleSlotMax = 100;
// GW_ItemSlotBundle nNumber is a u16 on the wire, an i16 in places
inline constexpr int32_t kMaxBundleNumber = 32'767;

// Item id / 1000000 is the tab (1 equip to 5 cash), nullopt for any other
[[nodiscard]] std::optional<inventory::InventoryType> GetInventoryType(
    int32_t item_id);

// is_rechargeable_item: throwing stars (207) and bullets (233)
[[nodiscard]] bool IsRechargeableItem(int32_t item_id);
// is_masterybook_item 0x5B1760
[[nodiscard]] bool IsMasteryBookItem(int32_t item_id);
// is_prohibit_skill_learn_item 0x165BE10
[[nodiscard]] bool IsProhibitSkillLearnItem(int32_t item_id);

// Equips and pets never stack. Bundles hold Item.wz slotMax
[[nodiscard]] int32_t GetSlotMax(const wz::ItemTemplate& item);

[[nodiscard]] bool IsOnlyItem(const wz::ItemTemplate& item);

// IsProtectedItem vtable +8: the item seal
[[nodiscard]] bool IsProtected(const ItemSlot& item);
// IsBindedItem vtable +20: the bound bit, or a trade blocked socket
[[nodiscard]] bool IsBinded(const ItemSlot& item);
// IsPossibleTradingItem vtable +24: the Karma bit lets it move once more
[[nodiscard]] bool IsStorable(const ItemSlot& item);
void SetStorable(ItemSlot& item, bool storable);
// IsTradeBlockBagItem 0x9610F0: an opened bag that still holds items
[[nodiscard]] bool IsOpenBagWithItems(
    const ItemSlot& item, const character::CharacterData& character);
// CDraggableItem::PutItem 0x6DC800 checks for a trade or shop listing
[[nodiscard]] bool CanTrade(const ItemSlot& item,
                            const character::CharacterData& character);
// A trade or shop sale used up the Karma bit
void ClearStorableAfterTrade(ItemSlot& item);
// CDraggableItem::ThrowItem 0x6DF8D0 warns these can't be taken back
[[nodiscard]] bool IsErasedWhenDropped(const ItemSlot& item,
                                       const wz::ItemTemplate& source);

// CItemInfo::IsBindedWhenEquiped 0x957AF0: Item.wz equipTradeBlock
[[nodiscard]] bool IsBindedWhenEquipped(const wz::ItemTemplate& item);
// True when equipping just bound the item
bool BindWhenEquipped(ItemSlotEquip& equip, const wz::ItemTemplate& item);
// CItemInfo::IsBindedWhenUse 0x957BF0: id / 10000 223 or Item.wz useTradeBlock
[[nodiscard]] bool IsBindedWhenUse(const wz::ItemTemplate& item);
// True when using the bag or 223 item just bound it
bool BindWhenUsed(ItemSlotBundle& bundle, const wz::ItemTemplate& item);
// CItemInfo::GetNonCombatStatExpUpWhenEquipped 0x9576C0, every trait at once
[[nodiscard]] character::NonCombatStatExp GetNonCombatStatExpUpWhenEquipped(
    const wz::ItemTemplate& item);
// The trait EXP a first equip gives, then ResetNonCombatStatExpUpItem
[[nodiscard]] character::NonCombatStatExp TakeNonCombatStatExpUp(
    ItemSlotEquip& equip, const wz::ItemTemplate& item);

// CUIKarmaDlg::PutItem 0x1043130, nullopt when the scissors may cut it
[[nodiscard]] std::optional<std::string_view> CheckKarmaScissors(
    const ItemSlot& item, const wz::ItemTemplate& source, int32_t karma_type,
    bool via_vega = false);
// Sets the Karma bit and takes one scissors use
void ApplyKarmaScissors(ItemSlot& item);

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

[[nodiscard]] bool IsExpiredGeneralItem(const ItemSlot& item,
                                        int64_t now_unix_millis);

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

// is_minigame_item 0x6D97E0
[[nodiscard]] constexpr bool IsMiniGameItem(const int32_t item_id) {
  return ItemSubType(item_id) == constants::kMiniGameItemType;
}

// get_minigame_type 0x16CC8E0
[[nodiscard]] constexpr constants::MiniRoomType GetMiniGameType(
    const int32_t item_id) {
  switch (item_id / 100 % 10) {
    case 0:
      return constants::MiniRoomType::kOmok;
    case 1:
      return constants::MiniRoomType::kMemoryGame;
    default:
      return constants::MiniRoomType::kNone;
  }
}

// is_bundle_item 0x1486280: consume, install and etc tabs
[[nodiscard]] constexpr bool IsBundleItem(const int32_t item_id) {
  const int32_t type = item_id / kItemTypeDivisor;
  return type == 2 || type == 3 || type == 4;
}

// is_jett_core_dust_item 0x55A110: CP 466 reconfigures the Core Aura
[[nodiscard]] constexpr bool IsJettCoreDustItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 5771 ||
         item_id / kItemGroupDivisor == 2940;
}

// is_jett_core_solidifier_item 0x55A0E0: CP 467 locks the Core Aura
[[nodiscard]] constexpr bool IsJettCoreSolidifierItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 5770 ||
         item_id / kItemGroupDivisor == 2943;
}

// is_jett_core_shifter_item 0x55A140: CP 468 rotates the Core Aura
[[nodiscard]] constexpr bool IsJettCoreShifterItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 5772 ||
         item_id / kItemGroupDivisor == 2945;
}

// is_pet_item 0x5B1A20
[[nodiscard]] constexpr bool IsPetItem(const int32_t item_id) {
  return ItemSubType(item_id) == 500;
}

// is_android 0x55A080
[[nodiscard]] constexpr bool IsAndroidItem(const int32_t item_id) {
  return ItemSubType(item_id) == std::to_underlying(EquipCategory::kAndroid);
}

// The Mechanical Hearts, the get_real_equip part 54 items
[[nodiscard]] constexpr bool IsMachineHeartItem(const int32_t item_id) {
  return ItemSubType(item_id) ==
         std::to_underlying(EquipCategory::kMachineHeart);
}

// is_javelin_item 0x6D9220: throwing stars
[[nodiscard]] constexpr bool IsJavelinItem(const int32_t item_id) {
  return ItemSubType(item_id) == 207;
}

// is_pellet_item 0x6D9250: bullets
[[nodiscard]] constexpr bool IsPelletItem(const int32_t item_id) {
  return ItemSubType(item_id) == 233;
}

// is_pellet_fire_item 0xD02690 / is_pellet_ice_item 0xD026C0: id / 1000
inline constexpr int32_t kPelletKindDivisor = 1000;
inline constexpr int32_t kPelletFireKind = 2331;
inline constexpr int32_t kPelletIceKind = 2332;

[[nodiscard]] constexpr bool IsPelletFireItem(const int32_t item_id) {
  return item_id / kPelletKindDivisor == kPelletFireKind;
}

[[nodiscard]] constexpr bool IsPelletIceItem(const int32_t item_id) {
  return item_id / kPelletKindDivisor == kPelletIceKind;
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

// CCashShop::OnBuySlotInc 0x5D5690: thousands digit 1 to 4 is the tab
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

// is_bridle_item 0x6D96F0
[[nodiscard]] constexpr bool IsBridleItem(const int32_t item_id) {
  return ItemSubType(item_id) == 227;
}

// is_immediate_mobsummon_item 0x6D9FE0
inline constexpr int32_t kImmediateMobSummonItem = 2100067;
[[nodiscard]] constexpr bool IsImmediateMobSummonItem(const int32_t item_id) {
  const int32_t group = item_id / kItemGroupDivisor;
  return group == 2109 || group == 2103 || item_id == kImmediateMobSummonItem;
}

// is_sheep_morph_item 0x6DA620, last is_shortcut_mappable_consume_item test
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

// get_cashslot_item_type 0x55A1D0, the 5063, 5064, 5068 and 557 cases
enum class UpgradeCashSlotItemType : int32_t {
  kNone = 0,
  kViciousHammer = 66,
  kBarrier = 85,
  kLuckyDay = 86,
  kPetLuckyDay = 87,
  kRucBarrier = 92,
  kPetRucBarrier = 93,
  kInnocent = 102,
  kScrollBarrier = 103,
  kPetScrollBarrier = 104,
  kLuckyBarrier = 106,
  kReturnEffect = 124,
};

[[nodiscard]] UpgradeCashSlotItemType GetUpgradeCashSlotItemType(
    int32_t item_id);

// get_cashslot_item_type 0x55A1D0, the potential types of its 5062 case
enum class CubeCashSlotItemType : int32_t {
  kNone = 0,
  kMiracleCube = 74,
  kMiracleCubeEx = 75,
  kLineCountMiracleCube = 77,
  kItemOptionSlotExtend = 119,
  kAdditionalUnrelease = 123,
  kMemorialCube = 127,
  kInGameCube = 129,
  kWhiteCube = 130,
  kPerfectItemOptionSlotExtend = 136,
};

// The same case's other 5062 types: 107-109, 116-118 and 126
[[nodiscard]] constexpr bool IsNonPotentialCubeGroup(const int32_t sub) {
  return (sub >= 200 && sub <= 202) || (sub >= 400 && sub <= 403) ||
         sub == 800 || sub == 801;
}

[[nodiscard]] constexpr CubeCashSlotItemType GetCubeCashSlotItemType(
    const int32_t item_id) {
  if (item_id / kItemGroupDivisor != 5062) {
    return CubeCashSlotItemType::kNone;
  }
  const int32_t sub = item_id % kItemGroupDivisor;
  switch (sub) {
    case 1:
    case 3:
      return CubeCashSlotItemType::kLineCountMiracleCube;
    case 9:
      return CubeCashSlotItemType::kInGameCube;
    case 10:
      return CubeCashSlotItemType::kWhiteCube;
    case 90:
      return CubeCashSlotItemType::kMemorialCube;
    case 100:
    case 101:
    case 103:
      return CubeCashSlotItemType::kMiracleCubeEx;
    case 300:
      return CubeCashSlotItemType::kPerfectItemOptionSlotExtend;
    case 301:
      return CubeCashSlotItemType::kItemOptionSlotExtend;
    case 500:
    case 501:
      return CubeCashSlotItemType::kAdditionalUnrelease;
    default:
      break;
  }
  return IsNonPotentialCubeGroup(sub) ? CubeCashSlotItemType::kNone
                                      : CubeCashSlotItemType::kMiracleCube;
}

// get_cashslot_item_type 0x55A1D0, the megaphone types of its 507 and 539 cases
enum class SpeakerCashSlotItemType : int32_t {
  kNone = 0,
  kSpeakerChannel = 12,
  kSpeakerWorld = 13,
  kItemSpeaker = 14,
  kSkullSpeakerWorld = 45,
  kArtSpeakerWorld = 61,
  kCakeSpeakerWorld = 83,
  kPieSpeakerWorld = 84,
  kAvatarMegaphone = 128,
  kGhostAvatarMegaphone = 142,
};

// The MapleTV (5075000-5) and SpeakerBridge (5078) types stay kNone
[[nodiscard]] constexpr SpeakerCashSlotItemType GetSpeakerCashSlotItemType(
    const int32_t item_id) {
  constexpr int32_t kAvatarMegaphoneItemGroup = 539;
  constexpr int32_t kGhostAvatarMegaphoneSub = 10;
  constexpr int32_t kMapleTvLastKind = 5;
  const int32_t group = item_id / kItemGroupDivisor;
  if (group / 10 == kAvatarMegaphoneItemGroup) {
    return item_id % kItemGroupDivisor == kGhostAvatarMegaphoneSub
               ? SpeakerCashSlotItemType::kGhostAvatarMegaphone
               : SpeakerCashSlotItemType::kAvatarMegaphone;
  }
  switch (group) {
    case 5071:
      return SpeakerCashSlotItemType::kSpeakerChannel;
    case 5072:
      return SpeakerCashSlotItemType::kSpeakerWorld;
    case 5074:
      return SpeakerCashSlotItemType::kSkullSpeakerWorld;
    case 5075:
      return item_id % 10 > kMapleTvLastKind
                 ? SpeakerCashSlotItemType::kItemSpeaker
                 : SpeakerCashSlotItemType::kNone;
    case 5076:
      return SpeakerCashSlotItemType::kItemSpeaker;
    case 5077:
      return SpeakerCashSlotItemType::kArtSpeakerWorld;
    case 5079:
      if (item_id % 10 == 1) {
        return SpeakerCashSlotItemType::kCakeSpeakerWorld;
      }
      return item_id % 10 == 2 ? SpeakerCashSlotItemType::kPieSpeakerWorld
                               : SpeakerCashSlotItemType::kNone;
    default:
      return SpeakerCashSlotItemType::kNone;
  }
}

// get_cashslot_item_type 0x55A1D0 case 537: type 34, the chalkboard
[[nodiscard]] constexpr bool IsADBoardItem(const int32_t item_id) {
  constexpr int32_t kADBoardItemSubType = 537;
  return item_id / kItemSubTypeDivisor == kADBoardItemSubType;
}

// is_new_option_weight_free_miracle_cube_item 0x6DA4C0
inline constexpr std::array<int32_t, 7> kNewOptionWeightFreeMiracleCubes = {
    2711003, 2711004, 2711005, 2711006, 2711007, 2710002, 2710003};
// is_craftsman_free_miracle_cube_item 0x6DA500 in is_free_miracle_cube_item
inline constexpr std::array<int32_t, 5> kTimeLimitedFreeMiracleCubes = {
    2710002, 2710003, 2710007, 2710004, 2710005};
// is_free_miracle_cube_item 0x6DA530, its first three ids
inline constexpr std::array<int32_t, 3> kOccultFreeMiracleCubes = {
    2710000, 2711000, 2711001};

// is_free_miracle_cube_item 0x6DA530: the Use tab cubes CP 213 sends
[[nodiscard]] constexpr bool IsFreeMiracleCubeItem(const int32_t item_id) {
  return std::ranges::contains(kOccultFreeMiracleCubes, item_id) ||
         std::ranges::contains(kNewOptionWeightFreeMiracleCubes, item_id) ||
         std::ranges::contains(kTimeLimitedFreeMiracleCubes, item_id);
}

// is_legendary_grade_available_cube 0x70A270
inline constexpr std::array<int32_t, 11> kLegendaryGradeAvailableCubes = {
    5062002, 5062003, 5062005, 5062006, 5062009, 5062010,
    5062090, 5062103, 2710003, 2711004, 2711006};
[[nodiscard]] constexpr bool IsLegendaryGradeAvailableCube(
    const int32_t item_id) {
  return std::ranges::contains(kLegendaryGradeAvailableCubes, item_id);
}

// is_release_item 0x6D95A0: the magnifying glasses
[[nodiscard]] constexpr bool IsReleaseItem(const int32_t item_id) {
  return ItemSubType(item_id) == 246;
}

// is_item_option_slot_extend_item 0x6DA570: Use stamps and cash type 119
[[nodiscard]] constexpr bool IsItemOptionSlotExtendItem(const int32_t item_id) {
  return item_id / 100 == 20495 ||
         GetCubeCashSlotItemType(item_id) ==
             CubeCashSlotItemType::kItemOptionSlotExtend;
}

// is_cash_cube 0xE93520: the Red and the Black Cube
[[nodiscard]] constexpr bool IsCashCube(const int32_t item_id) {
  const CubeCashSlotItemType type = GetCubeCashSlotItemType(item_id);
  return type == CubeCashSlotItemType::kInGameCube ||
         type == CubeCashSlotItemType::kWhiteCube;
}

// GetCubeBonusItemID 0x140DE30: the fragment a cash cube gives
[[nodiscard]] int32_t GetCubeBonusItemId(int32_t cube_id);

// is_upgrade_item 0x6D9370
[[nodiscard]] constexpr bool IsUpgradeItem(const int32_t item_id) {
  const int32_t sub_type = ItemSubType(item_id);
  return sub_type == 204 || sub_type == 257 || sub_type == 264 ||
         sub_type == 261;
}

// is_event_upgrade_item 0x6D92E0
[[nodiscard]] constexpr bool IsEventUpgradeItem(const int32_t item_id) {
  return ItemSubType(item_id) == 257;
}

// is_extend_upgrade_item 0x6D9310
[[nodiscard]] constexpr bool IsExtendUpgradeItem(const int32_t item_id) {
  return ItemSubType(item_id) == 264;
}

// is_two_hand_weapon_upgrade_item 0x6D9340: 261 two handed and Gollux scrolls
[[nodiscard]] constexpr bool IsUpgradeItem261(const int32_t item_id) {
  return ItemSubType(item_id) == 261;
}

// is_hyper_upgrade_item 0x6D93B0
[[nodiscard]] constexpr bool IsHyperUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20493;
}

// GetHyperUpgradeType 0x95C860: id / 10 204936 is the amazing star scroll
[[nodiscard]] constexpr bool IsAmazingHyperUpgradeItem(const int32_t item_id) {
  return item_id / 10 == 204936;
}

// is_exitem_upgrade_item 0x6D93E0
[[nodiscard]] constexpr bool IsExItemUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20487;
}

// is_itemoption_upgrade_item 0x6D9410
[[nodiscard]] constexpr bool IsItemOptionUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20494;
}

// is_unique_upgrade_item 0x6D9440
[[nodiscard]] constexpr bool IsUniqueUpgradeItem(const int32_t item_id) {
  return item_id / 10 == 204975;
}

// is_epic_upgrade_item 0x6D9470
[[nodiscard]] constexpr bool IsEpicUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20497 && !IsUniqueUpgradeItem(item_id);
}

// is_growth_option_enchant_item 0x6D94B0
[[nodiscard]] constexpr bool IsGrowthOptionEnchantItem(const int32_t item_id) {
  return item_id / 100 == 20485;
}

// is_passive_skill_option_enchant_item 0x6D94E0
[[nodiscard]] constexpr bool IsPassiveSkillOptionEnchantItem(
    const int32_t item_id) {
  return item_id / 100 == 20486;
}

// is_additional_option_upgrade_item 0x6D9510
[[nodiscard]] constexpr bool IsAdditionalOptionUpgradeItem(
    const int32_t item_id) {
  return item_id / 100 == 20483 && item_id > 2048304;
}

// is_itemskillsocket_upgrade_item 0x6D9540
[[nodiscard]] constexpr bool IsItemSkillSocketUpgradeItem(
    const int32_t item_id) {
  return item_id / kItemGroupDivisor == 2590;
}

// is_itemskilloption_upgrade_item 0x6D9570
[[nodiscard]] constexpr bool IsItemSkillOptionUpgradeItem(
    const int32_t item_id) {
  return item_id / kItemGroupDivisor == 2591;
}

// is_hammer_upgrade_item 0x6D95D0
[[nodiscard]] constexpr bool IsHammerUpgradeItem(const int32_t item_id) {
  return ItemSubType(item_id) == 247;
}

// The Vicious' Hammer, get_cashslot_item_type case 557
[[nodiscard]] constexpr bool IsViciousHammerItem(const int32_t item_id) {
  return ItemSubType(item_id) == 557;
}

// is_all_equip_upgrade_item 0x709C70
[[nodiscard]] constexpr bool IsAllEquipUpgradeItem(const int32_t item_id) {
  return item_id / 100 == 20481;
}

// is_lucky_day_item 0x6DA310
[[nodiscard]] bool IsLuckyDayItem(int32_t item_id);
// is_ruc_barrier_item 0x6DA350
[[nodiscard]] bool IsRucBarrierItem(int32_t item_id);
// is_scroll_barrier_item 0x6DA390
[[nodiscard]] bool IsScrollBarrierItem(int32_t item_id);
// is_upgrade_assist_item 0x6DA410
[[nodiscard]] bool IsUpgradeAssistItem(int32_t item_id);
// is_innocent_upgrade_item 0x6DA480
[[nodiscard]] bool IsInnocentUpgradeItem(int32_t item_id);

// is_pet_equip_barrier_item 0x6DA3D0
[[nodiscard]] constexpr bool IsPetEquipBarrierItem(const int32_t item_id) {
  return item_id / kItemGroupDivisor == 5068 || item_id == 2530003 ||
         item_id == 2532001 || item_id == 2533001;
}

// is_monsterbattle_equip_item 0x6ACEF0
[[nodiscard]] constexpr bool IsMonsterBattleEquipItem(const int32_t item_id) {
  const int32_t sub_type = ItemSubType(item_id);
  return sub_type >= 184 && sub_type <= 189;
}

// is_pet_equip_item 0x6ACF40
[[nodiscard]] constexpr bool IsPetEquipItem(const int32_t item_id) {
  return item_id / 100'000 == 18 && !IsMonsterBattleEquipItem(item_id);
}

// is_machine_heart 0x709C40
[[nodiscard]] constexpr bool IsMachineHeart(const int32_t item_id) {
  return ItemSubType(item_id) == 167;
}

// is_medal_item 0x6DA1E0
[[nodiscard]] constexpr bool IsMedalItem(const int32_t item_id) {
  return ItemSubType(item_id) == 114;
}

// is_unbreakable_subweapon 0x6D91B0
[[nodiscard]] constexpr bool IsUnbreakableSubWeapon(const int32_t item_id) {
  const int32_t sub_id = item_id - 1'350'000;
  return item_id / 1000 == 1099 || item_id / 1000 == 1098 ||
         (ItemSubType(item_id) == 135 && sub_id >= 2500 && sub_id < 2800) ||
         item_id / 100 == 13530;
}

// is_new_sub_weapon 0x560F00: the job secondaries and is_fox_stone 0x560ED0
[[nodiscard]] bool IsNewSubWeapon(int32_t item_id);

// is_sub_weapon 0x91FFE0
[[nodiscard]] bool IsSubWeapon(int32_t item_id);

// is_zero_sub_weapon_item 0x471C00
[[nodiscard]] constexpr bool IsZeroSubWeaponItem(const int32_t item_id) {
  return ItemSubType(item_id) == 156;
}

// is_long_coat 0x471BE0
[[nodiscard]] constexpr bool IsLongCoat(const int32_t item_id) {
  return ItemSubType(item_id) == 105;
}

// is_nebulite_item 0x6DAA00
[[nodiscard]] constexpr bool IsNebuliteItem(const int32_t item_id) {
  return ItemSubType(item_id) == 306;
}

// is_socket_creator_item 0x6DAA30: the Alien Socket Creator family
[[nodiscard]] constexpr bool IsSocketCreatorItem(const int32_t item_id) {
  return ItemSubType(item_id) == 293;
}

// is_wedding_ring_item 0x6D9BF0: rings no socket, cube or wear check accepts
[[nodiscard]] constexpr bool IsSocketBlockedRing(const int32_t item_id) {
  return item_id / 100 == 11123 || item_id == 1112803 || item_id == 1112806 ||
         item_id == 1112807;
}

// is_tuc_ignore_item 0x6D9DE0
[[nodiscard]] bool IsTucIgnoreItem(int32_t item_id);

// is_correct_upgrade_equip 0x70A410
[[nodiscard]] bool IsCorrectUpgradeEquip(int32_t scroll_id, int32_t equip_id);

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
  // Each stat the higher of two kNormal rolls, a craft's better attributes
  kBetter,
};

// KMST ITEMVARIATIONOPTION, the Item.wz reward/<n>/variable values
enum class ItemVariationOption : int32_t {
  kNone = 0,
  kBetter = 1,
  kNormal = 2,
  kGreat = 3,
  kPerfect = 4,
};

// Great and perfect have no wider roll here, so they take kBetter
[[nodiscard]] constexpr ItemVariance VarianceOfVariationOption(
    const int32_t option) {
  switch (static_cast<ItemVariationOption>(option)) {
    case ItemVariationOption::kNone:
      return ItemVariance::kNone;
    case ItemVariationOption::kNormal:
      return ItemVariance::kNormal;
    case ItemVariationOption::kBetter:
    case ItemVariationOption::kGreat:
    case ItemVariationOption::kPerfect:
      return ItemVariance::kBetter;
  }
  return ItemVariance::kNone;
}

// kDropRoll may give a new equip a hidden potential, as a mob drop does
enum class ItemPotential : uint8_t {
  kNone,
  kDropRoll,
  kGuaranteedDropRoll,
};

// A request to make one item instance. Bundles: count is the stack size
struct ItemGrant {
  int32_t item_id = 0;
  int32_t count = 1;
  ItemSource source = ItemSource::kScript;
  // 0 keeps the item without an expiry
  int64_t period_millis = 0;
  ItemVariance variance = ItemVariance::kNone;
  ItemPotential potential = ItemPotential::kNone;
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
void ApplyBetterItemVariance(ItemSlotEquipBase& equip, util::Rng& rng);

// CUserLocal::SetActiveNickItemForFirstLocalUserLoading 0x14ABD90 QR 7290
inline constexpr uint16_t kActiveNickItemQuestId = 7290;
// is_nick_item 0x6DA0D0: item id / 10000 == 370
inline constexpr int32_t kNickItemCategory = 370;

[[nodiscard]] bool IsNickItem(int32_t item_id);

// SendActiveEffectItemChange 0x16FFBA0: is_effect_item, is_etc_effect_item
[[nodiscard]] constexpr bool IsActiveEffectItem(const int32_t item_id) {
  return item_id / 10'000 == 501 || item_id / 10'000 == 429;
}

// CUser+44488, restored from QR 7290 on first load
[[nodiscard]] int32_t GetActiveNickItem(
    const character::CharacterData& character);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_H_

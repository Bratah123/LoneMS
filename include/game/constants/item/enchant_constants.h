#ifndef LONEMS_GAME_CONSTANTS_ITEM_ENCHANT_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_ENCHANT_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// CP 214 u8 sub, the CEquipmentEnchantTab* senders
enum class EquipmentEnchantRequest : uint8_t {
  kScrollUpgrade = 0,
  kHyperUpgrade = 1,
  kTransmission = 2,
  kScrollUpgradeDisplay = 0x32,
  kScrollUpgradeRefresh = 0x33,
  kHyperUpgradeDisplay = 0x34,
  kMiniGameDisplay = 0x35,
};

// LP 319 u8 sub, CUIEquipmentEnchant::OnPacket 0xEB6FC0
enum class EquipmentEnchantResult : uint8_t {
  kScrollUpgradeDisplay = 50,
  kScrollUpgradeFever = 51,
  kHyperUpgradeDisplay = 52,
  kMiniGameDisplay = 53,
  kScrollUpgradeResult = 100,
  kHyperUpgradeResult = 101,
  kScrollVestigeCompensation = 102,
  kTransmissionResult = 103,
  kUnknownFailResult = 104,
};

// LP 445 u8 result, CItemInfo::GetUpgradeSuccessMessage 0x971D30
enum class ItemUpgradeResult : uint8_t {
  kFail = 0,
  kSuccess = 1,
  kDestroyed = 2,
  kRefused = 3,
};

// LP 319/100 u32, _GetScrollMsg 0xEB3A20
enum class ScrollUpgradeResult : uint32_t {
  kFail = 0,
  kSuccess = 1,
};

// LP 319/101, CResultDlg::_GetUpgradeResultString 0xEB3AA0 strings 12217-12220
enum class HyperUpgradeResult : uint32_t {
  kFailKeep = 0,
  kSuccess = 1,
  kDestroyed = 2,
  kFailDrop = 3,
};

// LP 1196 u8 mode, CUIGoldHammer::OnItemUpgradeResult 0xF93780
enum class GoldHammerResult : uint8_t {
  kSuccess = 0,
  kFail = 1,
  kDone = 2,
  kError = 3,
};

// LP 1196 mode 3 and LP 1233 mode 164 u32, strings 5954, 5955, 5959
enum class HammerRefusal : uint32_t {
  kNotUpgradable = 1,
  kAlreadyMax = 2,
  kViciousBlocked = 3,
};

// LP 1233 CUIViciousHammer::OnItemUpgradeResult 0xF94850: 162 needs r 0
enum class ViciousHammerResult : uint8_t {
  kGauge = 162,
  kDone = 163,
  kError = 164,
};

// CWvsContext::UI_Open 0x16AFBC0 type 201 (case 128), CUIEquipmentEnchant
inline constexpr uint16_t kEquipmentEnchantUiType = 201;
// The same case refuses a level below 20
inline constexpr uint8_t kEquipmentEnchantMinLevel = 20;

// Spell Trace, the window's currency (_ResetPossession 0x71EF50)
inline constexpr int32_t kSpellTraceItemId = 4001832;

// One upgrade request at most this often per user, over the 500 ms client
inline constexpr auto kUpgradeRequestInterval = std::chrono::milliseconds(100);

// The server runs no Spell Trace fever time, so LP 336 is never sent
inline constexpr bool kScrollUpgradeFever = false;
// LP 319/52 u8: the star catching mini game is offered
inline constexpr bool kHyperUpgradeMiniGameDisabled = false;

// Lucky Day adds this many percent to the next scroll (String.wz 2530000)
inline constexpr int32_t kLuckyDayBonusPercent = 10;
inline constexpr int32_t kMaxSuccessPercent = 100;
// CheckEQPLevelForUpgrade 0x986670 default reqEquipLevelMax
inline constexpr int32_t kDefaultReqEquipLevelMax = 250;
// EquipHelper::_CheckModifyEquipItem_UpgradeAssist_Barrier 0x7108C0 star cap
inline constexpr uint8_t kBarrierMaxChuc = 12;

// Chaos scrolls move each owned stat by up to this much, incRandVol by more
inline constexpr int32_t kChaosStatRange = 5;
inline constexpr int32_t kChaosIncRandVolStatRange = 7;
// Chaos moves max HP and MP by ten times the stat range
inline constexpr int32_t kChaosHpMpMultiplier = 10;

// Golden Hammer and Vicious' Hammer, EQUIPITEM+1312 IUCMax default
inline constexpr int32_t kDefaultIucMax = 2;
// CDraggableItem::PutItem(CUIGoldHammer*) 0x6DD6C0 refuses these with 5959
inline constexpr std::array<int32_t, 2> kHammerBlockedItems = {1122000,
                                                               1122076};

// The Spell Trace tiers of a weapon and the percent each succeeds
inline constexpr std::array<int32_t, 4> kSpellTraceWeaponChances = {100, 70, 30,
                                                                    15};
inline constexpr std::array<int32_t, 3> kSpellTraceArmorChances = {100, 70, 30};
// Spell Trace cost is this base plus the equip level times the tier
inline constexpr int32_t kSpellTraceBaseCost = 30;
// Innocence and Clean Slate tiers, for an equip with used slots
inline constexpr int32_t kSpellTraceInnocenceCost = 1337;
inline constexpr int32_t kSpellTraceInnocenceChance = 30;
inline constexpr int32_t kSpellTraceCleanSlateCost = 200;
inline constexpr int32_t kSpellTraceCleanSlateChance = 5;
// The scroll tab shows at most this many tiers (4 plus the two slot ones)
inline constexpr size_t kMaxSpellTraceUnits = 6;
// Etc.wz ScrollIcon.img icons the tiers show
inline constexpr int32_t kSpellTraceNormalIcon = 0;
inline constexpr int32_t kSpellTraceInnocenceIcon = 1;
inline constexpr int32_t kSpellTraceCleanSlateIcon = 2;
// Weapon tier stats by tier plus the level step: attack, then main stat
inline constexpr std::array<int32_t, 6> kSpellTraceWeaponAttack = {1, 2, 3,
                                                                   5, 7, 9};
inline constexpr std::array<int32_t, 6> kSpellTraceWeaponStat = {0, 0, 1,
                                                                 2, 3, 4};
inline constexpr std::array<int32_t, 4> kSpellTraceGloveAttack = {0, 1, 2, 3};
inline constexpr std::array<int32_t, 4> kSpellTraceGloveDefense = {3, 0, 0, 0};
inline constexpr std::array<int32_t, 5> kSpellTraceAccessoryStat = {1, 1, 2, 3,
                                                                    5};
inline constexpr std::array<int32_t, 5> kSpellTraceArmorStat = {1, 2, 3, 5, 7};
inline constexpr std::array<int32_t, 5> kSpellTraceArmorHp = {5, 20, 30, 70,
                                                              120};
inline constexpr std::array<int32_t, 5> kSpellTraceArmorDefense = {1, 2, 4, 7,
                                                                   10};
// A main stat tier gives max HP this many times its value
inline constexpr int32_t kSpellTraceHpPerStat = 50;
// Equip level steps that raise the tiers by one
inline constexpr int32_t kSpellTraceLevelStep1 = 60;
inline constexpr int32_t kSpellTraceLevelStep2 = 120;
inline constexpr int32_t kSpellTraceGloveLevelStep = 70;

// GetHyperUpgradeCapacity 0x98D0B0 and CheckHyperUpgrade 0x98D1F0
inline constexpr uint8_t kMaxHyperUpgrade = 15;
// Star Force success per 1000, by the current stars
inline constexpr std::array<int32_t, kMaxHyperUpgrade> kHyperUpgradeSuccess = {
    950, 900, 850, 850, 800, 750, 700, 650, 600, 550, 450, 350, 300, 300, 300};
// Star Force destruction per 1000 of every attempt, by the current stars
inline constexpr std::array<int32_t, kMaxHyperUpgrade> kHyperUpgradeDestroy = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 14, 14};
inline constexpr std::array<int32_t, kMaxHyperUpgrade>
    kSuperiorHyperUpgradeSuccess = {500, 500, 450, 400, 400, 400, 400, 400,
                                    400, 370, 350, 350, 30,  20,  10};
inline constexpr std::array<int32_t, kMaxHyperUpgrade>
    kSuperiorHyperUpgradeDestroy = {0,  0,  0,   0,   0,   18,  30, 42,
                                    60, 95, 130, 162, 485, 490, 500};
inline constexpr int32_t kPermille = 1000;
// A fail drops a star above this many stars, except at the safe steps
inline constexpr uint8_t kHyperUpgradeDropFloor = 5;
inline constexpr uint8_t kHyperUpgradeSafeStep = 10;
// This many fails in a row on one item make the next attempt certain
inline constexpr int32_t kHyperUpgradeChanceTimeFails = 2;
// A won star catching mini game multiplies success by this
inline constexpr double kMiniGameSuccessRate = 1.045;
// LP 319/53 u8 game type, CHyperUpgradeMiniGame ctor 0x71C390 +448
inline constexpr uint8_t kMiniGameType = 0;
// Star Force cost: 1000 plus level cubed times (stars + 1), over this
inline constexpr double kHyperUpgradeCostBase = 1000;
inline constexpr double kHyperUpgradeCostDivisor = 25;
// From 10 stars the step factor is (stars + 1) to this power, over 400
inline constexpr uint8_t kHyperUpgradeCostHighStep = 10;
inline constexpr double kHyperUpgradeCostHighPower = 2.7;
inline constexpr double kHyperUpgradeCostHighDivisor = 400;
// A superior item costs its level to this power
inline constexpr double kSuperiorHyperUpgradeCostPower = 3.56;

// CheckUpgradeToExItemEquipItem 0x70E860 reads at most 4 groups
inline constexpr size_t kMaxExGradeLines = 4;
// The same loop divides nExGradeOption by 1000 per group
inline constexpr int64_t kExGradeOptionGroupBase = 1000;
// A group is the line type times this plus the tier
inline constexpr int32_t kExGradeLineTypeBase = 10;
// A rebirth flame adds 1 to 4 lines
inline constexpr int32_t kMinExGradeLines = 1;
// Flame grades 1 to 4. A grade g line rolls a tier from g to g + 2
inline constexpr int32_t kMinExGrade = 1;
inline constexpr int32_t kMaxExGrade = 4;
inline constexpr int32_t kExGradeTierSpan = 2;
// The highest tier a saved line may hold
inline constexpr int32_t kMaxExGradeTier = 7;
// Grades 1, 2 and 3 for a flame whose exGrade is below 1 (2048703's list)
inline constexpr std::array<int32_t, 3> kExGradeWeights = {50, 40, 10};
// One STR, DEX, INT, LUK, DEF, accuracy or avoid step per this many levels
inline constexpr int32_t kExGradeStatLevelStep = 20;
// One paired stat or weapon attack step per this many levels
inline constexpr int32_t kExGradeDoubleStatLevelStep = 40;
// Max HP and MP lines give the tier times the level times this
inline constexpr int32_t kExGradeHpMpPerLevel = 3;
// A weapon attack line adds this many percent of the base attack per tier
inline constexpr int32_t kExGradePercentBase = 100;
// A boss damage line gives this many percent per tier
inline constexpr int32_t kExGradeBossDamagePerTier = 2;
// A level reduction line lowers the requirement this much per tier
inline constexpr int32_t kExGradeReduceReqPerTier = 5;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_ENCHANT_CONSTANTS_H_

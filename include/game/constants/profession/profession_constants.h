#ifndef LONEMS_GAME_CONSTANTS_PROFESSION_PROFESSION_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_PROFESSION_PROFESSION_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants::profession {

inline constexpr int32_t kHerbalism = 92000000;
inline constexpr int32_t kMining = 92010000;
inline constexpr int32_t kSmithing = 92020000;
inline constexpr int32_t kAccessoryCrafting = 92030000;
inline constexpr int32_t kAlchemy = 92040000;
inline constexpr std::array<int32_t, 5> kMakingSkills = {
    kHerbalism, kMining, kSmithing, kAccessoryCrafting, kAlchemy};
inline constexpr std::array<int32_t, 3> kCraftingSkills = {
    kSmithing, kAccessoryCrafting, kAlchemy};

// CSkillInfo::GetMakingSkillProficiency 0xCD62A0: level in the high byte
inline constexpr int32_t kMakingSkillLevelShift = 24;
inline constexpr int32_t kMakingSkillProficiencyMask = 0xFFFFFF;
// KMST MAKING_SKILL_EXPERTLEVEL, the cap of Herbalism and Mining
inline constexpr int32_t kExpertLevel = 10;
// KMST MAKING_SKILL_MASTERLEVEL. IsAbleToBeUsedBy 0xA36B40 StringPool 8470
inline constexpr int32_t kMasterCraftsmanLevel = 11;
// KMST MAKING_SKILL_MEISTERLEVEL. CUserLocal::Init 0x152EE68 picks the aura
inline constexpr int32_t kMeisterLevel = 12;

// KMST ONEDAY_MAX_FATIGUE. IsAbleToBeUsedBy 0xA3719E and FindGatherReactor
inline constexpr int32_t kMaxFatigue = 200;

// KMST DISTANCE_FROM_MAKING_TOOL. CUIMakingSkill::IsAbleToMake 0x1064080
inline constexpr int32_t kMakingToolDistance = 300;
// The prefix of every reqMapObjectTag, production_<skill id>
inline constexpr std::string_view kProductionTagPrefix = "production_";

// get_gather_base_tool_item 0x63CFA0: the Shovel and the Pickaxe
inline constexpr int32_t kBaseHerbTool = 1502000;
inline constexpr int32_t kBaseMineTool = 1512000;
// get_gather_reactor_type_from_id 0x63CF30: reactor id / 100000
inline constexpr int32_t kGatherReactorTypeDivisor = 100'000;
inline constexpr int32_t kHerbReactorType = 1;
inline constexpr int32_t kVeinReactorType = 2;
// is_gather_tool_item 0x471A60, is_herbtool_item 0x91FDD0, 0x91FD90
inline constexpr int32_t kHerbToolCategory = 150;
inline constexpr int32_t kMineToolCategory = 151;
// FindGatherReactor 0xC1F500: the reactor event type that can be gathered
inline constexpr int32_t kGatherEventType = 8;
// FindGatherReactor 0xC1F500 widens the reactor layer by 60 x and 30 y
inline constexpr int32_t kGatherRectMarginX = 60;
inline constexpr int32_t kGatherRectMarginY = 30;

// CPersonalMapObjectPoolCli install checks (IsAbleToInstallDecomposerAt)
inline constexpr int32_t kDecomposerSpacing = 150;
inline constexpr int32_t kDecomposerNpcSpacing = 75;
// CWvsContext::SendDecomposerRequest 0x167A310 fee range
inline constexpr int32_t kMinDecomposerFee = 1;
inline constexpr int32_t kMaxDecomposerFee = 99'999;
// CP 680 take-down value
inline constexpr int32_t kDecomposerTakeDown = -1;
// CDecomposerCli::Init: Install 3049xxx (item / 1000)
inline constexpr int32_t kDecomposerItemPrefix = 3049;

// Equip nAttribute bit the client shows as crafted by a making skill
inline constexpr uint16_t kEquipAttributeMadeByMakingSkill = 0x80;
// Bundle nAttribute bit of a crafted item
inline constexpr uint16_t kBundleAttributeMadeByMakingSkill = 0x10;
// Equip nSpecialAttribute: made by a Meister / a Master Craftsman
inline constexpr uint16_t kEquipSpecialAttributeMeister = 0x20;
inline constexpr uint16_t kEquipSpecialAttributeMasterCraftsman = 0x40;

// Learning: Quest 3194 lvmin and its 2nd job list
inline constexpr int32_t kLearnMinLevel = 35;
inline constexpr int32_t kLearnMinJobLevel = 2;
// Quest 3199 Say: both gathering skills and one crafting skill
inline constexpr int32_t kMaxKnownProfessions = 3;
inline constexpr int32_t kMaxKnownCraftingProfessions = 1;
// Grant's Master of X quests 7930-7954: 7930 + 5 * family + level - 5
inline constexpr int32_t kMasterOfQuestBase = 7930;
inline constexpr int32_t kMasterOfQuestsPerFamily = 5;
inline constexpr int32_t kMasterOfQuestFirstLevel = 5;

// A gather claim the client never ended is released after this
inline constexpr std::chrono::seconds kGatherClaimTimeout{10};
// CAvatar::CalcActionSpeedByRate 0x561870: clamp(1600 / incSpeed - 10, 2, 10)
inline constexpr int32_t kActionSpeedRateBase = 1600;
inline constexpr int32_t kActionSpeedOffset = 10;
inline constexpr int32_t kMinActionSpeed = 2;
inline constexpr int32_t kMaxActionSpeed = 10;
// RegisterGatheringToolItem 0x96A230 loader default
inline constexpr int32_t kDefaultGatheringToolIncSpeed = 100;
// The gather swing is (speed + 10) * ACTIONDATA tTotalDelay / 16
inline constexpr int32_t kActionSpeedDivisor = 16;
// Character.wz 00002000.img gather0 / gather1: frames of 90 + 3 x 210 ms
inline constexpr int32_t kGatherActionTotalDelay = 720;
// 00002000.img herbalism_jaguar / mining_mechanic: one 180 ms frame
inline constexpr int32_t kGatherVehicleActionTotalDelay = 180;
// A complete gather lasts at least this share of its swings after LP 635
inline constexpr int32_t kGatherTotalTimePercent = 75;
// A CP 672 sooner than this share of a swing is not counted
inline constexpr int32_t kGatherHitIntervalPercent = 50;
// Server reach around the reactor's origin, wider than the client's rect
inline constexpr int32_t kGatherReachX = 160;
inline constexpr int32_t kGatherReachY = 110;
inline constexpr int32_t kToolRangeSlack = 30;
inline constexpr std::chrono::milliseconds kGaugeSlack{500};
inline constexpr std::chrono::milliseconds kMaxMakingGaugeTime{60'000};
inline constexpr size_t kMaxRelayUolLength = 128;
inline constexpr std::string_view kMakingRelayUolPrefix =
    "Effect/BasicEff.img/professions/";
inline constexpr std::chrono::seconds kMeisterToggleInterval{1};
inline constexpr std::chrono::seconds kDecomposerRequestInterval{1};

// Fatigue a gather adds, none on a notFatigue reactor
inline constexpr int32_t kGatherFatigue = 1;
inline constexpr int32_t kFatigueRestPerHour = 20;
// Proficiency a gather gives at a reactor no more than 2 levels below
inline constexpr int32_t kGatherIncProficiency = 20;
inline constexpr int32_t kGatherProficiencyLevelGap = 2;
// Trait EXP a successful gather gives (Empathy for herbs, Insight for veins)
inline constexpr int32_t kGatherTraitExp = 2;
// Diligence a craft gives: 2^(min(recipe level, 10) + 2)
inline constexpr int32_t kCraftTraitExpLevelCap = 10;
inline constexpr int32_t kCraftTraitExpShift = 2;

// Extraction yield of 92049000 by the equip's reqLevel
inline constexpr int32_t kBasicCrystal = 4021013;
inline constexpr int32_t kIntermediateCrystal = 4021014;
inline constexpr int32_t kAdvancedCrystal = 4021015;
inline constexpr int32_t kSuperiorCrystal = 4021016;
inline constexpr int32_t kPhilosopherStone = 4021021;
inline constexpr int32_t kBasicCrystalMaxLevel = 60;
inline constexpr int32_t kIntermediateCrystalMaxLevel = 90;
inline constexpr int32_t kAdvancedCrystalMaxLevel = 120;
inline constexpr int32_t kHigherCrystalChancePercent = 10;
inline constexpr int32_t kPhilosopherStoneChancePercent = 1;
inline constexpr int32_t kMaxCrystalYield = 2;

// CWvsContext::OnChangeSkillRecordResult: -1 removes the record
inline constexpr int32_t kRemovedRecordValue = -1;

// Reactor.wz templates no Map.wz field places, spawned in hunting fields
inline constexpr int32_t kGoldFlowerReactor = 100011;
inline constexpr int32_t kHeartstoneReactor = 200011;
inline constexpr int32_t kMysteriousHerbReactor = 100012;
inline constexpr int32_t kMysteriousVeinReactor = 200012;
inline constexpr int32_t kMysteriousLegendaryHerbReactor = 100013;
inline constexpr int32_t kMysteriousLegendaryVeinReactor = 200013;
// A field whose lowest mob is below this level spawns none
inline constexpr int32_t kRareGatherMinMobLevel = 30;
inline constexpr int32_t kMysteriousGatherMinMobLevel = 100;
struct RareGatherReactor {
  int32_t template_id = 0;
  int32_t weight = 0;
  // The field's lowest mob level it needs
  int32_t min_mob_level = 0;
};
inline constexpr std::array<RareGatherReactor, 6> kRareGatherReactors = {{
    {.template_id = kGoldFlowerReactor,
     .weight = 30,
     .min_mob_level = kRareGatherMinMobLevel},
    {.template_id = kHeartstoneReactor,
     .weight = 30,
     .min_mob_level = kRareGatherMinMobLevel},
    {.template_id = kMysteriousHerbReactor,
     .weight = 15,
     .min_mob_level = kMysteriousGatherMinMobLevel},
    {.template_id = kMysteriousVeinReactor,
     .weight = 15,
     .min_mob_level = kMysteriousGatherMinMobLevel},
    {.template_id = kMysteriousLegendaryHerbReactor,
     .weight = 5,
     .min_mob_level = kMysteriousGatherMinMobLevel},
    {.template_id = kMysteriousLegendaryVeinReactor,
     .weight = 5,
     .min_mob_level = kMysteriousGatherMinMobLevel},
}};
// A field without one gets one after a random time in this range
inline constexpr std::chrono::minutes kRareGatherSpawnDelayMin{30};
inline constexpr std::chrono::minutes kRareGatherSpawnDelayMax{60};
// Floor points tried for one this far from every reactor and rune stone
inline constexpr int32_t kRareGatherPointTries = 4;
inline constexpr int32_t kRareGatherClearanceX = 150;

// Dello's class tiers 0-3: the fatigue they cost and the mastery they give
inline constexpr std::array<int32_t, 4> kMirrorStudyFatigue = {20, 40, 80, 120};
inline constexpr std::array<int32_t, 4> kMirrorStudyMastery = {250, 600, 1050,
                                                               1600};
// DoStudy grades 0-3: their roll weight and percent of the tier's mastery
inline constexpr std::array<int32_t, 4> kMirrorStudyGradeWeight = {15, 55, 15,
                                                                   15};
inline constexpr std::array<int32_t, 4> kMirrorStudyGradeMasteryPercent = {
    50, 100, 120, 150};

}  // namespace lonems::game::constants::profession

#endif  // LONEMS_GAME_CONSTANTS_PROFESSION_PROFESSION_CONSTANTS_H_

#ifndef LONEMS_GAME_CONSTANTS_MOB_ELITE_MOB_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_MOB_ELITE_MOB_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// Chance per qualifying kill that the mob comes back as an elite
inline constexpr int32_t kEliteMobSpawnChance = 5;
inline constexpr int32_t kEliteMobSpawnChanceRange = 1000;
// Time a field waits between two elite spawns
inline constexpr std::chrono::seconds kEliteMobSpawnCooldown{120};
// Live and pending elites one field can hold
inline constexpr size_t kMaxEliteMobsPerField = 3;
// The lowest mob level that can turn elite, the rune stones' floor
inline constexpr int32_t kEliteMobMinLevel = 30;
// Only fields of this Map.wz fieldType, the plain hunting field, grow elites
inline constexpr int32_t kEliteMobFieldType = 0;
// Distinct elite skills per elite
inline constexpr size_t kEliteMobSkillCount = 2;
// EliteMobSkill.img and CMob::EliteMobEffect 0xAC00F0 grades 0 to 2
inline constexpr int32_t kEliteMobGradeCount = 3;
// Elites queued by kills, spawned by the next field tick
inline constexpr size_t kMaxPendingEliteSpawns = 4;

// HP and EXP percent multipliers of one mob level band, by grade
struct EliteMobStatBand {
  int32_t min_level = 0;
  std::array<int32_t, kEliteMobGradeCount> hp_r{};
  std::array<int32_t, kEliteMobGradeCount> exp_r{};
};
// Highest band first. The client sends no multiplier, these are the server's
inline constexpr std::array kEliteMobStatBands{
    EliteMobStatBand{.min_level = 200,
                     .hp_r = {3500, 5250, 7000},
                     .exp_r = {1750, 2625, 3500}},
    EliteMobStatBand{.min_level = 100,
                     .hp_r = {3000, 4500, 6000},
                     .exp_r = {1500, 2250, 3000}},
    EliteMobStatBand{.min_level = 0,
                     .hp_r = {2100, 2900, 3800},
                     .exp_r = {1050, 1450, 1900}},
};
// Drop chance percent an elite kill adds, by grade
inline constexpr std::array<int32_t, kEliteMobGradeCount> kEliteMobDropBonusR{
    100, 150, 200};

// Elite kills of one field that summon the elite boss
inline constexpr int32_t kEliteBossKillCount = 20;
// Kills from which the dark energy notice turns to the near one
inline constexpr int32_t kEliteDarkEnergyNearCount = 17;
inline constexpr std::string_view kDarkEnergyNotice =
    "The dark energy is still here. It's making the place quite grim.";
inline constexpr std::string_view kDarkEnergyNearNotice =
    "You feel something in the dark energy...";
// OnWeatherEffectNotice 0x1687C00 type -> UI.wz FloatNotice/138
inline constexpr int32_t kDarkEnergyNoticeType = 138;
inline constexpr std::chrono::milliseconds kDarkEnergyNoticeDuration{8000};

// MapHelper.img worldMap/elitePos holds icons for these templates only
inline constexpr std::array<int32_t, 5> kEliteBossTemplates{
    8220022, 8220023, 8220024, 8220025, 8220026};
// CMob::Init 0xAE3090 reads the elite type only for a grade of 0 or more
inline constexpr int32_t kEliteBossGrade = 0;
// Percent of the summoning elite's base HP and EXP the boss gets
inline constexpr int64_t kEliteBossHpRate = 50000;
inline constexpr int64_t kEliteBossExpRate = 25000;
// Drop chance percent the boss's kill adds
inline constexpr int32_t kEliteBossDropBonusR = 300;
// The boss leaves, and its world map icon expires, this long after it spawns
inline constexpr std::chrono::minutes kEliteBossLifetime{15};
// OnEliteState 0x7A91A8 stage 2 string -> CMapLoadable::ChangeBGM
inline constexpr std::string_view kEliteBossBgm = "Bgm41/Gravity Lord";
// Live elite bosses one channel's world map notices track
inline constexpr size_t kMaxEliteBossNotices = 64;

// Percent of killed bosses that open the bonus stage
inline constexpr int32_t kEliteBonusStageChance = 100;
// The eliteBonusStage animation before the first item falls
inline constexpr std::chrono::seconds kEliteBonusStageStartDelay{3};
// How long items fall
inline constexpr std::chrono::seconds kEliteBonusStageDuration{30};
// OnEliteState 0x7A8EFE stage 3 strings: ChangeBGM, then BackOverlapped
inline constexpr std::string_view kEliteBonusStageBgm = "Bgm00/FloralLife";
inline constexpr std::string_view kEliteBonusStageBack =
    "Map/Map/Map9/924050000.img/back";

// One wave of falling items every interval, while under the live cap
inline constexpr std::chrono::milliseconds kSkyDropInterval{500};
inline constexpr int32_t kSkyDropsPerWave = 2;
inline constexpr size_t kMaxBonusStageDrops = 60;
// A falling item starts this far above the field's top, off its edges
inline constexpr int32_t kSkyDropStartAbove = 100;
inline constexpr int32_t kSkyDropEdgeMargin = 50;
// CDropPool::Update 0x6F5DA0 nState 1001: DROP +180 speed, fRand = rand / 100
inline constexpr int32_t kSkyDropSpeed = 100;
inline constexpr int32_t kSkyDropRand = 100;
// CDropPool::Update 0x6F5DA0 nState 1000 plays 1500 ms before the fall
inline constexpr std::chrono::milliseconds kSkyDropAppearTime{1500};
// Longer than a fall through a tall field at the slowest step
inline constexpr std::chrono::seconds kSkyDropLifetime{12};
// The (fRand + 6) * sin sway envelope of a falling item, plus slack
inline constexpr int32_t kSkyDropSwayX = 300;
inline constexpr int32_t kSkyDropSlackY = 100;

// A bonus stage item and its fall weight
struct BonusStageItem {
  int32_t item_id = 0;
  int32_t weight = 0;
};
// Item.wz Consume 0243 info/bonusStageItem: EXP, meso, potion, equip, rare
inline constexpr std::array kBonusStageItems{
    BonusStageItem{.item_id = 2432391, .weight = 30},
    BonusStageItem{.item_id = 2432392, .weight = 10},
    BonusStageItem{.item_id = 2432393, .weight = 25},
    BonusStageItem{.item_id = 2432394, .weight = 8},
    BonusStageItem{.item_id = 2432395, .weight = 15},
    BonusStageItem{.item_id = 2432396, .weight = 4},
    BonusStageItem{.item_id = 2432397, .weight = 3},
    BonusStageItem{.item_id = 2432408, .weight = 4},
    BonusStageItem{.item_id = 2432398, .weight = 1},
};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_MOB_ELITE_MOB_CONSTANTS_H_

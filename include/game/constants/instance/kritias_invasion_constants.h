#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_KRITIAS_INVASION_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_KRITIAS_INVASION_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

inline constexpr std::string_view kKritiasInvasionEvent = "kritias_invasion";
// Quest.wz 32524 Before the Storm, the last step of the Kritias story
inline constexpr uint16_t kKritiasStoryLastQuest = 32524;

// Item.wz Etc 4009005 Anti-magic Stone
inline constexpr int32_t kAntiMagicStoneItem = 4009005;
// Item.wz Etc 4310092 Kritias Commemorative Coin
inline constexpr int32_t kKritiasCoinItem = 4310092;
// Character.wz Accessory 1162018 Inverse Codex, a point growth pocket item
inline constexpr int32_t kInverseCodexItem = 1162018;

// CUIInvasionSupportSetting::SetText 0x1005160 reloads property 0 of these
inline constexpr std::array<uint16_t, 3> kInvasionSettingRecords = {
    32420, 32421, 32422};
inline constexpr std::string_view kInvasionSettingKey = "0";
// CUIInvasionSupportSetting::OnButtonClicked 0x100ADC0 sends at most 50 bytes
inline constexpr size_t kMaxInvasionSettingBytes = 50;
inline constexpr std::chrono::milliseconds kInvasionSettingInterval{1000};

// CUIInvasionSupportSummery::Draw 0x1006DB2 reads QuestEx 32425
inline constexpr uint16_t kInvasionContributionRecord = 32425;
// CUIInvasionSupportDetail::Draw 0x10064FE draws it above the personal score
inline constexpr std::string_view kUnknownInvasionDetailRecord0 = "0";
// CUIInvasionSupportSummery::Draw 0x1006DB2 -> the nine digit personal score
inline constexpr std::string_view kInvasionScoreKey = "1";
// CUIInvasionSupportSummery::Draw 0x1006E09 -> compared with the LP 288 key
inline constexpr std::string_view kInvasionKeyKey = "2";

// CUIInvasionSupportSummery::Draw 0x1006CA0 scales the gauge by 100,000,000
inline constexpr int64_t kInvasionTargetPoints = 100'000'000;
// The party contribution at which each commander wave starts
inline constexpr std::array<int64_t, 4> kInvasionWaveThresholds = {
    0, 25'000'000, 50'000'000, 75'000'000};
// Mob.wz Magnus, Hilla, Von Leon and Arkarium commanders, one per wave
inline constexpr std::array<int32_t, 4> kInvasionCommanders = {
    9300854, 9300855, 9300856, 9300857};

struct InvasionSpawnSpot {
  int32_t field_id = 0;
  int32_t x = 0;
  int32_t y = 0;
};
// Each wave's commander lands on the floor below its spot in a city field
inline constexpr std::array<InvasionSpawnSpot, 4> kInvasionCommanderSpots = {{
    {.field_id = 241010100, .x = 3000, .y = -60},
    {.field_id = 241010120, .x = 3500, .y = -60},
    {.field_id = 241010110, .x = 3100, .y = -60},
    {.field_id = 241010000, .x = 3300, .y = -90},
}};

struct InvasionCredit {
  int32_t template_id = 0;
  int64_t points = 0;
};
// Contribution one rewarded kill adds, sorted by template
inline constexpr std::array<InvasionCredit, 7> kInvasionCredits = {{
    {.template_id = 9300816, .points = 100'000},
    {.template_id = 9300854, .points = 1'000'000},
    {.template_id = 9300855, .points = 1'000'000},
    {.template_id = 9300856, .points = 1'000'000},
    {.template_id = 9300857, .points = 1'000'000},
    {.template_id = 9300858, .points = 300'000},
    {.template_id = 9300859, .points = 500'000},
}};

// The level the run's seeds and commanders scale to
inline constexpr int32_t kInvasionMobLevel = 225;
// Each member is paid one Anti-magic Stone per this much party contribution
inline constexpr int64_t kInvasionPointsPerStone = 500'000;
// The day entry count, record_key of [pq.kritias_invasion] in pq_entry.toml
inline constexpr std::string_view kKritiasEntryRecord = "kritias.entry";
// Lifetime timed record of stones settled and not yet redeemed at Blundell
inline constexpr std::string_view kKritiasPendingStonesRecord =
    "kritias.pending_stones";
inline constexpr int64_t kMaxKritiasPendingStones = 30'000;

// Character.wz 01162018 level/<n>/point divided by this is the stone price
inline constexpr int64_t kInverseCodexPointsPerStone = 100;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_KRITIAS_INVASION_CONSTANTS_H_

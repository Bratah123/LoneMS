#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_DOJANG_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_DOJANG_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

struct DojangCourse {
  std::string_view name;
  int32_t level;
  int32_t field_base;
  int32_t boss_base;
  int32_t floors;
};

inline constexpr std::array<DojangCourse, 3> kDojangCourses{{
    {.name = "normal",
     .level = 90,
     .field_base = 925020000,
     .boss_base = 9305100,
     .floors = 11},
    {.name = "hard",
     .level = 120,
     .field_base = 925030000,
     .boss_base = 9305200,
     .floors = 23},
    {.name = "ranked",
     .level = 130,
     .field_base = 925060000,
     .boss_base = 9305300,
     .floors = 47},
}};
inline constexpr int32_t kDojangFieldType = 14;
inline constexpr int32_t kDojangHall = 925020001;
inline constexpr int32_t kDojangExit = 925020002;
inline constexpr int32_t kDojangHardExit = 925020004;
inline constexpr int32_t kDojangDailyEntries = 3;
inline constexpr int32_t kDojangFloorStride = 100;
inline constexpr int32_t kDojangRestInterval = 6;
inline constexpr std::chrono::seconds kDojangStageLimit{600};
inline constexpr std::chrono::seconds kDojangRestLimit{600};
inline constexpr std::chrono::hours kDojangRunTimeLimit{2};
inline constexpr std::chrono::seconds kDojangBossSpawnDelay{3};
inline constexpr int32_t kDojangHardTimePointsPerSecond = 50;
inline constexpr int32_t kDojangHardBonusPointsPerItem = 2000;
// CShopDlg::DrawPoint 0xC5E660 has art for 14434, which no v162 quest uses
inline constexpr uint16_t kDojangPointQuest = 14434;
inline constexpr int32_t kDojangNormalPointsPerStage = 2000;
inline constexpr int32_t kDojangRankedPointsPerStage = 5000;
inline constexpr std::array<int32_t, 4> kDojangHardGradeThresholds{
    99600, 166800, 253800, 375000};
inline constexpr std::array<std::string_view, 4> kDojangHardGrades{"B", "A",
                                                                   "S", "SS"};
inline constexpr int32_t kDojangBeltInterval = 10;
inline constexpr std::array<int32_t, 4> kDojangBelts{1132112, 1132113, 1132114,
                                                     1132115};
inline constexpr int32_t kDojangEnergyFull = 10000;
inline constexpr int32_t kDojangEnergyPerAttack = 250;
inline constexpr int32_t kDojangEnergyPerHit = 100;
inline constexpr uint16_t kDojangPlaceQuest = 7213;
inline constexpr std::string_view kDojangRankWeekKey = "rankWeek";
inline constexpr uint16_t kDojangElapsedRecord = 7214;
inline constexpr uint16_t kDojangNormalClearRecord = 7277;
inline constexpr uint16_t kDojangHardGradeRecord = 7278;
inline constexpr uint16_t kDojangEntryRecord = 7280;
inline constexpr uint16_t kDojangHardResultRecord = 7281;
inline constexpr uint16_t kDojangHardScoreRecord = 7282;

[[nodiscard]] constexpr bool IsDojangPotion(const int32_t item_id) {
  return (item_id >= 2022359 && item_id <= 2022421) ||
         (item_id >= 2022429 && item_id <= 2022433);
}

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_DOJANG_CONSTANTS_H_

#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_VISITOR_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_VISITOR_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

inline constexpr int32_t kVisitorHubField = 861000000;
inline constexpr int32_t kVisitorResultField = 861000001;
inline constexpr int32_t kVisitorWaitingField = 861000050;
// Bizarre Alien Dimension 1, each later stage one stride on
inline constexpr int32_t kVisitorFirstStageField = 861000100;
inline constexpr int32_t kVisitorStageFieldStride = 100;
// Map.wz holds each layout once and 29 link copies after it
inline constexpr int32_t kVisitorFieldCopies = 30;
inline constexpr int32_t kVisitorStageCount = 5;

inline constexpr int32_t kVisitorViolentBoss = 9390110;
inline constexpr int32_t kVisitorHighBoss = 9390111;
// Mob.wz revive of the rare boss 9390113, the body its drops come from
inline constexpr int32_t kVisitorRareBossBody = 9390112;
inline constexpr int32_t kVisitorRareBoss = 9390113;

// CUIVisitorRankBoard::Draw 0x13FF5E0 -> ranks and progress
inline constexpr uint16_t kVisitorRankRecord = 17204;
// CUIVisitorResultBoard::Draw 0x13FEBD0 -> bonus EXP of each stage
inline constexpr uint16_t kVisitorExpRecord = 17205;
// CUIVisitorRankBoard::Draw 0x13FF5E0 -> ranks drawn below it, 1 to 6
inline constexpr std::string_view kVisitorStepKey = "step";
// CUIVisitorRankBoard::Draw 0x13FF5E0 -> the blinking slot, 0 for none
inline constexpr std::string_view kVisitorStageKey = "stg";
// CUIVisitorRankBoard::Draw 0x13FF5E0 -> key format S%d of both records
inline constexpr std::array<std::string_view, kVisitorStageCount>
    kVisitorStageKeys = {"S1", "S2", "S3", "S4", "S5"};
inline constexpr int32_t kVisitorFirstStep = 1;
inline constexpr int32_t kVisitorNoStage = 0;

inline constexpr size_t kVisitorRankCount = 5;
// CUIVisitorRankBoard::Draw 0x13FF5E0 -> Visitor/rank/<letter> canvas
inline constexpr std::array<std::string_view, kVisitorRankCount>
    kVisitorRankLetters = {"s", "a", "b", "c", "f"};
inline constexpr std::array<std::string_view, kVisitorRankCount>
    kVisitorRankEffects = {"Visitor/RankS", "Visitor/RankA", "Visitor/RankB",
                           "Visitor/RankC", "Visitor/RankF"};
// A stage cleared within this long of its first entry earns the rank
inline constexpr std::array<std::chrono::seconds, kVisitorRankCount - 1>
    kVisitorRankTimes = {std::chrono::seconds(60), std::chrono::seconds(120),
                         std::chrono::seconds(180), std::chrono::seconds(300)};
// Bonus EXP of one stage by rank, before the mode's rate
inline constexpr std::array<int32_t, kVisitorRankCount> kVisitorBonusExp = {
    12'000'000, 8'000'000, 5'000'000, 3'000'000, 1'000'000};
// What each rank adds to the completion roll
inline constexpr std::array<int32_t, kVisitorRankCount> kVisitorRankPoints = {
    4, 3, 2, 1, 0};

struct VisitorModeInfo {
  // 0 keeps the Mob.wz stats
  int32_t mob_level = 0;
  // Times the Mob.wz EXP, and times the bonus EXP
  int32_t exp_rate = 1;
  // The completion roll's chance out of kVisitorRollWhole, 0 for no roll
  int32_t roll_base = 0;
  int32_t roll_per_point = 0;
};
inline constexpr size_t kVisitorModeCount = 3;
inline constexpr int32_t kVisitorRollWhole = 10'000;
// Alien Visitors, Ultimate, Chaos
inline constexpr std::array<VisitorModeInfo, kVisitorModeCount> kVisitorModes =
    {{{},
      {.mob_level = 235, .exp_rate = 3, .roll_base = 400, .roll_per_point = 80},
      {.mob_level = 250,
       .exp_rate = 5,
       .roll_base = 800,
       .roll_per_point = 160}}};

// Max HP and PDR / MDR of one template in Ultimate, then in Chaos
struct VisitorMobStat {
  int32_t template_id = 0;
  std::array<int64_t, 2> max_hp{};
  std::array<int32_t, 2> defense_rate{};
};
inline constexpr std::array<VisitorMobStat, 8> kVisitorMobStats = {{
    {.template_id = 9390100,
     .max_hp = {7'237'005'343, 17'463'530'439},
     .defense_rate = {304, 320}},
    {.template_id = 9390101,
     .max_hp = {6'513'304'809, 15'717'177'395},
     .defense_rate = {304, 320}},
    {.template_id = 9390102,
     .max_hp = {6'513'304'809, 15'717'177'395},
     .defense_rate = {304, 320}},
    {.template_id = 9390103,
     .max_hp = {9'649'340'458, 23'284'707'253},
     .defense_rate = {304, 320}},
    {.template_id = 9390104,
     .max_hp = {6'513'304'809, 15'717'177'395},
     .defense_rate = {304, 320}},
    {.template_id = kVisitorViolentBoss,
     .max_hp = {482'467'022'900, 1'164'235'362'650},
     .defense_rate = {304, 320}},
    {.template_id = kVisitorHighBoss,
     .max_hp = {1'206'167'556'350, 2'910'588'405'420},
     .defense_rate = {299, 315}},
    {.template_id = kVisitorRareBoss,
     .max_hp = {1'688'634'579'260, 4'074'823'763'350},
     .defense_rate = {299, 315}},
}};

struct VisitorPiece {
  int32_t item_id = 0;
  int32_t weight = 0;
};
// Alien Fragment Earrings, Belt, Necklace and Ring
inline constexpr std::array<VisitorPiece, 4> kVisitorPieces = {
    {{.item_id = 1032191, .weight = 30},
     {.item_id = 1132230, .weight = 30},
     {.item_id = 1122256, .weight = 25},
     {.item_id = 1113038, .weight = 15}}};
// Rare Alien Fragment Helmet, rolled only when the rare boss died
inline constexpr int32_t kVisitorHelmet = 1003893;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_VISITOR_CONSTANTS_H_

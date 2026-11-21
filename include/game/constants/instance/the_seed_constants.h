#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_THE_SEED_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_THE_SEED_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// Map.wz 992000000, the Tower of Oz lobby
inline constexpr int32_t kTheSeedLobbyField = 992000000;
// is_theSeed_field 0x12D8A50: floor N is the field 992000000 + 1000 * N
inline constexpr int32_t kTheSeedFieldsPerFloor = 1000;
inline constexpr int32_t kTheSeedTopFloor = 50;
// is_theSeed_boss_field 0xE56A90: every tenth floor holds a guardian
inline constexpr int32_t kTheSeedGuardianFloorStep = 10;
// Map.wz returnMap: floors 5, 15, 25, 35 and 45 return to themselves
inline constexpr int32_t kTheSeedRestFloorStep = 10;
inline constexpr int32_t kTheSeedRestFloorOffset = 5;
// CUIHazyStoneTimer::IsAbleShowField 0x13EB0B0: field id / 1000000 == 992
inline constexpr int32_t kTheSeedMapBlock = 992;
inline constexpr int32_t kTheSeedMapBlockSize = 1000000;
inline constexpr std::array<std::string_view, 6> kTheSeedEvents = {
    "the_seed_1", "the_seed_2", "the_seed_3",
    "the_seed_4", "the_seed_5", "the_seed_6"};

// CUIUserTimerMan::TimerInfoRequest 0x13EB030 sends timer type 1
inline constexpr uint32_t kUserTimerTypeTheSeed = 1;
// CUIHazyStoneTimer::Update 0x13EA370 counts remain_ms down in state 2
inline constexpr uint32_t kUserTimerRunning = 2;
// CUIHazyStoneTimer::Update 0x13EA370 freezes on any state but 2 and 4
inline constexpr uint32_t kUserTimerFrozen = 0;
// CUIHazyStoneTimer+284, counted down only in state 4 and never drawn
inline constexpr uint32_t kUnknownUserTimerSleep284 = 0;

// CUIHazyStoneTimer::UpdateStoneSlot 0x13EBF60 reads QuestEx 42000 slot1-5
inline constexpr uint16_t kTheSeedSlotQuest = 42000;
inline constexpr size_t kTheSeedSlotCount = 5;
inline constexpr std::array<std::string_view, kTheSeedSlotCount>
    kTheSeedSlotKeys = {"slot1", "slot2", "slot3", "slot4", "slot5"};
// CUIHazyStoneTimer::UpdateStoneSlot 0x13EBF60: 0 is an empty slot
inline constexpr int32_t kTheSeedSlotOpen = 0;
// CUIHazyStoneTimer::UpdateStoneSlot 0x13EBF60: -1 draws the lock layer
inline constexpr int32_t kTheSeedSlotLocked = -1;

// QuestEx that holds point, tf, bt and scene
inline constexpr uint16_t kTheSeedPointQuest = 42003;
inline constexpr std::string_view kTheSeedPointKey = "point";
// The best floor cleared, the gate key of Glinda's goods
inline constexpr std::string_view kTheSeedBestFloorKey = "tf";
inline constexpr std::string_view kTheSeedBestTimeKey = "bt";
inline constexpr std::string_view kTheSeedSceneKey = "scene";
// CUITowerResult::SetValue 0x13ACB20 caps seed_point and exp at 9999999
inline constexpr int64_t kTheSeedPointCap = 9999999;
inline constexpr int64_t kTowerResultExpCap = 9999999;
// Map.wz stageOut portals carry tags=42008: in progress shows the gate
inline constexpr uint16_t kTheSeedGateQuest = 42008;
// Quest.wz 42009, Tower Under the Sea, needed for entry
inline constexpr uint16_t kTheSeedRequiredQuest = 42009;
// Quest.wz 42010, completed after the first lobby visit
inline constexpr uint16_t kTheSeedIntroQuest = 42010;
// Quest.wz PQuest.img 1351, the tower's Dimensional Mirror entry
inline constexpr int32_t kTheSeedPartyQuest = 1351;
// Item.wz 2432461 Clever Lady Hotline
inline constexpr int32_t kTheSeedHotlineItem = 2432461;
// Npc.wz 2540000 Alicia's Soul
inline constexpr int32_t kTheSeedAliciaNpc = 2540000;

// Quest.wz PQuest.img 1351 levelMin
inline constexpr int32_t kTheSeedEntryLevel = 100;
inline constexpr std::string_view kTheSeedFloorsRecord = "seed.floors";
// Ring Boxes paid today, read only when box_per_day caps them
inline constexpr std::string_view kTheSeedBoxesRecord = "seed.boxes";
inline constexpr std::chrono::milliseconds kTheSeedClockCheck{1000};
inline constexpr int32_t kTheSeedMaxParty = 6;
// Mob.wz 9309300 Finley, the flying monkey sent after a slow climber
inline constexpr int32_t kTheSeedFinley = 9309300;
// Item.wz 2432589 Practice Ticket, Glinda's: floors 2-40 but rest and guardian
inline constexpr int32_t kTheSeedPracticeTicket = 2432589;
inline constexpr int32_t kTheSeedPracticeFloorMin = 2;
inline constexpr int32_t kTheSeedPracticeFloorMax = 40;

// Effect.wz FloatNotice 147, Alicia's portrait (LP 186 type)
inline constexpr int32_t kFloatNoticeOzAlicia = 147;
// Effect.wz FloatNotice 148, the second speaker of the tower
inline constexpr int32_t kFloatNoticeOzSecond = 148;
// Effect.wz FloatNotice 149, the third speaker of the tower
inline constexpr int32_t kFloatNoticeOzThird = 149;
inline constexpr std::chrono::milliseconds kFloatNoticeOzDuration{7000};
// OnWeatherEffectNotice 0x1687C8A: nonzero creates a missing status bar first
inline constexpr bool kTheSeedNoticeForceStatusBar = true;

// CUserLocal::OnOpenUI 0x148B910: 208 opens CUITowerRank
inline constexpr uint16_t kUIOpenTowerRank = 208;

// A run starts with this plus its equipped pills. Added time stops at the max
inline constexpr int64_t kTheSeedBaseMs = 300000;
inline constexpr int64_t kTheSeedMaxMs = 5400000;
inline constexpr int32_t kTheSeedDailyFloors = 200;
// Finley appears after this long on one floor, warning first
inline constexpr int64_t kTheSeedFinleyAfterMs = 300000;
inline constexpr int64_t kTheSeedFinleyWarningMs = 240000;
// 0: no daily cap on Alicia's Ring Boxes
inline constexpr int32_t kTheSeedBoxesPerDay = 0;
// Extra points paid at the end of a run, percent of the run's points
inline constexpr int32_t kTheSeedSettlePointsPercent = 0;
// Item.wz 2028273 Hidden Ring Box
inline constexpr int32_t kTheSeedHiddenRingBox = 2028273;

struct TheSeedPill {
  int32_t item_id = 0;
  // UIWindow3.img hazystonetimer/hazystone: 1-5 and 101-105
  int32_t stone = 0;
  int64_t ms = 0;
};

// Stone 1-5 are the Prescription pills, 101-105 the Generic ones
inline constexpr std::array<TheSeedPill, 10> kTheSeedPills = {{
    {.item_id = 2432438, .stone = 1, .ms = 180000},
    {.item_id = 2432439, .stone = 2, .ms = 360000},
    {.item_id = 2432440, .stone = 3, .ms = 540000},
    {.item_id = 2432441, .stone = 4, .ms = 840000},
    {.item_id = 2432442, .stone = 5, .ms = 1020000},
    {.item_id = 2432443, .stone = 101, .ms = 120000},
    {.item_id = 2432444, .stone = 102, .ms = 240000},
    {.item_id = 2432445, .stone = 103, .ms = 360000},
    {.item_id = 2432446, .stone = 104, .ms = 480000},
    {.item_id = 2432447, .stone = 105, .ms = 600000},
}};

[[nodiscard]] constexpr const TheSeedPill* FindTheSeedPillByItem(
    const int32_t item_id) {
  for (const TheSeedPill& pill : kTheSeedPills) {
    if (pill.item_id == item_id) {
      return &pill;
    }
  }
  return nullptr;
}

[[nodiscard]] constexpr const TheSeedPill* FindTheSeedPillByStone(
    const int32_t stone) {
  for (const TheSeedPill& pill : kTheSeedPills) {
    if (pill.stone == stone) {
      return &pill;
    }
  }
  return nullptr;
}

// Unlocking a slot at Alicia's Soul: best floor reached and Oz Points paid
struct TheSeedSlotPrice {
  int32_t best_floor = 0;
  int64_t points = 0;
};

// Slot n's price at index n - 1, slot 1 is always open
inline constexpr std::array<TheSeedSlotPrice, kTheSeedSlotCount>
    kTheSeedSlotPrices = {{
        {},
        {.best_floor = 10, .points = 8000},
        {.best_floor = 20, .points = 28000},
        {.best_floor = 30, .points = 55000},
        {.best_floor = 40, .points = 80000},
    }};

struct TheSeedFloorReward {
  int32_t points = 0;
  int64_t exp = 0;
  // Tower Boost multiplies this floor's points
  bool boost = false;
};

// Paid at each floor clear, floor n at index n - 1
inline constexpr std::array<TheSeedFloorReward, kTheSeedTopFloor>
    kTheSeedFloorRewards = {{
        {.points = 4, .exp = 33474},
        {.points = 12, .exp = 83687},
        {.points = 14, .exp = 83687},
        {.points = 16, .exp = 127118},
        {},
        {.points = 24, .exp = 143248},
        {.points = 29, .exp = 143248, .boost = true},
        {.points = 35, .exp = 192090},
        {.points = 46, .exp = 192090, .boost = true},
        {.points = 75, .exp = 412928, .boost = true},
        {.points = 58, .exp = 412928},
        {.points = 73, .exp = 571006},
        {.points = 77, .exp = 571006, .boost = true},
        {.points = 96, .exp = 571006},
        {},
        {.points = 112, .exp = 640872},
        {.points = 137, .exp = 839876},
        {.points = 139, .exp = 839876, .boost = true},
        {.points = 169, .exp = 903628, .boost = true},
        {.points = 255, .exp = 1355442, .boost = true},
        {.points = 186, .exp = 1656447},
        {.points = 223, .exp = 1656447},
        {.points = 243, .exp = 1656447},
        {.points = 264, .exp = 1830930},
        {},
        {.points = 280, .exp = 2395173},
        {.points = 331, .exp = 2395173},
        {.points = 323, .exp = 2622873, .boost = true},
        {.points = 380, .exp = 2622873, .boost = true},
        {.points = 555, .exp = 4667404, .boost = true},
        {.points = 394, .exp = 4667404},
        {.points = 419, .exp = 5909948, .boost = true},
        {.points = 489, .exp = 5909948, .boost = true},
        {.points = 472, .exp = 5909948},
        {},
        {.points = 580, .exp = 7038672},
        {.points = 557, .exp = 7983508},
        {.points = 587, .exp = 7983508},
        {.points = 679, .exp = 10080948},
        {.points = 975, .exp = 12601185},
        {.points = 750, .exp = 13096065},
        {.points = 715, .exp = 13096065},
        {.points = 749, .exp = 13096065},
        {.points = 862, .exp = 13562465},
        {},
        {.points = 856, .exp = 13562465},
        {.points = 982, .exp = 13562465, .boost = true},
        {.points = 1024, .exp = 13562465, .boost = true},
        {.points = 1067, .exp = 13562465, .boost = true},
        {.points = 2020, .exp = 16274958, .boost = true},
    }};

// Floor 1-50, else null
[[nodiscard]] constexpr const TheSeedFloorReward* FindTheSeedFloorReward(
    const int32_t floor) {
  if (floor < 1 || floor > kTheSeedTopFloor) {
    return nullptr;
  }
  return &kTheSeedFloorRewards[static_cast<size_t>(floor - 1)];
}

// Alicia's Ring Box per five floors of the highest cleared, 10th to 1st rank
inline constexpr int32_t kTheSeedFloorsPerRingBox = 5;
inline constexpr std::array<int32_t,
                            kTheSeedTopFloor / kTheSeedFloorsPerRingBox>
    kTheSeedRingBoxes = {2028272, 2028271, 2028270, 2028269, 2028268,
                         2028267, 2028266, 2028265, 2028264, 2028263};

// The ring box of the highest floor cleared, 0 for none
[[nodiscard]] constexpr int32_t TheSeedRingBoxFor(const int32_t floor) {
  if (floor < 1 || floor > kTheSeedTopFloor) {
    return 0;
  }
  return kTheSeedRingBoxes[static_cast<size_t>((floor - 1) /
                                               kTheSeedFloorsPerRingBox)];
}

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_THE_SEED_CONSTANTS_H_

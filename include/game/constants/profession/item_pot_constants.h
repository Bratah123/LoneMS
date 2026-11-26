#ifndef LONEMS_GAME_CONSTANTS_PROFESSION_ITEM_POT_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_PROFESSION_ITEM_POT_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>

namespace lonems::game::constants::profession {

// CharacterData::aItemPotSlot[4] uses indices 1-3
inline constexpr uint8_t kFirstItemPotSlot = 1;
inline constexpr uint8_t kMaxItemPotSlot = 3;
// CUIItemPot::Draw 0x1028D20 opens slot 3 only with Herbalism or Mining
inline constexpr uint8_t kItemPotSlotsWithoutGather = 2;
// CP 286 and CP 289 slot 0: the server picks the slot
inline constexpr uint32_t kItemPotAutoSlot = 0;

// is_itempotcreate_item 0x6DA2B0: item id / 10000
inline constexpr int32_t kItemPotCreateCategory = 244;
// is_itempotcure_item 0x6DA2E0: item id / 10000
inline constexpr int32_t kItemPotCureCategory = 434;

// get_itempot_kind 0x63CFC0: life id / 1000
inline constexpr int32_t kItemPotKindDivisor = 1000;
enum class ItemPotKind : uint8_t {
  kNone = 0,
  kHerb = 1,
  kMine = 2,
  kEvent = 3,
  kBuff = 4,
};

// GW_ItemPotSlot::nLastState, get_itempotstate_num_to_string 0x63F280
enum class ItemPotState : uint8_t {
  kDie = 0,
  kGood = 1,
  kBad = 2,
  kSleep = 3,
  kSick = 4,
  kComplete = 5,
};

// CWvsContext::OnItemPotChange 0x1721EC0 flag bits, payloads in bit order
namespace item_pot_change {
inline constexpr uint32_t kRemove = 0x0001;
inline constexpr uint32_t kAll = 0x0002;
inline constexpr uint32_t kLevel = 0x0004;
inline constexpr uint32_t kLastState = 0x0008;
inline constexpr uint32_t kSatiety = 0x0010;
inline constexpr uint32_t kFriendly = 0x0020;
inline constexpr uint32_t kRemainAbleFriendly = 0x0040;
inline constexpr uint32_t kRemainFriendlyTime = 0x0080;
inline constexpr uint32_t kMaximumIncLevel = 0x0100;
inline constexpr uint32_t kMaximumIncSatiety = 0x0200;
inline constexpr uint32_t kLastEatTime = 0x0400;
inline constexpr uint32_t kLastSleepStartTime = 0x0800;
inline constexpr uint32_t kLastDecSatietyTime = 0x1000;
// A 0 hasBuff here resets the whole ItemPotRequestInfo to 1s: never sent
inline constexpr uint32_t kBuffSlot = 0x2000;
}  // namespace item_pot_change

// CharacterData::GetBuffItemPotList 0x1720960: side = direction % 3
inline constexpr int32_t kBuffPotDirectionSides = 3;
inline constexpr int32_t kBuffPotLeft = 0;
inline constexpr int32_t kBuffPotRight = 1;
inline constexpr int32_t kBuffPotBothSides = 2;

// OnSetItemCoolTime 0x16754D0: a 0 cash SN keys CharacterData+2058
inline constexpr uint64_t kNonCashItemCoolTimeSn = 0;

// Server pacing below has no client or WZ source

// CUIQuestLightBulb::GetAlertItemPot 0x1198B60 treats level 1 as new
inline constexpr uint8_t kItemPotStartLevel = 1;
inline constexpr int32_t kItemPotMaxFriendly = 100;
// Indexed by level. Level 0 is the unused seed stage
inline constexpr std::array<int32_t, 9> kItemPotMaxSatiety = {
    0, 30, 40, 50, 60, 70, 80, 90, 100};
// Minutes of sleep before the next level, each above the Alarm Clock's 30
inline constexpr std::array<int32_t, 9> kItemPotSleepMinutes = {
    0, 60, 120, 180, 240, 300, 360, 420, 420};
inline constexpr std::array<int32_t, 9> kItemPotFriendlyPerTerm = {
    0, 3, 3, 3, 3, 3, 3, 3, 3};
inline constexpr std::array<int32_t, 9> kItemPotFriendlyTermMinutes = {
    0, 30, 30, 30, 30, 30, 30, 30, 30};

// Food may be at most this many levels below or above the character
inline constexpr int32_t kItemPotFoodLevelBelow = 10;
inline constexpr int32_t kItemPotFoodLevelAbove = 20;
inline constexpr int32_t kItemPotEquipFoodSatiety = 15;
inline constexpr int32_t kItemPotEtcFoodSatiety = 5;
inline constexpr int32_t kItemPotFeedFriendly = 5;

inline constexpr std::chrono::minutes kItemPotHungerInterval{30};
inline constexpr int32_t kItemPotHungerSatiety = 10;
// A pot at or below this fullness turns hungry (bad)
inline constexpr int32_t kItemPotHungrySatiety = 10;
inline constexpr int32_t kItemPotEmergencyFoodSatiety = 30;
// Percent per hunger step at 0 fullness with no emergency food
inline constexpr int32_t kItemPotSickChance = 15;
inline constexpr std::chrono::minutes kItemPotSickWither{720};
// Bounds the hunger steps of one advance, so a long absence costs O(1)
inline constexpr int32_t kItemPotMaxAdvanceSteps = 200;

inline constexpr auto kItemPotRequestInterval = std::chrono::milliseconds(200);
inline constexpr int32_t kMaxItemPotAdvanceCommandMinutes = 10'080;

// Harvest reward bands: character level, then closeness
inline constexpr int32_t kItemPotMidRewardLevel = 60;
inline constexpr int32_t kItemPotHighRewardLevel = 90;
inline constexpr int32_t kItemPotMidRewardFriendly = 50;
inline constexpr int32_t kItemPotHighRewardFriendly = 90;
// [kind herb / mine][level band][closeness band], Item.wz/Consume/0202.img
inline constexpr std::array<std::array<std::array<int32_t, 3>, 3>, 2>
    kItemPotHarvestRewards = {{
        {{{2028041, 2028042, 2028043},
          {2028049, 2028050, 2028051},
          {2028055, 2028056, 2028057}}},
        {{{2028044, 2028045, 2028046},
          {2028052, 2028053, 2028054},
          {2028058, 2028059, 2028060}}},
    }};
// The Mysterious Meso Pouch every Imp fruit and diamond may give
inline constexpr int32_t kItemPotMesoPouch = 2028048;

// A harvested fruit or diamond, or the meso pouch, opened through CP 160
[[nodiscard]] constexpr bool IsItemPotRewardPouch(const int32_t item_id) {
  if (item_id == kItemPotMesoPouch) {
    return true;
  }
  for (const auto& kind : kItemPotHarvestRewards) {
    for (const auto& band : kind) {
      for (const int32_t reward : band) {
        if (reward == item_id) {
          return true;
        }
      }
    }
  }
  return false;
}

}  // namespace lonems::game::constants::profession

#endif  // LONEMS_GAME_CONSTANTS_PROFESSION_ITEM_POT_CONSTANTS_H_

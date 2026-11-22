#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_COMMERCE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_COMMERCE_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// Commerce_GetDenaroCount 0x619570 counts this ETC item
inline constexpr int32_t kDenaroItemId = 4310100;

// CWvsContext::UI_Open 0x16AFBC0 types 188-190 (cases 122-124)
inline constexpr uint16_t kCommerceTransferUi = 188;
inline constexpr uint16_t kCommerceUi = 189;
inline constexpr uint16_t kVesselUi = 190;

inline constexpr int32_t kSanCommerciField = 865000000;
inline constexpr int32_t kTradingPostField = 865000001;
inline constexpr int32_t kMerchantUnionDockField = 865000500;
inline constexpr int32_t kLithHarborField = 104000000;

inline constexpr int32_t kMaestraNpc = 9390220;
inline constexpr int32_t kMaestraDockNpc = 9390253;
inline constexpr int32_t kJavertNpc = 9390221;
inline constexpr int32_t kPietrenoNpc = 9390219;
inline constexpr int32_t kTepesNpc = 9390225;

// CField::FieldFactory: CVoyageField and the Merchant Union field
inline constexpr int32_t kVoyageFieldType = 56;
inline constexpr int32_t kMerchantUnionFieldType = 57;

// 0x11CC3A0 reads QuestEx 17009 step: 1-3 select tutorials 17005-17007
inline constexpr uint16_t kCommerceTutorialRecord = 17009;
inline constexpr std::string_view kCommerceTutorialStepKey = "step";
inline constexpr std::array<uint16_t, 3> kCommerceTutorialQuests = {
    17005, 17006, 17007};

// A first visit gets one level 1 skiff and enough Denaros for two soaps
inline constexpr uint8_t kStarterVesselRank = 0;
inline constexpr uint32_t kStarterVesselLevel = 1;
inline constexpr int32_t kStarterDenaros = 10;

// Commerce_OnVesselUpgradeButton 0x13F8420 refuses below level 10
inline constexpr uint32_t kVesselUpgradeLevel = 10;

inline constexpr uint8_t kDolceDestination = 0;
inline constexpr uint8_t kLithHarborDestination = 5;
inline constexpr uint8_t kGoldwayDestination = 100;
inline constexpr uint8_t kHunterswayDestination = 101;
inline constexpr uint8_t kSilkwayDestination = 102;

struct VoyageRoute {
  uint8_t destination = 0;
  int32_t sea_field = 0;
  // Knock-outs a solo voyage survives, from the GMS v144 release notes
  int32_t ko_allowance = 0;
};

// Luna reuses the Rosa sea template 865000100
inline constexpr std::array<VoyageRoute, 6> kSoloVoyageRoutes{{
    {.destination = 0, .sea_field = 865000900, .ko_allowance = 1},
    {.destination = 1, .sea_field = 865000100, .ko_allowance = 1},
    {.destination = 2, .sea_field = 865000100, .ko_allowance = 1},
    {.destination = 3, .sea_field = 865000200, .ko_allowance = 3},
    {.destination = 4, .sea_field = 865000300, .ko_allowance = 5},
    {.destination = 5, .sea_field = 865000400, .ko_allowance = 10},
}};
inline constexpr int32_t kMerchantUnionSeaField = 865000501;

// Etc/ActionBar.img/ActionBar: 100 + rank solo, 103-105 one party skill each
inline constexpr int32_t kSoloActionBarBase = 100;
inline constexpr std::array<int32_t, 3> kMerchantUnionActionBars = {103, 104,
                                                                    105};

// get_max_mob_count(skill, 10) at 0x14E1BD9 in field type 57
inline constexpr int32_t kMerchantUnionSkillLevel = 10;
inline constexpr size_t kMerchantUnionMembers = 3;
inline constexpr int32_t kMerchantUnionDailyStarts = 3;
inline constexpr int32_t kMerchantUnionLives = 20;
inline constexpr std::array<int32_t, 3> kMerchantUnionRankBonus = {3, 2, 1};
// The Herb Town license each Merchant Union member must hold
inline constexpr uint8_t kMerchantUnionLicense = 3;

// CMerchantUnionField_OnRanking 0x84E870 keeps at most 3 rows
inline constexpr size_t kMerchantUnionRankRows = 3;
inline constexpr std::chrono::milliseconds kMerchantUnionRankInterval{500};

// CUICommerce_UpdateButtons 0x11C60A0 caps the cart by vessel cargo
inline constexpr size_t kMaxShipmentRows = 6;
inline constexpr size_t kMaxSettlementItems = 64;
inline constexpr size_t kMaxVoyageWaveMobs = 64;

// 0x13F3CD0: the three VesselUI enhancement slots
inline constexpr int16_t kVesselGearSlotFirst = 20049;
inline constexpr int16_t kVesselGearSlotLast = 20051;
inline constexpr int16_t kCargoHoldSlotFirst = 20001;
inline constexpr int16_t kCargoHoldSlotLast = 20048;

// Daily goods, energy and Merchant Union starts reset at Pacific midnight
inline constexpr int32_t kTradeDayUtcStandardOffsetHours = -8;

// LP 578 type 63 result, mapped by 0x1462A60
enum class CommerceTransferResult : uint32_t {
  kSuccess = 101,
  kFailed = 103,
  kAlreadyUsed = 104,
  kBindingRefused = 1000,
  kExpired = 1001,
  kBindingRefusedTarget = 1002,
  kIngredientLevel = 1004,
  kTargetLevel = 1005,
  // Any code 0x1462A60 does not map shows the generic failure 11836
  kOtherError = 1003,
};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_COMMERCE_CONSTANTS_H_

#ifndef LONEMS_GAME_CONSTANTS_ITEM_CUBE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_CUBE_CONSTANTS_H_

#include <array>
#include <cstdint>

namespace lonems::game::constants {

// Every cube and potential drop chance below is out of this
inline constexpr int32_t kPotentialChanceScale = 1000;

// Rare to Epic, Epic to Unique, Unique to Legendary
using CubeTierUpRates = std::array<int32_t, 3>;

inline constexpr CubeTierUpRates kRedCubeTierUp = {150, 60, 25};
inline constexpr CubeTierUpRates kBlackCubeTierUp = {150, 120, 50};
inline constexpr CubeTierUpRates kMeisterCubeTierUp = {120, 80, 50};
inline constexpr CubeTierUpRates kCraftsmanCubeTierUp = {120, 40, 0};
inline constexpr CubeTierUpRates kOccultCubeTierUp = {10, 0, 0};
inline constexpr CubeTierUpRates kBonusCubeTierUp = {200, 100, 50};
inline constexpr CubeTierUpRates kDefaultCubeTierUp = {100, 50, 25};

// Line 2 at the item's rank, then line 3 at the rank given line 2 was
inline constexpr int32_t kPrimeLine2Chance = 125;
inline constexpr int32_t kPrimeLine3Chance = 100;
// Line 2 of the Black Cube and the Enlightening Miracle Cube
inline constexpr int32_t kBoostedPrimeLine2Chance = 220;

// A third line when a potential gets new lines or a new line count
inline constexpr int32_t kThirdLineChance = 200;

// A mob dropped equip that may hold a potential gets a hidden one
inline constexpr int32_t kDropPotentialChance = 80;
// The weight of each rank of a dropped potential, Rare to Legendary
inline constexpr std::array<int32_t, 4> kDropPotentialGradeWeights = {900, 90,
                                                                      10, 0};

// The roll weight of an ItemOption.img option with no info/weight
inline constexpr int32_t kDefaultOptionWeight = 1;

// Stone Shield carrier for secondary potential transfer (Character.wz/Shield)
inline constexpr int32_t kStoneShieldItemId = 1'092'068;
inline constexpr int32_t kStoneShieldPrice = 25'000;
inline constexpr int32_t kSecondaryTransferPrice = 100'000;
inline constexpr int32_t kSecondaryTransferExistingShieldPrice =
    kSecondaryTransferPrice - kStoneShieldPrice;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_CUBE_CONSTANTS_H_

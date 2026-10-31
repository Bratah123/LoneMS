#ifndef LONEMS_GAME_CONSTANTS_ITEM_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_CONSTANTS_H_

#include <cstdint>

namespace lonems::game::constants {

// A dropped equip's stat moves by up to stat / 10 either way
inline constexpr int32_t kItemVarianceDivisor = 10;
// No stat moves by more than 5 from the template
inline constexpr int32_t kItemVarianceMax = 5;
// A nonzero stat can always move by at least 1
inline constexpr int32_t kItemVarianceMin = 1;
// A new pet starts at full repleteness
inline constexpr uint8_t kNewPetRepleteness = 100;
// A new pet starts at level 1 with no tameness
inline constexpr uint8_t kNewPetLevel = 1;
inline constexpr int16_t kNewPetTameness = 0;
// Item.wz pet life is in days
inline constexpr int64_t kPetLifeUnitMillis = 24LL * 60 * 60 * 1000;
// sub_5DB920 0x5DB920 disconnects on a tab count above it
inline constexpr uint8_t kInventoryMaxSlotCount = 96;
// sub_5C00A0 0x5C00A0 adds 4 per purchase
inline constexpr uint8_t kInventorySlotIncrement = 4;
// sub_5C00A0 0x5C00A0 needs 2500 of a balance and shows it in StringPool 8236
inline constexpr int32_t kInventorySlotIncrementPrice = 2500;
// sub_5D7400 0x5D7400 sends type 6 for it: every tab, its Special.wz delta each
inline constexpr int32_t kAllTabsSlotIncItemId = 9116000;
// sub_5DC240 0x5DC240 disconnects on a character slot count above it
inline constexpr uint8_t kCharacterMaxSlotCount = 32;
// sub_5CA580 0x5CA580 buys one character slot
inline constexpr uint8_t kCharacterSlotIncrement = 1;
// sub_5DC620 0x5DC620 stores it for 0 days, dword_1ACD424
inline constexpr int64_t kEquipExtPermanentFileTime = 0x0217E646BB058000;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_CONSTANTS_H_

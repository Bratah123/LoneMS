#ifndef LONEMS_GAME_CONSTANTS_ITEM_ITEM_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_ITEM_CONSTANTS_H_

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
// CCashShop::OnCashItemResIncSlotCountDone 0x5DB920 disconnects above it
inline constexpr uint8_t kInventoryMaxSlotCount = 96;
// CCashShop::OnExItemSlot 0x5C00A0 adds 4 per purchase
inline constexpr uint8_t kInventorySlotIncrement = 4;
// CCashShop::OnExItemSlot 0x5C00A0 needs 2500 of a balance, StringPool 8236
inline constexpr int32_t kInventorySlotIncrementPrice = 2500;
// OnBuyAllSlotInc 0x5D6140 fills every tab to 96, ignoring its WZ delta of 8
inline constexpr int32_t kAllTabsSlotIncItemId = 9116000;
// OnCashItemResIncCharacterSlotCountDone 0x5DC240 disconnects above it
inline constexpr uint8_t kCharacterMaxSlotCount = 32;
// CCashShop::OnIncCharacterSlotCount 0x5CA580 buys one character slot
inline constexpr uint8_t kCharacterSlotIncrement = 1;
// OnCashItemResEnableEquipSlotExtDone 0x5DC620: 0 days -> dword_1ACD424
inline constexpr int64_t kEquipExtPermanentFileTime = 0x0217E646BB058000;
// Pixels a bridle item's catch rect may miss by, for movement lag
inline constexpr int32_t kBridleRectSlack = 50;
// FindHitMobInRect 0xAF2BD0 tests the body, which rises this far over the foot
inline constexpr int32_t kBridleMobBodyHeight = 120;
// WearEquipItem 0x71439A opens the Pocket for either quest -> CWvsContext+212
inline constexpr uint16_t kPocketSlotQuest = 6500;
// SetCharacterData 0x16ADAFD, the other quest that sets CWvsContext+212
inline constexpr uint16_t kPocketSlotQuestAlternate = 7884;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_ITEM_CONSTANTS_H_

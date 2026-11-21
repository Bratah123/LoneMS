#ifndef LONEMS_GAME_CONSTANTS_COMPANION_PET_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_COMPANION_PET_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// CUser+36052 holds 3 ZRef<CPet>
inline constexpr size_t kPetSlotCount = 3;
// CUIUserInfoExceptionList::AddToList 0x13C3DD0 stops at 10
inline constexpr size_t kPetExceptionListMax = 10;
// CUIUserInfoExceptionList: the entry that stands for mesos
inline constexpr int32_t kPetExceptionMesos = 0x7FFFFFFF;
// A pet stops at this level, closeness and fullness
inline constexpr uint8_t kPetMaxLevel = 30;
inline constexpr int32_t kPetMaxTameness = 30000;
inline constexpr int32_t kPetMaxRepleteness = 100;
// The closeness of levels 2 to 30, which the client does not hold
inline constexpr std::array<int32_t, 29> kPetClosenessTable = {
    1,    3,    6,     14,    31,    60,    108,   181,   287,  434,
    632,  891,  1224,  1642,  2161,  2793,  3557,  4467,  5542, 6801,
    8263, 9950, 11882, 14084, 16578, 19391, 22547, 26074, 30000};

// CPet::OnResolveMoveAction 0xBC2980: action >> 1 == 2 stands, bit 0 is facing
inline constexpr uint8_t kPetStandAction = 4;
// UpdatePets looks at the pets this often
inline constexpr std::chrono::seconds kPetUpdateInterval{60};
// One hunger step every 3 updates, 180 s
inline constexpr int32_t kPetHungerUpdates = 3;
// A pet this hungry goes home and comes back at the second value
inline constexpr int32_t kPetHungryLeaveRepleteness = 5;
inline constexpr int32_t kPetHungryReturnRepleteness = 15;
inline constexpr std::chrono::seconds kPetInteractionInterval{1};
inline constexpr std::chrono::milliseconds kPetActionInterval{200};
// CP 486 chat is the client's own WZ text, capped for the relay
inline constexpr size_t kPetChatMaxLength = 64;
// A pet path may end this far from its owner's server position
inline constexpr int32_t kPetMaxOwnerDistanceX = 600;
inline constexpr int32_t kPetMaxOwnerDistanceY = 300;
// TryPickUpDropByPet 0x6F0A10 rect 25 and 50, with slack for the trailing drop
inline constexpr int32_t kPetPickUpRangeX = 50;
inline constexpr int32_t kPetPickUpRangeY = 100;
// UpdateChasingDropForPet 0x6F56A0 chase 125 and 275, with slack
inline constexpr int32_t kPetPickUpOwnerRangeX = 400;
inline constexpr int32_t kPetPickUpOwnerRangeY = 300;
// CWvsContext::SendActivatePetRequest 0x16DA8B0 field limit, string 480
inline constexpr uint32_t kFieldOptPetLimit = 0x8000;
// The one shop every pet with the shop skill opens
inline constexpr int32_t kPetShopId = 1012004;
// is_script_run_pet_life_item 0x55A0B0 and the Water of Life category
inline constexpr int32_t kPremiumWaterOfLifeItemId = 5689000;
inline constexpr int32_t kWaterOfLifeCategory = 518;
// QuestEx 12334 key autoEat, GetPetSkillSettingFromQuestEx 0x6CF620
inline constexpr uint16_t kPetSkillSettingQuestId = 12334;
// CWvsContext::SendCashPetSkillSettingRequest 0x167AC00 first u32
inline constexpr uint32_t kPetSkillSettingAutoEat = 0x100;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_COMPANION_PET_CONSTANTS_H_

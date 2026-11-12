#ifndef LONEMS_GAME_CONSTANTS_JOB_KAISER_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_KAISER_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// CUIKaiserTransForm+9300 / +9304 / +9308, the Dragon Link command slots
inline constexpr size_t kDragonLinkSlotCount = 3;
// The CP 412 after an attack comes in the same frame chain as the attack
inline constexpr std::chrono::milliseconds kSmashCountWindow{1000};
// SendRequestKaiserFlyingSwordStart 0x1533230 sends at most mobCount ids
inline constexpr size_t kMaxFlyingSwordTargets = 15;
// Pressure Chain's Skill.wz has a stun prop and no time: Piercing Blaze's
inline constexpr std::chrono::seconds kPressureChainStunTime{2};

// GetKaiserWingItemIDbyLevel: the wing from the second gauge stage
inline constexpr int32_t kKaiserWingItemStage1 = 5010088;
inline constexpr int32_t kKaiserWingItemStage2 = 5010089;
// GetKaiserTailItemIDbyLevel: the tail from the second gauge stage
inline constexpr int32_t kKaiserTailItemStage1 = 5010091;
inline constexpr int32_t kKaiserTailItemStage2 = 5010092;

// is_kaiser_color_change_item 0x6DA150
inline constexpr int32_t kKaiserMainColorItem = 2350004;
inline constexpr int32_t kKaiserSubColorItem = 2350005;
inline constexpr int32_t kKaiserPremiumBlackItem = 2350006;
inline constexpr int32_t kKaiserColorRevertItem = 2350007;
// The QuestEx SendKaiserColorChangeItemUseRequest 0x16799D0 reads
inline constexpr uint16_t kKaiserColorQuest = 12860;
// A new hue the color items roll, as a rotation in degrees
inline constexpr int32_t kKaiserHueMin = 1;
inline constexpr int32_t kKaiserHueMax = 359;

// The QuestEx quests 25723 and 25724 read for Dragon Link and a full gauge
inline constexpr uint16_t kKaiserTutorialQuest = 25700;
inline constexpr uint16_t kDragonLinkPracticeQuest = 25723;
inline constexpr uint16_t kFailedTransformationQuest = 25724;
// Quest.wz Check.img 25723 end demand: command1 at least 10
inline constexpr int32_t kDragonLinkPracticeCommands = 10;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_KAISER_CONSTANTS_H_

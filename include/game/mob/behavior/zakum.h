#ifndef LONEMS_GAME_MOB_BEHAVIOR_ZAKUM_H_
#define LONEMS_GAME_MOB_BEHAVIOR_ZAKUM_H_

#include <array>
#include <cstdint>

#include "game/mob/mob_fwd.h"

namespace lonems::game::mob {

inline constexpr size_t kZakumArmCount = 8;
inline constexpr MobAppearType kZakumBodyAppear = MobAppearType::kTrembleRegen;

struct ZakumVariant {
  int32_t altar_field = 0;
  int32_t first_body = 0;
  int32_t second_body = 0;
  int32_t last_body = 0;
  std::array<int32_t, kZakumArmCount> arms{};
};

inline constexpr ZakumVariant kEasyZakum{
    .altar_field = 280030200,
    .first_body = 8800020,
    .second_body = 8800021,
    .last_body = 8800022,
    .arms = {8800023, 8800024, 8800025, 8800026, 8800027, 8800028, 8800029,
             8800030}};

inline constexpr ZakumVariant kNormalZakum{
    .altar_field = 280030100,
    .first_body = 8800000,
    .second_body = 8800001,
    .last_body = 8800002,
    .arms = {8800003, 8800004, 8800005, 8800006, 8800007, 8800008, 8800009,
             8800010}};

inline constexpr ZakumVariant kChaosZakum{
    .altar_field = 280030000,
    .first_body = 8800100,
    .second_body = 8800101,
    .last_body = 8800102,
    .arms = {8800103, 8800104, 8800105, 8800106, 8800107, 8800108, 8800109,
             8800110}};

}  // namespace lonems::game::mob

#endif

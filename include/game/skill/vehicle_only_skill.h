#ifndef LONEMS_GAME_SKILL_VEHICLE_ONLY_SKILL_H_
#define LONEMS_GAME_SKILL_VEHICLE_ONLY_SKILL_H_

#include <algorithm>
#include <array>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::game::skill {

inline constexpr int32_t kNoRequiredVehicle = 0;
inline constexpr int32_t kDemolishizerVehicle = 1932297;

struct VehicleOnlySkill {
  SkillId skill;
  int32_t vehicle_id = kNoRequiredVehicle;
};

inline constexpr auto kVehicleOnlySkills = std::to_array<VehicleOnlySkill>({
    {.skill = SkillId::kCommonDemolishizerDrillRush,
     .vehicle_id = kDemolishizerVehicle},
});

[[nodiscard]] constexpr int32_t RequiredVehicleOf(const int32_t skill_id) {
  for (const VehicleOnlySkill& entry : kVehicleOnlySkills) {
    if (SkillIdValue(entry.skill) == skill_id) {
      return entry.vehicle_id;
    }
  }
  return kNoRequiredVehicle;
}

[[nodiscard]] constexpr bool IsVehicleRequiredBySkill(
    const int32_t vehicle_id) {
  return vehicle_id != kNoRequiredVehicle &&
         std::ranges::any_of(kVehicleOnlySkills,
                             [vehicle_id](const VehicleOnlySkill& entry) {
                               return entry.vehicle_id == vehicle_id;
                             });
}

}

#endif

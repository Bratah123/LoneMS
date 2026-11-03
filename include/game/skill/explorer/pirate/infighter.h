#ifndef LONEMS_GAME_SKILL_EXPLORER_PIRATE_INFIGHTER_H_
#define LONEMS_GAME_SKILL_EXPLORER_PIRATE_INFIGHTER_H_

#include <cstddef>
#include <cstdint>

#include "game/stat/temporary_stat.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The charge skill's SkillValues slot: set when an attack paid from the gauge
inline constexpr size_t kEnergyDrainedValue = 1;

// get_viper_charge_skill 0xCE2180 on the user, 0 when none is learned
[[nodiscard]] int32_t GetViperChargeSkill(const user::User& user);

// 0x1539F50: nViperEnergyCharge is set and the gauge is above 0
[[nodiscard]] bool IsEnergyFull(const stat::TemporaryStats& temporary);

// Raises the gauge up to the charge skill's z, unless it is full
void AddEnergy(user::User& user, int32_t amount);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_PIRATE_INFIGHTER_H_

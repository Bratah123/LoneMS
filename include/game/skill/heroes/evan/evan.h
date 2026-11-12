#ifndef LONEMS_GAME_SKILL_HEROES_EVAN_EVAN_H_
#define LONEMS_GAME_SKILL_HEROES_EVAN_EVAN_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "game/constants/job/evan_constants.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// __get_dragon_idx 0x6E9C80: 2200 is 0, 2210-2218 are 1-9, else -1
[[nodiscard]] int32_t GetDragonIdx(int32_t job);
// A dragon job in a field that is not CField_NoDragon (type 28)
[[nodiscard]] bool HasDragon(const user::User& user);
// CP 513 against DoActiveSkill_Glide (start) and ResetEvanDragonGlide (end)
[[nodiscard]] std::optional<std::string_view> CheckDragonGlide(
    const user::User& user, constants::DragonGlideMode mode,
    int32_t vehicle_id);
// GetAbnormalityStateResistant: 22171052's asrR while its summon is out
[[nodiscard]] int32_t GetOnyxDragonAsrR(const user::User& user);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_HEROES_EVAN_EVAN_H_

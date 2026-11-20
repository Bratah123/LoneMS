#ifndef LONEMS_GAME_SKILL_VOYAGE_VOYAGE_SKILL_H_
#define LONEMS_GAME_SKILL_VOYAGE_VOYAGE_SKILL_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// CVoyageField +6460, which only Fire Cannon in field type 56 adds
[[nodiscard]] int32_t GetVoyageTargetUp(const user::User& user,
                                        int32_t skill_id);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_VOYAGE_VOYAGE_SKILL_H_

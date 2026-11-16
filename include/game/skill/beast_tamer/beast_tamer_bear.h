#ifndef LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_BEAR_H_
#define LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_BEAR_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::combat {
struct AttackRequest;
}  // namespace lonems::game::combat

namespace lonems::game::skill {

// sub_149E800 0x149E800: one CP 146 inside the area level's moved lt / rb
void IssueBeastAreaDotTicket(user::User& user,
                             const combat::AttackRequest& request,
                             int32_t area_skill_id);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_BEAR_H_

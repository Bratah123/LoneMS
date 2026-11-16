#ifndef LONEMS_GAME_SKILL_TOWN_PORTAL_H_
#define LONEMS_GAME_SKILL_TOWN_PORTAL_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "game/field/field_state.h"
#include "game/skill/skill_handler.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The cast point within slack of the server's position on both axes
[[nodiscard]] bool IsCastPointNearUser(const user::User& user,
                                       field::FieldPoint point, int32_t slack);
// CPortalList::FindPortal 0xBD6310: a walkable portal near the cast point
[[nodiscard]] bool IsCastPointNearPortal(const wz::FieldTemplate& field,
                                         field::FieldPoint point,
                                         int32_t range);

// DoActiveSkill_TownPortal 0x153B4B0: why a door may not open at the point
[[nodiscard]] std::optional<std::string_view> CheckTownPortal(
    const user::User& user, const SkillUseRequest& request);
// The door to the field's returnMap at the cast point, for the level's time s
void CastTownPortal(user::User& user, const wz::SkillEntry& skill,
                    int32_t level, const SkillUseRequest& request);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_TOWN_PORTAL_H_

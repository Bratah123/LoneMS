#ifndef LONEMS_GAME_SKILL_SENGOKU_KANNA_KANNA_H_
#define LONEMS_GAME_SKILL_SENGOKU_KANNA_KANNA_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The fox follows while 40020109 is learned: LP 526 to the field, owner too
void PlaceHakuFox(user::User& user);
// LP 523 to the field when the fox's state changes
void SetHakuFoxShown(user::User& user, bool shown);

// ChangeFoxMan is held and Haku stands in human form beside the user
[[nodiscard]] bool HasFoxMan(const user::User& user);
// Haku Perfected 42120011 is learned, so LP 507 sets the upgraded flag
[[nodiscard]] bool IsHakuPerfected(const user::User& user);
// A held ChangeFoxMan that rode a migration: the arrival's remote view shows it
void PlaceHeldFoxMan(user::User& user);
// ActionSet::GetSkillID 0x8B8080: the 4212102x id when upgraded, 0 if none
[[nodiscard]] int32_t GetFoxManActionSetSkill(uint32_t action_set,
                                              bool upgraded);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_SENGOKU_KANNA_KANNA_H_

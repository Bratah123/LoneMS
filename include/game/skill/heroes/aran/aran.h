#ifndef LONEMS_GAME_SKILL_HEROES_ARAN_ARAN_H_
#define LONEMS_GAME_SKILL_HEROES_ARAN_ARAN_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// CUserLocal::ClearCombo 0x148EE20: 20000017 for job 2000, else 21000000
[[nodiscard]] int32_t GetComboSourceSkill(int32_t job);
// CUserLocal+0xD2CC as the server last told the client
[[nodiscard]] int32_t GetCombo(const user::User& user);
// LP 607 with the new count, at most kMaxAranCombo
void IncCombo(user::User& user, int32_t amount);
// The same through LP 608, which also clears the exclusive request flag
void IncComboByComboRecharge(user::User& user, int32_t amount);
// GetAbnormalityStateResistantTotal 0xD0B2BC: 21110000 w per stack
[[nodiscard]] int32_t GetAdvancedComboAbilityAsrR(const user::User& user);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_HEROES_ARAN_ARAN_H_

#ifndef LONEMS_GAME_COMBAT_ATTACK_HANDLER_H_
#define LONEMS_GAME_COMBAT_ATTACK_HANDLER_H_

#include <cstdint>

#include "game/combat/combat.h"
#include "game/skill/skill_id.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::combat {

// Runs after an accepted CP 105 / 106 / 107 has dealt its damage
using AttackHandlerFunction = void (*)(user::User& user,
                                       const AttackRequest& request,
                                       const wz::SkillLevelData& skill,
                                       const AttackResult& result);

// Static init only, before FreezeAttackHandlers
void RegisterAttackHandler(int32_t skill_id, AttackHandlerFunction handler);
// Sorts the table. False on a duplicate or an id Skill.wz lacks
[[nodiscard]] bool FreezeAttackHandlers();
// nullptr when the attack needs nothing past the generic path
[[nodiscard]] AttackHandlerFunction FindAttackHandler(int32_t skill_id);

}  // namespace lonems::game::combat

#define LONEMS_ATTACK_HANDLER_CONCAT_INNER(a, b) a##b
#define LONEMS_ATTACK_HANDLER_CONCAT(a, b) \
  LONEMS_ATTACK_HANDLER_CONCAT_INNER(a, b)
#define LONEMS_ATTACK_HANDLER_IMPL(skill_id, counter)                        \
  static void LONEMS_ATTACK_HANDLER_CONCAT(LoneMSAttackHandler, counter)(    \
      ::lonems::user::User & user,                                           \
      const ::lonems::game::combat::AttackRequest& request,                  \
      const ::lonems::wz::SkillLevelData& skill,                             \
      const ::lonems::game::combat::AttackResult& result);                   \
  [[maybe_unused]] static const bool LONEMS_ATTACK_HANDLER_CONCAT(           \
      kLoneMSAttackHandlerRegistered, counter) = [] {                        \
    ::lonems::game::combat::RegisterAttackHandler(                           \
        ::lonems::game::skill::SkillIdValue(skill_id),                       \
        &LONEMS_ATTACK_HANDLER_CONCAT(LoneMSAttackHandler, counter));        \
    return true;                                                             \
  }();                                                                       \
  static void LONEMS_ATTACK_HANDLER_CONCAT(LoneMSAttackHandler, counter)(    \
      [[maybe_unused]] ::lonems::user::User & user,                          \
      [[maybe_unused]] const ::lonems::game::combat::AttackRequest& request, \
      [[maybe_unused]] const ::lonems::wz::SkillLevelData& skill,            \
      [[maybe_unused]] const ::lonems::game::combat::AttackResult& result)
#define LONEMS_ATTACK_HANDLER(skill_id) \
  LONEMS_ATTACK_HANDLER_IMPL(skill_id, __COUNTER__)

#endif  // LONEMS_GAME_COMBAT_ATTACK_HANDLER_H_

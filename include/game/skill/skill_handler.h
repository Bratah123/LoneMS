#ifndef LONEMS_GAME_SKILL_SKILL_HANDLER_H_
#define LONEMS_GAME_SKILL_SKILL_HANDLER_H_

#include <cstdint>
#include <optional>

#include "game/skill/skill_id.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// CUserLocal::FindParty 0x1531470 answers this when the caster has no party
inline constexpr uint8_t kNoPartyMemberBits = 0x80;

// What a validated CP 229 skill use carries into a handler
struct SkillUseRequest {
  int32_t skill_id = 0;
  int32_t level = 0;
  uint32_t update_time = 0;
  // FindParty's bitmap for a party skill. Party slot i is 1 << (5 - i)
  std::optional<uint8_t> affected_member_bits;
};

using SkillHandlerFunction = void (*)(user::User& user,
                                      const wz::SkillEntry& skill,
                                      int32_t level,
                                      const SkillUseRequest& request);

// Static init only, before FreezeSkillHandlers
void RegisterSkillHandler(int32_t skill_id, SkillHandlerFunction handler);
// Sorts the table. False on a duplicate or an id Skill.wz lacks
[[nodiscard]] bool FreezeSkillHandlers();
// nullptr when the skill takes the generic path
[[nodiscard]] SkillHandlerFunction FindSkillHandler(int32_t skill_id);

}  // namespace lonems::game::skill

#define LONEMS_SKILL_HANDLER_CONCAT_INNER(a, b) a##b
#define LONEMS_SKILL_HANDLER_CONCAT(a, b) \
  LONEMS_SKILL_HANDLER_CONCAT_INNER(a, b)
#define LONEMS_SKILL_HANDLER_IMPL(skill_id, counter)                         \
  static void LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillHandler, counter)(      \
      ::lonems::user::User & user, const ::lonems::wz::SkillEntry& skill,    \
      int32_t level, const ::lonems::game::skill::SkillUseRequest& request); \
  [[maybe_unused]] static const bool LONEMS_SKILL_HANDLER_CONCAT(            \
      kLoneMSSkillHandlerRegistered, counter) = [] {                         \
    ::lonems::game::skill::RegisterSkillHandler(                             \
        ::lonems::game::skill::SkillIdValue(skill_id),                       \
        &LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillHandler, counter));          \
    return true;                                                             \
  }();                                                                       \
  static void LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillHandler, counter)(      \
      [[maybe_unused]] ::lonems::user::User & user,                          \
      [[maybe_unused]] const ::lonems::wz::SkillEntry& skill,                \
      [[maybe_unused]] int32_t level,                                        \
      [[maybe_unused]] const ::lonems::game::skill::SkillUseRequest& request)
#define LONEMS_SKILL_HANDLER(skill_id) \
  LONEMS_SKILL_HANDLER_IMPL(skill_id, __COUNTER__)

#endif  // LONEMS_GAME_SKILL_SKILL_HANDLER_H_

#ifndef LONEMS_GAME_SKILL_SKILL_HANDLER_H_
#define LONEMS_GAME_SKILL_SKILL_HANDLER_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/skill/skill_id.h"
#include "game/summoned/summoned.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// CUserLocal::FindParty 0x1531470 answers this when the caster has no party
inline constexpr uint8_t kNoPartyMemberBits = 0x80;

// DoActiveSkill_StatChange 0x1547090 collects at most this many mobs
inline constexpr size_t kMaxSkillTargetMobs = 15;

struct SkillTargetMobs {
  std::array<uint32_t, kMaxSkillTargetMobs> ids{};
  size_t count = 0;

  [[nodiscard]] std::span<const uint32_t> list() const {
    return std::span(ids).first(count);
  }
};

// What a validated CP 229 skill use carries into a handler
struct SkillUseRequest {
  int32_t skill_id = 0;
  int32_t level = 0;
  uint32_t update_time = 0;
  // FindParty's bitmap for a party skill. Party slot i is 1 << (5 - i)
  std::optional<uint8_t> affected_member_bits;
  // Where a summon skill puts its summon
  std::optional<summoned::SummonedSkillUse> summon;
  // The mobs the client found for a skill that lists them
  SkillTargetMobs target_mobs;
};

using SkillHandlerFunction = void (*)(user::User& user,
                                      const wz::SkillEntry& skill,
                                      int32_t level,
                                      const SkillUseRequest& request);

// The seconds of cooltime one use starts, 0 for none
using SkillCooltimeFunction = int32_t (*)(const user::User& user,
                                          const wz::SkillEntry& skill,
                                          int32_t level);

// Static init only, before FreezeSkillHandlers
void RegisterSkillHandler(int32_t skill_id, SkillHandlerFunction handler);
void RegisterSkillCooltime(int32_t skill_id, SkillCooltimeFunction rule);
// Sorts every table. False on a duplicate or an id Skill.wz lacks
[[nodiscard]] bool FreezeSkillHandlers();
// nullptr when the skill takes the generic path
[[nodiscard]] SkillHandlerFunction FindSkillHandler(int32_t skill_id);
// nullptr when the Skill.wz cooltime applies
[[nodiscard]] SkillCooltimeFunction FindSkillCooltime(int32_t skill_id);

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

#define LONEMS_SKILL_COOLTIME_IMPL(skill_id, counter)                          \
  static int32_t LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillCooltime, counter)(    \
      const ::lonems::user::User& user, const ::lonems::wz::SkillEntry& skill, \
      int32_t level);                                                          \
  [[maybe_unused]] static const bool LONEMS_SKILL_HANDLER_CONCAT(              \
      kLoneMSSkillCooltimeRegistered, counter) = [] {                          \
    ::lonems::game::skill::RegisterSkillCooltime(                              \
        ::lonems::game::skill::SkillIdValue(skill_id),                         \
        &LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillCooltime, counter));           \
    return true;                                                               \
  }();                                                                         \
  static int32_t LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillCooltime, counter)(    \
      [[maybe_unused]] const ::lonems::user::User& user,                       \
      [[maybe_unused]] const ::lonems::wz::SkillEntry& skill,                  \
      [[maybe_unused]] int32_t level)
#define LONEMS_SKILL_COOLTIME(skill_id) \
  LONEMS_SKILL_COOLTIME_IMPL(skill_id, __COUNTER__)

#endif  // LONEMS_GAME_SKILL_SKILL_HANDLER_H_

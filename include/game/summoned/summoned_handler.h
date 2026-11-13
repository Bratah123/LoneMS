#ifndef LONEMS_GAME_SUMMONED_SUMMONED_HANDLER_H_
#define LONEMS_GAME_SUMMONED_SUMMONED_HANDLER_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "game/skill/skill_id.h"
#include "game/summoned/summoned.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::summoned {

// A CP 505 summon skill, run for its requester. True when it took effect
using SummonedSkillHandlerFunction =
    bool (*)(user::User& user, Summoned& summoned, const wz::SkillEntry& skill,
             int32_t level, const SummonedSkillRequest& request,
             SummonedClock::time_point now);

// Runs after an accepted CP 503 has dealt its damage
using SummonedAttackHandlerFunction = void (*)(
    user::User& user, const Summoned& summoned,
    const SummonedAttackRequest& request, const wz::SkillLevelData& skill,
    const combat::AttackResult& result);

// The skill behind a CP 503 sent with kOwnAttackSkillId
using SummonedOwnAttackFunction = int32_t (*)(const user::User& user,
                                              const Summoned& summoned);

// Runs before a CP 503 is counted or dealt. A reason refuses the attack
using SummonedAttackGateFunction = std::optional<std::string_view> (*)(
    user::User& user, const Summoned& summoned,
    const SummonedAttackRequest& request, SummonedClock::time_point now);

// The most summons one CP 229 cast creates
inline constexpr size_t kMaxSummonsPerCast = 4;

// The summon skills a cast creates in place of the cast skill's own summon
struct SummonedCast {
  std::array<int32_t, kMaxSummonsPerCast> skill_ids{};
  // Where each goes, the CP 229 point when unset
  std::array<std::optional<SummonedPosition>, kMaxSummonsPerCast> positions{};
  // The rect every summon of the cast attacks inside
  std::optional<SummonedBounds> bounds;
  // The LP 747 level of each, the cast's level when unset
  std::array<std::optional<uint8_t>, kMaxSummonsPerCast> levels{};
  size_t count = 0;

  [[nodiscard]] std::span<const int32_t> ids() const {
    return std::span(skill_ids).first(count);
  }
};

// Picks a cast's summons and removes the user's summons they replace
using SummonedCastFunction = SummonedCast (*)(user::User& user,
                                              const wz::SkillEntry& skill,
                                              int32_t level);

// CSummoned::Init(CInPacket) 0xD61960 nLookID of a new summon, 0 for its own
using SummonedLookFunction = int32_t (*)(const user::User& user);

// Static init only, before FreezeSummonedHandlers
void RegisterSummonedSkillHandler(int32_t summoned_skill_id, int32_t skill_id,
                                  SummonedSkillHandlerFunction handler);
void RegisterSummonedAttackHandler(int32_t summoned_skill_id,
                                   int32_t attack_skill_id,
                                   SummonedAttackHandlerFunction handler);
void RegisterSummonedOwnAttack(int32_t summoned_skill_id,
                               SummonedOwnAttackFunction resolve);
void RegisterSummonedAttackGate(int32_t summoned_skill_id,
                                int32_t attack_skill_id,
                                SummonedAttackGateFunction gate);
void RegisterSummonedType(int32_t summoned_skill_id, SummonedType type);
void RegisterSummonedCast(int32_t summoned_skill_id, SummonedCastFunction cast);
void RegisterSummonedNoTerm(int32_t summoned_skill_id);
void RegisterSummonedPartySkill(int32_t summoned_skill_id);
void RegisterSummonedLook(int32_t summoned_skill_id, SummonedLookFunction look);
void RegisterSummonedFirstSkillDelay(int32_t summoned_skill_id,
                                     std::chrono::milliseconds delay);
// Sorts every table. False on a duplicate or an id Skill.wz has no node for
[[nodiscard]] bool FreezeSummonedHandlers();

// nullptr when the summon has no such skill
[[nodiscard]] SummonedSkillHandlerFunction FindSummonedSkillHandler(
    int32_t summoned_skill_id, int32_t skill_id);
// The summon's own skill and every attack skill with a handler or a gate
[[nodiscard]] bool IsSummonedAttackSkill(int32_t summoned_skill_id,
                                         int32_t attack_skill_id);
// nullptr when the attack needs nothing past the generic path
[[nodiscard]] SummonedAttackHandlerFunction FindSummonedAttackHandler(
    int32_t summoned_skill_id, int32_t attack_skill_id);
// nullptr when the attack passes on the generic checks alone
[[nodiscard]] SummonedAttackGateFunction FindSummonedAttackGate(
    int32_t summoned_skill_id, int32_t attack_skill_id);
// The registered choice, else the summon's own skill
[[nodiscard]] int32_t ResolveSummonedOwnAttack(const user::User& user,
                                               const Summoned& summoned);
// nullptr when the type comes from the Skill.wz summon node
[[nodiscard]] const SummonedType* FindSummonedType(int32_t summoned_skill_id);
// nullptr when the cast creates the cast skill's own summon
[[nodiscard]] SummonedCastFunction FindSummonedCast(int32_t summoned_skill_id);
// The summon stays until removed, whatever its Skill.wz time says
[[nodiscard]] bool IsSummonedNoTerm(int32_t summoned_skill_id);
// CUserPool::DoHealNearHealingRobot 0x155BC70: party members send its CP 505
[[nodiscard]] bool IsSummonedPartySkill(int32_t summoned_skill_id);
// The registered look of a new summon, else 0
[[nodiscard]] int32_t GetSummonedLook(const user::User& user,
                                      int32_t summoned_skill_id);
// The registered wait before the first heal or buff, nullopt for the default
[[nodiscard]] std::optional<std::chrono::milliseconds>
FindSummonedFirstSkillDelay(int32_t summoned_skill_id);

}  // namespace lonems::game::summoned

#define LONEMS_SUMMONED_HANDLER_CONCAT_INNER(a, b) a##b
#define LONEMS_SUMMONED_HANDLER_CONCAT(a, b) \
  LONEMS_SUMMONED_HANDLER_CONCAT_INNER(a, b)

#define LONEMS_SUMMONED_SKILL_HANDLER_IMPL(summoned_skill_id, skill_id,      \
                                           counter)                          \
  static bool LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedSkill, counter)(  \
      ::lonems::user::User & user,                                           \
      ::lonems::game::summoned::Summoned & summoned,                         \
      const ::lonems::wz::SkillEntry& skill, int32_t level,                  \
      const ::lonems::game::summoned::SummonedSkillRequest& request,         \
      ::lonems::game::summoned::SummonedClock::time_point now);              \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT(         \
      kLoneMSSummonedSkillRegistered, counter) = [] {                        \
    ::lonems::game::summoned::RegisterSummonedSkillHandler(                  \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id),              \
        ::lonems::game::skill::SkillIdValue(skill_id),                       \
        &LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedSkill, counter));      \
    return true;                                                             \
  }();                                                                       \
  static bool LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedSkill, counter)(  \
      [[maybe_unused]] ::lonems::user::User & user,                          \
      [[maybe_unused]] ::lonems::game::summoned::Summoned & summoned,        \
      [[maybe_unused]] const ::lonems::wz::SkillEntry& skill,                \
      [[maybe_unused]] int32_t level,                                        \
      [[maybe_unused]] const ::lonems::game::summoned::SummonedSkillRequest& \
          request,                                                           \
      [[maybe_unused]] ::lonems::game::summoned::SummonedClock::time_point   \
          now)
#define LONEMS_SUMMONED_SKILL_HANDLER(summoned_skill_id, skill_id) \
  LONEMS_SUMMONED_SKILL_HANDLER_IMPL(summoned_skill_id, skill_id, __COUNTER__)

#define LONEMS_SUMMONED_ATTACK_HANDLER_IMPL(summoned_skill_id,                \
                                            attack_skill_id, counter)         \
  static void LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedAttack, counter)(  \
      ::lonems::user::User & user,                                            \
      const ::lonems::game::summoned::Summoned& summoned,                     \
      const ::lonems::game::summoned::SummonedAttackRequest& request,         \
      const ::lonems::wz::SkillLevelData& skill,                              \
      const ::lonems::game::combat::AttackResult& result);                    \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT(          \
      kLoneMSSummonedAttackRegistered, counter) = [] {                        \
    ::lonems::game::summoned::RegisterSummonedAttackHandler(                  \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id),               \
        ::lonems::game::skill::SkillIdValue(attack_skill_id),                 \
        &LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedAttack, counter));      \
    return true;                                                              \
  }();                                                                        \
  static void LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedAttack, counter)(  \
      [[maybe_unused]] ::lonems::user::User & user,                           \
      [[maybe_unused]] const ::lonems::game::summoned::Summoned& summoned,    \
      [[maybe_unused]] const ::lonems::game::summoned::SummonedAttackRequest& \
          request,                                                            \
      [[maybe_unused]] const ::lonems::wz::SkillLevelData& skill,             \
      [[maybe_unused]] const ::lonems::game::combat::AttackResult& result)
#define LONEMS_SUMMONED_ATTACK_HANDLER(summoned_skill_id, attack_skill_id) \
  LONEMS_SUMMONED_ATTACK_HANDLER_IMPL(summoned_skill_id, attack_skill_id,  \
                                      __COUNTER__)

#define LONEMS_SUMMONED_OWN_ATTACK_IMPL(summoned_skill_id, counter)         \
  static int32_t LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedOwnAttack,    \
                                                counter)(                   \
      const ::lonems::user::User& user,                                     \
      const ::lonems::game::summoned::Summoned& summoned);                  \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT(        \
      kLoneMSSummonedOwnAttackRegistered, counter) = [] {                   \
    ::lonems::game::summoned::RegisterSummonedOwnAttack(                    \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id),             \
        &LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedOwnAttack, counter)); \
    return true;                                                            \
  }();                                                                      \
  static int32_t LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedOwnAttack,    \
                                                counter)(                   \
      [[maybe_unused]] const ::lonems::user::User& user,                    \
      [[maybe_unused]] const ::lonems::game::summoned::Summoned& summoned)
#define LONEMS_SUMMONED_OWN_ATTACK(summoned_skill_id) \
  LONEMS_SUMMONED_OWN_ATTACK_IMPL(summoned_skill_id, __COUNTER__)

#define LONEMS_SUMMONED_ATTACK_GATE_IMPL(summoned_skill_id, attack_skill_id,  \
                                         counter)                             \
  static std::optional<std::string_view> LONEMS_SUMMONED_HANDLER_CONCAT(      \
      LoneMSSummonedAttackGate, counter)(                                     \
      ::lonems::user::User & user,                                            \
      const ::lonems::game::summoned::Summoned& summoned,                     \
      const ::lonems::game::summoned::SummonedAttackRequest& request,         \
      ::lonems::game::summoned::SummonedClock::time_point now);               \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT(          \
      kLoneMSSummonedAttackGateRegistered, counter) = [] {                    \
    ::lonems::game::summoned::RegisterSummonedAttackGate(                     \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id),               \
        ::lonems::game::skill::SkillIdValue(attack_skill_id),                 \
        &LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedAttackGate, counter));  \
    return true;                                                              \
  }();                                                                        \
  static std::optional<std::string_view> LONEMS_SUMMONED_HANDLER_CONCAT(      \
      LoneMSSummonedAttackGate, counter)(                                     \
      [[maybe_unused]] ::lonems::user::User & user,                           \
      [[maybe_unused]] const ::lonems::game::summoned::Summoned& summoned,    \
      [[maybe_unused]] const ::lonems::game::summoned::SummonedAttackRequest& \
          request,                                                            \
      [[maybe_unused]] ::lonems::game::summoned::SummonedClock::time_point    \
          now)
#define LONEMS_SUMMONED_ATTACK_GATE(summoned_skill_id, attack_skill_id) \
  LONEMS_SUMMONED_ATTACK_GATE_IMPL(summoned_skill_id, attack_skill_id,  \
                                   __COUNTER__)

#define LONEMS_SUMMONED_TYPE_IMPL(summoned_skill_id, summoned_move,  \
                                  summoned_assist, counter)          \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT( \
      kLoneMSSummonedTypeRegistered, counter) = [] {                 \
    ::lonems::game::summoned::RegisterSummonedType(                  \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id),      \
        ::lonems::game::summoned::SummonedType{                      \
            .move_ability = (summoned_move),                         \
            .assist_type = (summoned_assist)});                      \
    return true;                                                     \
  }()
#define LONEMS_SUMMONED_TYPE(summoned_skill_id, summoned_move,                 \
                             summoned_assist)                                  \
  LONEMS_SUMMONED_TYPE_IMPL(summoned_skill_id, summoned_move, summoned_assist, \
                            __COUNTER__)

#define LONEMS_SUMMONED_CAST_IMPL(summoned_skill_id, counter)                 \
  static ::lonems::game::summoned::SummonedCast                               \
      LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedCast, counter)(            \
          ::lonems::user::User & user, const ::lonems::wz::SkillEntry& skill, \
          int32_t level);                                                     \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT(          \
      kLoneMSSummonedCastRegistered, counter) = [] {                          \
    ::lonems::game::summoned::RegisterSummonedCast(                           \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id),               \
        &LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedCast, counter));        \
    return true;                                                              \
  }();                                                                        \
  static ::lonems::game::summoned::SummonedCast                               \
  LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedCast, counter)(                \
      [[maybe_unused]] ::lonems::user::User & user,                           \
      [[maybe_unused]] const ::lonems::wz::SkillEntry& skill,                 \
      [[maybe_unused]] int32_t level)
#define LONEMS_SUMMONED_CAST(summoned_skill_id) \
  LONEMS_SUMMONED_CAST_IMPL(summoned_skill_id, __COUNTER__)

#define LONEMS_SUMMONED_NO_TERM_IMPL(summoned_skill_id, counter)     \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT( \
      kLoneMSSummonedNoTermRegistered, counter) = [] {               \
    ::lonems::game::summoned::RegisterSummonedNoTerm(                \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id));     \
    return true;                                                     \
  }()
#define LONEMS_SUMMONED_NO_TERM(summoned_skill_id) \
  LONEMS_SUMMONED_NO_TERM_IMPL(summoned_skill_id, __COUNTER__)

#define LONEMS_SUMMONED_PARTY_SKILL_IMPL(summoned_skill_id, counter) \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT( \
      kLoneMSSummonedPartySkillRegistered, counter) = [] {           \
    ::lonems::game::summoned::RegisterSummonedPartySkill(            \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id));     \
    return true;                                                     \
  }()
#define LONEMS_SUMMONED_PARTY_SKILL(summoned_skill_id) \
  LONEMS_SUMMONED_PARTY_SKILL_IMPL(summoned_skill_id, __COUNTER__)

#define LONEMS_SUMMONED_LOOK_IMPL(summoned_skill_id, counter)                 \
  static int32_t LONEMS_SUMMONED_HANDLER_CONCAT(                              \
      LoneMSSummonedLook, counter)(const ::lonems::user::User& user);         \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT(          \
      kLoneMSSummonedLookRegistered, counter) = [] {                          \
    ::lonems::game::summoned::RegisterSummonedLook(                           \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id),               \
        &LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedLook, counter));        \
    return true;                                                              \
  }();                                                                        \
  static int32_t LONEMS_SUMMONED_HANDLER_CONCAT(LoneMSSummonedLook, counter)( \
      [[maybe_unused]] const ::lonems::user::User& user)
#define LONEMS_SUMMONED_LOOK(summoned_skill_id) \
  LONEMS_SUMMONED_LOOK_IMPL(summoned_skill_id, __COUNTER__)

#define LONEMS_SUMMONED_FIRST_SKILL_DELAY_IMPL(summoned_skill_id, delay,  \
                                               counter)                   \
  [[maybe_unused]] static const bool LONEMS_SUMMONED_HANDLER_CONCAT(      \
      kLoneMSSummonedFirstSkillDelayRegistered, counter) = [] {           \
    ::lonems::game::summoned::RegisterSummonedFirstSkillDelay(            \
        ::lonems::game::skill::SkillIdValue(summoned_skill_id), (delay)); \
    return true;                                                          \
  }()
#define LONEMS_SUMMONED_FIRST_SKILL_DELAY(summoned_skill_id, delay) \
  LONEMS_SUMMONED_FIRST_SKILL_DELAY_IMPL(summoned_skill_id, delay, __COUNTER__)

#endif  // LONEMS_GAME_SUMMONED_SUMMONED_HANDLER_H_

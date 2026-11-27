#ifndef LONEMS_GAME_SKILL_SKILL_HANDLER_H_
#define LONEMS_GAME_SKILL_SKILL_HANDLER_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/field/field_state.h"
#include "game/skill/skill_id.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
class Field;
struct AffectedArea;
}  // namespace lonems::game::field

namespace lonems::game::combat {
struct AttackTargetResult;
}  // namespace lonems::game::combat

namespace lonems::game::skill {

// CUserLocal::FindParty 0x1531470 answers this when the caster has no party
inline constexpr uint8_t kNoPartyMemberBits = 0x80;
// FindParty 0x1531470's bitmap with every slot, party slot i is 1 << (5 - i)
inline constexpr uint8_t kAllPartyMemberBits = 0x3F;

// CheckMissByAddEvasionSkill 0x1498630 sends an evaded hit as this damage
inline constexpr int32_t kEvadedHitDamage = -1;

// RideVehicle is a two-state stat with no term, so a mount rides until reset
inline constexpr int32_t kRideVehicleNoExpire = 0;

[[nodiscard]] int32_t JobOf(const user::User& user);
[[nodiscard]] bool IsFacingLeft(const user::User& user);
[[nodiscard]] int32_t LearnedValue(const user::User& user, SkillId skill,
                                   int32_t (wz::SkillLevelData::*value)()
                                       const);
// A learned hyper's x, 0 when it is not learned
[[nodiscard]] int32_t LearnedX(const user::User& user, SkillId skill_id);
[[nodiscard]] wz::SkillLevelData GetLearnedData(const user::User& user,
                                                SkillId id);
// A stat a recast or a reset ends gets the toggle term, never term 0
void HoldUntilToggledOff(stat::TemporaryStatEntry& entry,
                         stat::TemporaryStatClock::time_point now);

inline constexpr size_t kMaxSkillStats = 16;

struct SkillStatLevel {};
inline constexpr SkillStatLevel kSkillStatLevel{};

struct SkillStat {
  enum class Source : uint8_t { kField, kConstant, kLevel };

  constexpr SkillStat(const stat::CharacterTemporaryStat temporary_stat,
                      const wz::SkillField level_field)
      : stat(temporary_stat), source(Source::kField), field(level_field) {}
  constexpr SkillStat(const stat::CharacterTemporaryStat temporary_stat,
                      const int32_t value)
      : stat(temporary_stat), source(Source::kConstant), constant(value) {}
  constexpr SkillStat(const stat::CharacterTemporaryStat temporary_stat,
                      SkillStatLevel)
      : stat(temporary_stat), source(Source::kLevel) {}

  [[nodiscard]] int32_t Value(const wz::SkillLevelData& data,
                              int32_t level) const;

  stat::CharacterTemporaryStat stat;
  Source source;
  wz::SkillField field{};
  int32_t constant = 0;
};

// MakeSkillTemporaryStat per row, zero values included, in one LP 45
void SetSkillStats(user::User& user, const wz::SkillEntry& skill, int32_t level,
                   std::span<const SkillStat> rows);

// DoActiveSkill_StatChange 0x1547090 collects at most this many mobs
inline constexpr size_t kMaxSkillTargetMobs = 15;

struct SkillTargetMobs {
  std::array<uint32_t, kMaxSkillTargetMobs> ids{};
  size_t count = 0;

  [[nodiscard]] std::span<const uint32_t> list() const {
    return std::span(ids).first(count);
  }
};

// DoActiveSkill_SummonMonster 0x1541370: the captured mob and its spot
struct CalledMob {
  int32_t template_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  bool left = false;
};

// DoActiveSkill_FlareBlink 0x153A520: the CFlameWizardHelper point it sends
struct ReserveTeleport {
  field::FieldPoint reserve;
  field::FieldPoint position;
  // CanTraceTeleport 0x89CA10: the client went back to the reserve point
  bool can_trace = false;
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
  // The cast point a HasSkillUsePoint skill sends
  std::optional<field::FieldPoint> point;
  // GetNoBulletConsumeItemID 0x14964A0's star or bullet, 0 when not sent
  int32_t bullet_item_id = 0;
  // 0x15356D0 marks a target the client pulls toward the user
  bool target_pulled = false;
  // Move action bit 0, from 0x15356D0 and the last u8 0x15403DC adds
  bool facing_left = false;
  // Call of the Hunter 30001062's tail
  std::optional<CalledMob> called_mob;
  // CheckPoseSkill cast the stance for a parked attack (the CP 229 pose u32)
  bool pose_auto_cast = false;
  // Flashfire 12101025's tail
  std::optional<ReserveTeleport> reserve_teleport;
  // CPet::Update's cast marker. The user shows no cast of its own for it
  bool cast_by_pet = false;
};

using SkillHandlerFunction = void (*)(user::User& user,
                                      const wz::SkillEntry& skill,
                                      int32_t level,
                                      const SkillUseRequest& request);

// The seconds of cooltime one use starts, 0 for none
using SkillCooltimeFunction = int32_t (*)(const user::User& user,
                                          const wz::SkillEntry& skill,
                                          int32_t level);

// Why a CP 229 must still be refused, before the cost. nullopt to go on
using SkillUseGateFunction = std::optional<std::string_view> (*)(
    const user::User& user, const wz::SkillEntry& skill, int32_t level,
    const SkillUseRequest& request);

// A CP 229 tick of a held IsSkillUseTickSkill. False ends the hold
using SkillTickFunction = bool (*)(user::User& user,
                                   const wz::SkillEntry& skill, int32_t level,
                                   const SkillUseRequest& request);

// An affected area's effect each kAreaTick, on a copy of the area
using AffectedAreaTickFunction =
    void (*)(field::Field& field, const field::AffectedArea& area,
             std::chrono::steady_clock::time_point now);

// An accepted attack in a field holding the area, on a copy of the area
using AffectedAreaAttackFunction = void (*)(
    field::Field& field, const field::AffectedArea& area, user::User& attacker,
    std::span<const combat::AttackTargetResult> hits,
    std::chrono::steady_clock::time_point now);

// Static init only, before FreezeSkillHandlers
void RegisterSkillHandler(int32_t skill_id, SkillHandlerFunction handler);
void RegisterSkillCooltime(int32_t skill_id, SkillCooltimeFunction rule);
// A gate on casting the skill itself
void RegisterSkillUseGate(int32_t skill_id, SkillUseGateFunction gate);
// A gate on casting any skill while the user holds a stat of this reason
void RegisterHeldSkillUseGate(int32_t reason, SkillUseGateFunction gate);
void RegisterSkillTick(int32_t skill_id, SkillTickFunction tick);
void RegisterAffectedAreaTick(int32_t skill_id, AffectedAreaTickFunction tick);
void RegisterAffectedAreaAttack(int32_t skill_id,
                                AffectedAreaAttackFunction attack);
// Sorts every table. False on a duplicate or an id Skill.wz lacks
[[nodiscard]] bool FreezeSkillHandlers();
// nullptr when the skill takes the generic path
[[nodiscard]] SkillHandlerFunction FindSkillHandler(int32_t skill_id);
// nullptr when the Skill.wz cooltime applies
[[nodiscard]] SkillCooltimeFunction FindSkillCooltime(int32_t skill_id);
[[nodiscard]] SkillUseGateFunction FindSkillUseGate(int32_t skill_id);
[[nodiscard]] SkillUseGateFunction FindHeldSkillUseGate(int32_t reason);
// Whether any held gate exists, so a cast skips the walk over its stats
[[nodiscard]] bool HasHeldSkillUseGates();
[[nodiscard]] SkillTickFunction FindSkillTick(int32_t skill_id);
[[nodiscard]] AffectedAreaTickFunction FindAffectedAreaTick(int32_t skill_id);
[[nodiscard]] AffectedAreaAttackFunction FindAffectedAreaAttack(
    int32_t skill_id);
// After an accepted attack's kAttackResolved: each hooked area of the field
void OnAffectedAreaAttack(field::Field& field, user::User& attacker,
                          std::span<const combat::AttackTargetResult> hits,
                          std::chrono::steady_clock::time_point now);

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

// A handler that only sets its rows: LONEMS_SKILL_BUFF(id, {stat, source}...)
#define LONEMS_SKILL_BUFF(skill_id, ...)                                      \
  LONEMS_SKILL_HANDLER(skill_id) {                                            \
    static constexpr auto kSkillStatRows =                                    \
        std::to_array<::lonems::game::skill::SkillStat>({__VA_ARGS__});       \
    static_assert(kSkillStatRows.size() <=                                    \
                  ::lonems::game::skill::kMaxSkillStats);                     \
    ::lonems::game::skill::SetSkillStats(user, skill, level, kSkillStatRows); \
  }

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

#define LONEMS_SKILL_USE_GATE_IMPL(id, register_fn, counter)                   \
  static std::optional<std::string_view> LONEMS_SKILL_HANDLER_CONCAT(          \
      LoneMSSkillUseGate, counter)(                                            \
      const ::lonems::user::User& user, const ::lonems::wz::SkillEntry& skill, \
      int32_t level, const ::lonems::game::skill::SkillUseRequest& request);   \
  [[maybe_unused]] static const bool LONEMS_SKILL_HANDLER_CONCAT(              \
      kLoneMSSkillUseGateRegistered, counter) = [] {                           \
    ::lonems::game::skill::register_fn(                                        \
        ::lonems::game::skill::SkillIdValue(id),                               \
        &LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillUseGate, counter));            \
    return true;                                                               \
  }();                                                                         \
  static std::optional<std::string_view> LONEMS_SKILL_HANDLER_CONCAT(          \
      LoneMSSkillUseGate, counter)(                                            \
      [[maybe_unused]] const ::lonems::user::User& user,                       \
      [[maybe_unused]] const ::lonems::wz::SkillEntry& skill,                  \
      [[maybe_unused]] int32_t level,                                          \
      [[maybe_unused]] const ::lonems::game::skill::SkillUseRequest& request)
#define LONEMS_SKILL_USE_GATE(skill_id) \
  LONEMS_SKILL_USE_GATE_IMPL(skill_id, RegisterSkillUseGate, __COUNTER__)
#define LONEMS_HELD_SKILL_USE_GATE(reason) \
  LONEMS_SKILL_USE_GATE_IMPL(reason, RegisterHeldSkillUseGate, __COUNTER__)

#define LONEMS_SKILL_TICK_IMPL(skill_id, counter)                            \
  static bool LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillTick, counter)(         \
      ::lonems::user::User & user, const ::lonems::wz::SkillEntry& skill,    \
      int32_t level, const ::lonems::game::skill::SkillUseRequest& request); \
  [[maybe_unused]] static const bool LONEMS_SKILL_HANDLER_CONCAT(            \
      kLoneMSSkillTickRegistered, counter) = [] {                            \
    ::lonems::game::skill::RegisterSkillTick(                                \
        ::lonems::game::skill::SkillIdValue(skill_id),                       \
        &LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillTick, counter));             \
    return true;                                                             \
  }();                                                                       \
  static bool LONEMS_SKILL_HANDLER_CONCAT(LoneMSSkillTick, counter)(         \
      [[maybe_unused]] ::lonems::user::User & user,                          \
      [[maybe_unused]] const ::lonems::wz::SkillEntry& skill,                \
      [[maybe_unused]] int32_t level,                                        \
      [[maybe_unused]] const ::lonems::game::skill::SkillUseRequest& request)
#define LONEMS_SKILL_TICK(skill_id) \
  LONEMS_SKILL_TICK_IMPL(skill_id, __COUNTER__)

#define LONEMS_AFFECTED_AREA_TICK_IMPL(skill_id, counter)               \
  static void LONEMS_SKILL_HANDLER_CONCAT(LoneMSAreaTick, counter)(     \
      ::lonems::game::field::Field & field,                             \
      const ::lonems::game::field::AffectedArea& area,                  \
      std::chrono::steady_clock::time_point now);                       \
  [[maybe_unused]] static const bool LONEMS_SKILL_HANDLER_CONCAT(       \
      kLoneMSAreaTickRegistered, counter) = [] {                        \
    ::lonems::game::skill::RegisterAffectedAreaTick(                    \
        ::lonems::game::skill::SkillIdValue(skill_id),                  \
        &LONEMS_SKILL_HANDLER_CONCAT(LoneMSAreaTick, counter));         \
    return true;                                                        \
  }();                                                                  \
  static void LONEMS_SKILL_HANDLER_CONCAT(LoneMSAreaTick, counter)(     \
      [[maybe_unused]] ::lonems::game::field::Field & field,            \
      [[maybe_unused]] const ::lonems::game::field::AffectedArea& area, \
      [[maybe_unused]] std::chrono::steady_clock::time_point now)
#define LONEMS_AFFECTED_AREA_TICK(skill_id) \
  LONEMS_AFFECTED_AREA_TICK_IMPL(skill_id, __COUNTER__)

#define LONEMS_AFFECTED_AREA_ATTACK_IMPL(skill_id, counter)             \
  static void LONEMS_SKILL_HANDLER_CONCAT(LoneMSAreaAttack, counter)(   \
      ::lonems::game::field::Field & field,                             \
      const ::lonems::game::field::AffectedArea& area,                  \
      ::lonems::user::User& attacker,                                   \
      std::span<const ::lonems::game::combat::AttackTargetResult> hits, \
      std::chrono::steady_clock::time_point now);                       \
  [[maybe_unused]] static const bool LONEMS_SKILL_HANDLER_CONCAT(       \
      kLoneMSAreaAttackRegistered, counter) = [] {                      \
    ::lonems::game::skill::RegisterAffectedAreaAttack(                  \
        ::lonems::game::skill::SkillIdValue(skill_id),                  \
        &LONEMS_SKILL_HANDLER_CONCAT(LoneMSAreaAttack, counter));       \
    return true;                                                        \
  }();                                                                  \
  static void LONEMS_SKILL_HANDLER_CONCAT(LoneMSAreaAttack, counter)(   \
      [[maybe_unused]] ::lonems::game::field::Field & field,            \
      [[maybe_unused]] const ::lonems::game::field::AffectedArea& area, \
      [[maybe_unused]] ::lonems::user::User& attacker,                  \
      [[maybe_unused]] std::span<                                       \
          const ::lonems::game::combat::AttackTargetResult>             \
          hits,                                                         \
      [[maybe_unused]] std::chrono::steady_clock::time_point now)
#define LONEMS_AFFECTED_AREA_ATTACK(skill_id) \
  LONEMS_AFFECTED_AREA_ATTACK_IMPL(skill_id, __COUNTER__)

#endif  // LONEMS_GAME_SKILL_SKILL_HANDLER_H_

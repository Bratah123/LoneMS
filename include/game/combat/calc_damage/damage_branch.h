#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_DAMAGE_BRANCH_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_DAMAGE_BRANCH_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/job/job_event.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

// CalcDamage::PDamageForPvM 0xD2F180
inline constexpr uint32_t kPDamageForPvMBegin = 0xD2F180;
inline constexpr uint32_t kPDamageForPvMEnd = 0xD3473E;
// CalcDamage::MDamageForPvM 0xD34740
inline constexpr uint32_t kMDamageForPvMBegin = 0xD34740;
inline constexpr uint32_t kMDamageForPvMEnd = 0xD3787D;

// The points of P/MDamageForPvM where a client branch changes the formula
enum class DamageBranchStep : uint8_t {
  kPCriticalPassive,
  kPCriticalSetup,
  kPLineCount,
  kPBeforeLines,
  kPLineBegin,
  kPBeforeDarkness,
  kPAfterDarkness,
  kPAfterHit,
  kPAfterFixDamage,
  kPBaseDamage,
  kPElement,
  kPBeforeDefense,
  kPSkillDamage,
  kPSkillDamageChain,
  kPSkillDamageBonus,
  kPBeforeCritical,
  kPAfterCritical,
  kPKeyDown,
  kPAfterReincarnation,
  kPBeforeInstantDeath,
  kPDamageRate,
  kPDamageRateBonus,
  kPAfterDamageRate,
  kPCap,
  kPShadowPartner,
  kPAfterPierrot,
  kPAfterSoul,
  kPLineEnd,
  kPFinish,
  kMSetup,
  kMCriticalSetup,
  kMBeforeIceBlock,
  kMAfterIceBlock,
  kMLineBegin,
  kMSkillDamage,
  kMAfterCritical,
  kMDamageRate,
  kMAfterDamageRate,
  kMLineEnd,
  kMFinish,
  kCount,
};

inline constexpr size_t kDamageBranchStepCount =
    std::to_underlying(DamageBranchStep::kCount);

[[nodiscard]] std::string_view DamageBranchStepName(DamageBranchStep step);
[[nodiscard]] constexpr bool IsPDamageStep(const DamageBranchStep step) {
  return step < DamageBranchStep::kMSetup;
}

class DamageBranchSet;

// CalcDamage +256 / +257, kept by the caller across P/MDamageForPvM calls
struct DamageBranchState {
  std::array<bool, 2> assassinate{};
  int32_t cached_skill_id = -1;
  const wz::SkillEntry* cached_skill_entry = nullptr;
  const DamageBranchSet* cached_branches = nullptr;
};

// The locals of one P/MDamageForPvM call that the branches read and write
struct DamageBranchContext {
  DamageBranchContext(const CalcDamageRandoms& randoms,
                      const CalcDamageUser& user, const CalcDamageSkill& skill,
                      const CalcDamageMob& mob, const CalcDamageAttack& attack,
                      CalcDamageLines& out)
      : randoms(randoms),
        user(user),
        skill(skill),
        mob(mob),
        attack(attack),
        out(out) {}

  const CalcDamageRandoms& randoms;
  const CalcDamageUser& user;
  const CalcDamageSkill& skill;
  const CalcDamageMob& mob;
  const CalcDamageAttack& attack;
  CalcDamageLines& out;
  DamageBranchState* state = nullptr;

  int32_t idx = 0;
  int32_t line = 0;
  int32_t lines = 1;
  bool used_slot_again = false;
  int32_t total_acc = 0;
  int32_t total_pad = 0;
  int32_t total_mad = 0;
  int32_t critical_rate = 0;
  int32_t critical_min = 0;
  int32_t critical_max = 0;
  int32_t cap_base = 0;
  int32_t mastery = 0;
  int32_t attack_distance = -1;
  int32_t distance_damage_r = 0;
  double ignore_defense_a10 = 0.0;
  double ignore_defense_a12 = 0.0;
  double defense = 0.0;
  int32_t soul_damage_r = 0;
  double damage = 0.0;
  int32_t skill_damage = 0;
  int32_t damage_rate = 0;
  double cap = 0.0;
  bool critical = false;
  double element_rate = 1.0;
  double element_add = 0.0;
  double element_scale = 0.0;
  double element_reset = 0.0;
  bool ignore_resist = false;
  int32_t shadow_partner_rate = 0;
  // v631 / SkillLevel: get_shadow_parter_skillid 0xD07550 of the job
  const wz::SkillEntry* shadow_partner_entry = nullptr;
  int32_t shadow_partner_level = 0;
  int32_t instant_death_prop = 0;
  bool next_attack_critical = false;
  bool skip_darkness_roll = false;
  bool skip_mastery_roll = false;
  bool skip_defense = false;
  bool skip_skill_damage_chain = false;
  bool apply_level_rate = true;
  bool line_done = false;
  std::array<int32_t, kMaxAttackHits> shadow_damage{};

  [[nodiscard]] uint32_t RandomAt(const int32_t index) const {
    return randoms[static_cast<size_t>(index) % kCalcDamageRandomCount];
  }
  // get_rand on aRandom[idx % 11], then ++idx
  double Roll(const double low, const double high) {
    const double roll = GetRand(RandomAt(idx), low, high);
    ++idx;
    return roll;
  }
  void SkipRandom() { ++idx; }
  // aDamage[line] = value, then the goto that skips the rest of the line
  void EndLine(const int32_t value) {
    out.damage[static_cast<size_t>(line)] = value;
    line_done = true;
  }

  // CSkillInfo::GetSkillLevel 0xCDA730 on the attacker
  [[nodiscard]] LearnedSkill Skill(skill::SkillId id) const;
  // SKILLENTRY::GetLevelData 0xCBE7A0 reads level 1 below 1 or past the data
  [[nodiscard]] static wz::SkillLevelData LevelData(const wz::SkillEntry* entry,
                                                    int32_t level);
  // The entry's data at the learned level, level 1 when it is not learned
  [[nodiscard]] wz::SkillLevelData SkillData(skill::SkillId id) const;
  // The entry's data at a level the client takes from elsewhere (a CTS n)
  [[nodiscard]] static wz::SkillLevelData SkillDataAt(skill::SkillId id,
                                                      int32_t level);
  // SKILLLEVELDATA +2172, which LoadLevelDataByCommon 0xCA8D10 defaults
  [[nodiscard]] static int32_t DamageOver(const wz::SkillEntry* entry,
                                          const wz::SkillLevelData& data);
  [[nodiscard]] int32_t TemporaryValue(stat::CharacterTemporaryStat stat) const;
  [[nodiscard]] int32_t TemporaryReason(
      stat::CharacterTemporaryStat stat) const;
  [[nodiscard]] const CalcDamageMobStatus* MobStatus(
      const mob::MobStatFlag stat) const {
    return mob.FindStatus(stat);
  }
  [[nodiscard]] int32_t MobStatusValue(const mob::MobStatFlag stat) const {
    const CalcDamageMobStatus* status = mob.FindStatus(stat);
    return status != nullptr ? status->value : 0;
  }
  [[nodiscard]] int32_t MobStatusReason(const mob::MobStatFlag stat) const {
    const CalcDamageMobStatus* status = mob.FindStatus(stat);
    return status != nullptr ? status->reason : 0;
  }
  // GetStarForceDamageRate 0x880C70 times nMobMaxHP, the one-hit kill line
  [[nodiscard]] int32_t MobMaxHpDamage() const;
  [[nodiscard]] bool UsedSkillIs(const skill::SkillId id) const {
    return skill.skill_id == skill::SkillIdValue(id);
  }
  [[nodiscard]] bool UsedSkillIsAny(
      std::initializer_list<skill::SkillId> ids) const;
};

using DamageBranchHookFunction = void (*)(DamageBranchContext& context);

struct DamageBranchHook {
  DamageBranchHookFunction function = nullptr;
  // The client instruction the branch starts at, which orders hooks in a step
  uint32_t address = 0;
  std::optional<job::JobScope> job_scope;
  std::optional<stat::CharacterTemporaryStat> required_cts;
};

// The hooks one used skill runs, in client address order per step
class DamageBranchSet {
 public:
  [[nodiscard]] std::span<const DamageBranchHook> hooks(
      const DamageBranchStep step) const {
    const size_t index = std::to_underlying(step);
    return hooks_.subspan(begin_[index], begin_[index + 1] - begin_[index]);
  }
  [[nodiscard]] bool empty(const DamageBranchStep step) const {
    const size_t index = std::to_underlying(step);
    return begin_[index] == begin_[index + 1];
  }

 private:
  friend class DamageBranchTable;

  std::span<const DamageBranchHook> hooks_;
  std::array<uint32_t, kDamageBranchStepCount + 1> begin_{};
};

struct ActiveDamageBranchSlice {
  uint8_t begin = 0;
  uint8_t end = 0;
};

class ActiveDamageBranches {
 public:
  ActiveDamageBranches(const DamageBranchSet& set, int32_t job,
                       const stat::TemporaryStats* temporary);

  void Run(const DamageBranchStep step, DamageBranchContext& context) const {
    const size_t index = std::to_underlying(step);
    RunSlice({.begin = begin_[index], .end = begin_[index + 1]}, context);
  }
  void RunSlice(const ActiveDamageBranchSlice slice,
                DamageBranchContext& context) const {
    for (uint8_t i = slice.begin; i < slice.end; ++i) {
      functions_[i](context);
      if (context.line_done) {
        return;
      }
    }
  }
  [[nodiscard]] ActiveDamageBranchSlice Slice(DamageBranchStep step,
                                              uint32_t first_address,
                                              uint32_t last_address) const;
  void RunRange(const DamageBranchStep step, const uint32_t first_address,
                const uint32_t last_address,
                DamageBranchContext& context) const {
    RunSlice(Slice(step, first_address, last_address), context);
  }

 private:
  static constexpr size_t kMaxActiveHooks = 96;

  std::array<DamageBranchHookFunction, kMaxActiveHooks> functions_{};
  std::array<uint32_t, kMaxActiveHooks> addresses_{};
  std::array<uint8_t, kDamageBranchStepCount + 1> begin_{};
};

// Before FreezeDamageBranchHooks. No skills runs the hook for every attack
void RegisterDamageBranchHook(
    DamageBranchStep step, uint32_t address,
    std::initializer_list<skill::SkillId> skills,
    std::optional<job::JobScope> job_scope, DamageBranchHookFunction function,
    std::optional<stat::CharacterTemporaryStat> required_cts = std::nullopt);
// Builds every set. False on a duplicate, an id Skill.wz lacks or a bad address
[[nodiscard]] bool FreezeDamageBranchHooks();
// The set of the used skill, or of every skill when it has no own hook
[[nodiscard]] const DamageBranchSet& FindDamageBranchSet(int32_t skill_id);

void RunDamageBranchHooks(std::span<const DamageBranchHook> hooks,
                          DamageBranchContext& context);
inline void RunDamageBranches(const DamageBranchSet& set,
                              const DamageBranchStep step,
                              DamageBranchContext& context) {
  if (!set.empty(step)) {
    RunDamageBranchHooks(set.hooks(step), context);
  }
}
void RunDamageBranchHooks(std::span<const DamageBranchHook> hooks,
                          uint32_t first_address, uint32_t last_address,
                          DamageBranchContext& context);
// Only the hooks at [first, last), for a step with generic code between hooks
inline void RunDamageBranches(const DamageBranchSet& set,
                              const DamageBranchStep step,
                              const uint32_t first_address,
                              const uint32_t last_address,
                              DamageBranchContext& context) {
  if (!set.empty(step)) {
    RunDamageBranchHooks(set.hooks(step), first_address, last_address, context);
  }
}

// True when the call takes a client branch the port does not reproduce
using DamageBranchUnportedFunction = bool (*)(const CalcDamageUser& user,
                                              const CalcDamageSkill& skill,
                                              const CalcDamageMob& mob,
                                              const CalcDamageAttack& attack);
void RegisterUnportedDamageBranch(uint32_t address,
                                  std::initializer_list<skill::SkillId> skills,
                                  DamageBranchUnportedFunction function);
// For GetCalcDamageSupport: any unported branch the call would take
[[nodiscard]] bool TakesUnportedDamageBranch(const CalcDamageUser& user,
                                             const CalcDamageSkill& skill,
                                             const CalcDamageMob& mob,
                                             const CalcDamageAttack& attack);

}  // namespace lonems::game::combat

#define LONEMS_DAMAGE_BRANCH_HOOK_CONCAT_INNER(a, b) a##b
#define LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(a, b) \
  LONEMS_DAMAGE_BRANCH_HOOK_CONCAT_INNER(a, b)
#define LONEMS_DAMAGE_BRANCH_HOOK_IMPL(counter, step, address, scope, cts,  \
                                       ...)                                 \
  static void LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(                             \
      LoneMSDamageBranchHook,                                               \
      counter)(::lonems::game::combat::DamageBranchContext & context);      \
  [[maybe_unused]] static const bool LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(      \
      kLoneMSDamageBranchHookRegistered, counter) = [] {                    \
    using ::lonems::game::job::Job;                                         \
    using ::lonems::game::job::JobRace;                                     \
    using ::lonems::game::combat::DamageBranchStep;                         \
    using ::lonems::game::job::JobScope;                                    \
    using ::lonems::game::skill::SkillId;                                   \
    ::lonems::game::combat::RegisterDamageBranchHook(                       \
        step, address, {__VA_ARGS__}, scope,                                \
        &LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(LoneMSDamageBranchHook, counter), \
        cts);                                                               \
    return true;                                                            \
  }();                                                                      \
  static void LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(LoneMSDamageBranchHook,      \
                                               counter)(                    \
      [[maybe_unused]] ::lonems::game::combat::DamageBranchContext & context)
// Runs when the used skill is one of the SkillIds
#define LONEMS_DAMAGE_BRANCH_SKILL(step, address, ...)                     \
  LONEMS_DAMAGE_BRANCH_HOOK_IMPL(__COUNTER__, step, address, std::nullopt, \
                                 std::nullopt, __VA_ARGS__)
// Runs for every attack of a job in the JobScope
#define LONEMS_DAMAGE_BRANCH_JOB(step, address, scope)              \
  LONEMS_DAMAGE_BRANCH_HOOK_IMPL(__COUNTER__, step, address, scope, \
                                 std::nullopt)
// Runs for every attack while the CTS bit is active
#define LONEMS_DAMAGE_BRANCH_CTS(step, address, cts) \
  LONEMS_DAMAGE_BRANCH_HOOK_IMPL(__COUNTER__, step, address, std::nullopt, cts)
// Runs for every attack, for branches keyed by a CTS, a mob status or a passive
#define LONEMS_DAMAGE_BRANCH_ANY(step, address)                            \
  LONEMS_DAMAGE_BRANCH_HOOK_IMPL(__COUNTER__, step, address, std::nullopt, \
                                 std::nullopt)

#define LONEMS_DAMAGE_BRANCH_UNPORTED_IMPL(counter, address, ...)            \
  static bool LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(LoneMSUnportedDamageBranch,   \
                                               counter)(                     \
      const ::lonems::game::combat::CalcDamageUser& user,                    \
      const ::lonems::game::combat::CalcDamageSkill& skill,                  \
      const ::lonems::game::combat::CalcDamageMob& mob,                      \
      const ::lonems::game::combat::CalcDamageAttack& attack);               \
  [[maybe_unused]] static const bool LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(       \
      kLoneMSUnportedDamageBranchRegistered, counter) = [] {                 \
    using ::lonems::game::skill::SkillId;                                    \
    ::lonems::game::combat::RegisterUnportedDamageBranch(                    \
        address, {__VA_ARGS__},                                              \
        &LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(LoneMSUnportedDamageBranch,        \
                                          counter));                         \
    return true;                                                             \
  }();                                                                       \
  static bool LONEMS_DAMAGE_BRANCH_HOOK_CONCAT(LoneMSUnportedDamageBranch,   \
                                               counter)(                     \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageUser& user,   \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageSkill& skill, \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageMob& mob,     \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageAttack& attack)
// A branch not ported yet. The body is true when the call takes it
#define LONEMS_DAMAGE_BRANCH_UNPORTED(address, ...) \
  LONEMS_DAMAGE_BRANCH_UNPORTED_IMPL(__COUNTER__, address, __VA_ARGS__)

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_DAMAGE_BRANCH_H_

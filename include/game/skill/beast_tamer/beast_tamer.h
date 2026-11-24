#ifndef LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_H_
#define LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/job/job.h"
#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::stat {
class TemporaryStats;
}  // namespace lonems::game::stat

namespace lonems::game::skill {

// SecondaryStat::GetBeastMode 0x4096B0, CTS 409 n
enum class BeastTamerMode : uint8_t {
  kNone = 0,
  kBear = 1,
  kSnowLeopard = 2,
  kHawk = 3,
  kCat = 4,
};
inline constexpr size_t kBeastTamerModeCount = 5;

// DecodeForLocal kLocalAfterIndie u32 -> SS+9552, NewFlying's only extra
inline constexpr size_t kFlyDefensiveFormationExtra = 0;

// is_beast_tamer_skill_enabled_in_mode 0x12331D0: each mode's root, kBear on
inline constexpr auto kBeastTamerTreeRoots = std::to_array<job::Job>({
    job::Job::kBeastTamer,
    job::Job::kBeastTamer2,
    job::Job::kBeastTamer3,
    job::Job::kBeastTamer4,
});

// CTS 409 n, kNone without the stat or with an n outside the four modes
[[nodiscard]] BeastTamerMode GetBeastTamerMode(
    const stat::TemporaryStats& temporary);
// SaveFuncKeyMap 0x8BAE50 writes into layout[GetBeastTamerAnimalMode]
[[nodiscard]] std::optional<size_t> GetFuncKeyLayout(const user::User& user);
// get_beast_tamer_mode_from_mode_skill 0x1530510: 110001501-504, else kNone
[[nodiscard]] BeastTamerMode GetBeastTamerModeOfSkill(int32_t skill_id);
// is_beast_tamer_mode_skill 0x4A12E0: Mode Cancel and the four modes
[[nodiscard]] bool IsBeastTamerModeSkill(int32_t skill_id);
// get_beast_tamer_mode_of_skill 0x12530D0: roots 11200-11212, else kNone
[[nodiscard]] BeastTamerMode GetBeastTamerTree(int32_t skill_id);
// is_beast_tamer_skill_enabled_in_mode 0x12331D0, the DoActiveSkill gate
[[nodiscard]] bool IsUsableInMode(BeastTamerMode mode, int32_t skill_id);
// NewFlying with r 112111000, the Hawk's Fly
[[nodiscard]] bool IsBeastTamerFlying(const stat::TemporaryStats& temporary);
// Fly whose NewFlying extra 0 is 112110005, Defensive Formation's flight
[[nodiscard]] bool IsDefensiveFormationFlying(
    const stat::TemporaryStats& temporary);

// The mode skill handlers: LP 46 for the held mode, then LP 45 unless kNone
void SetBeastTamerMode(user::User& user, BeastTamerMode mode);

// After a mode's CTS 409 is set or ends, once its key layout is applied
using BeastModeChangedHook = void (*)(user::User& user, BeastTamerMode old_mode,
                                      BeastTamerMode new_mode);
// Static init only. Every hook runs, in registration order
void RegisterBeastModeChanged(BeastModeChangedHook hook);

}  // namespace lonems::game::skill

#define LONEMS_BEAST_MODE_CHANGED_CONCAT_INNER(a, b) a##b
#define LONEMS_BEAST_MODE_CHANGED_CONCAT(a, b) \
  LONEMS_BEAST_MODE_CHANGED_CONCAT_INNER(a, b)
#define LONEMS_BEAST_MODE_CHANGED_IMPL(counter)                              \
  static void LONEMS_BEAST_MODE_CHANGED_CONCAT(LoneMSBeastModeChanged,       \
                                               counter)(                     \
      ::lonems::user::User & user,                                           \
      ::lonems::game::skill::BeastTamerMode old_mode,                        \
      ::lonems::game::skill::BeastTamerMode new_mode);                       \
  [[maybe_unused]] static const bool LONEMS_BEAST_MODE_CHANGED_CONCAT(       \
      kLoneMSBeastModeChangedRegistered, counter) = [] {                     \
    ::lonems::game::skill::RegisterBeastModeChanged(                         \
        &LONEMS_BEAST_MODE_CHANGED_CONCAT(LoneMSBeastModeChanged, counter)); \
    return true;                                                             \
  }();                                                                       \
  static void LONEMS_BEAST_MODE_CHANGED_CONCAT(LoneMSBeastModeChanged,       \
                                               counter)(                     \
      [[maybe_unused]] ::lonems::user::User & user,                          \
      [[maybe_unused]] ::lonems::game::skill::BeastTamerMode old_mode,       \
      [[maybe_unused]] ::lonems::game::skill::BeastTamerMode new_mode)
#define LONEMS_BEAST_MODE_CHANGED() LONEMS_BEAST_MODE_CHANGED_IMPL(__COUNTER__)

#endif  // LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_H_

#ifndef LONEMS_GAME_SKILL_HEROES_LUMINOUS_LUMINOUS_H_
#define LONEMS_GAME_SKILL_HEROES_LUMINOUS_LUMINOUS_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::skill {

// CUILarkness::SetGauge 0x104B610 reads the Larkness reason
enum class LarknessMode : int32_t {
  kNone = 0,
  kSunfire = 20040216,
  kEclipse = 20040217,
  kEquilibrium = 20040219,
  kEqualize = 20040220,
};

[[nodiscard]] bool IsLarknessEnableJob(int32_t job);
[[nodiscard]] LarknessMode GetLarknessMode(const user::User& user);
[[nodiscard]] bool IsLuminousEquilibrium(const user::User& user);
[[nodiscard]] std::optional<std::string_view> CheckLarknessSwitch(
    const user::User& user, LarknessMode target);
void SwitchLarknessMode(user::User& user, LarknessMode target);
void EnterEquilibrium(user::User& user, LarknessMode next,
                      bool equalize = false);
void CastEqualize(user::User& user);
[[nodiscard]] int32_t LuminousAttackCooltime(const user::User& user,
                                             const wz::SkillEntry& skill,
                                             int32_t level);
void UpdateLifeTidal(user::User& user);
void OnRequestSetBlessOfDarkness(user::User& user,
                                 std::chrono::steady_clock::time_point now);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_HEROES_LUMINOUS_LUMINOUS_H_

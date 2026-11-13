#ifndef LONEMS_GAME_SKILL_RESISTANCE_MECHANIC_MECHANIC_H_
#define LONEMS_GAME_SKILL_RESISTANCE_MECHANIC_MECHANIC_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::skill {

struct SkillUseRequest;

// CAvatar::SetMechanicMode 0x56B8D0: CTS Mechanic r is one of the two modes
inline constexpr SkillId kHumanoidMechMode = SkillId::kMechanicHumanoidMech;
inline constexpr SkillId kTankMechMode = SkillId::kMechanic3TankMech;

// CAvatar::GetMechanicMode 0x4A2120: the Mechanic entry's r, 0 when absent
[[nodiscard]] int32_t GetMechanicMode(const user::User& user);
[[nodiscard]] bool IsTankMechMode(const user::User& user);
// CAvatar::IsRidingMechanic 0x4A1BE0: RideVehicle is the mech
[[nodiscard]] bool IsRidingMechanic(const user::User& user);
// is_mechanic_metalarmor_skill 0xC6B2A0
[[nodiscard]] bool IsMechanicMetalarmorSkill(int32_t skill_id);
// is_mechanic_rocket_skill 0xC6B2C0
[[nodiscard]] bool IsMechanicRocketSkill(int32_t skill_id);
// The attacks and summons the client casts only from the mech
[[nodiscard]] bool IsMechOnlySkill(int32_t skill_id);
// The AP Salvos and SG-88, which need the Tank mode
[[nodiscard]] bool IsTankOnlySkill(int32_t skill_id);
// CChangeSkillIDMan::GetSkillForMechanic 0xC6D3C0 in the Tank mode
[[nodiscard]] int32_t GetSkillForMechanic(int32_t mode, int32_t skill_id);
// Why a Humanoid or Tank cast may not mount or switch, before its cost
[[nodiscard]] std::optional<std::string_view> CheckMechanicModeCast(
    const user::User& user);
// Mounts the mode, or switches to it, in one LP 45
void SetMechanicMode(user::User& user, const wz::SkillEntry& skill,
                     int32_t level);
// Ends the mode entries of both modes and the shared IndieSpeed
void DismountMechanic(user::User& user);
// CUserLocal +0x838: a Rocket Booster cast while no landing is open
[[nodiscard]] bool IsRocketBoosterReady(const user::User& user,
                                        int32_t skill_id);
// Why a Homing Beacon's CP 229 mob list may not launch, before its cost
[[nodiscard]] std::optional<std::string_view> CheckHomingBeaconCast(
    const user::User& user, const wz::SkillEntry& skill, int32_t level,
    const SkillUseRequest& request);
// LP 411 with one rocket per target, Full Spread's x each under BombTime
void LaunchHomingBeacon(user::User& user, const wz::SkillEntry& skill,
                        const SkillUseRequest& request);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_RESISTANCE_MECHANIC_MECHANIC_H_

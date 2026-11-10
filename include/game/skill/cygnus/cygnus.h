#ifndef LONEMS_GAME_SKILL_CYGNUS_CYGNUS_H_
#define LONEMS_GAME_SKILL_CYGNUS_CYGNUS_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::skill {

// OnExplosionAttack 0x14D6B40 reads the last u32 only for 12100029's key
inline constexpr uint32_t kUnreadExplosionKey = 1;

// A Cygnus Knight past the Noblesse: jobs 1100 to 1512
[[nodiscard]] bool IsCygnusKnightJob(int32_t job);

// Teaches the class's Elemental Harmony and Elemental Expert when missing
void GrantNoblesseClassSkills(user::User& user);

// IndieDamR and IndieMaxDamageOver, the party copy kept to Cygnus Knights
void ApplyGloryOfTheGuardians(user::User& user, const wz::SkillEntry& skill,
                              int32_t level);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_CYGNUS_CYGNUS_H_

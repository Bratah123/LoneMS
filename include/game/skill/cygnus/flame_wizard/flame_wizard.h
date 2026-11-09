#ifndef LONEMS_GAME_SKILL_CYGNUS_FLAME_WIZARD_FLAME_WIZARD_H_
#define LONEMS_GAME_SKILL_CYGNUS_FLAME_WIZARD_FLAME_WIZARD_H_

#include <array>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::summoned {
class Summoned;
}  // namespace lonems::game::summoned

namespace lonems::game::skill {

// One Orbital Flame tier: the CP 617 cast, its CP 575 atom and its art
struct FlameOrbTier {
  SkillId cast;
  SkillId atom;
  // Effect.wz forceAtom/17/atom child, which FORCE_ATOM_INFO inc names
  int32_t art;
};
inline constexpr std::array<FlameOrbTier, 4> kFlameOrbTiers = {{
    {.cast = SkillId::kFlameWizardOrbitalFlame1020,
     .atom = SkillId::kFlameWizardOrbitalFlame26,
     .art = 1},
    {.cast = SkillId::kFlameWizard2GreaterOrbitalFlame,
     .atom = SkillId::kUnknownFlameWizard2Skill28,
     .art = 2},
    {.cast = SkillId::kFlameWizard3GrandOrbitalFlame,
     .atom = SkillId::kUnknownFlameWizard3Skill28,
     .art = 3},
    {.cast = SkillId::kFlameWizard4FinalOrbitalFlame6,
     .atom = SkillId::kFlameWizard4FinalOrbitalFlame10,
     .art = 4},
}};

// is_flamewizard_summon_skill 0xD43970, lowest tier first
inline constexpr std::array<SkillId, 4> kElementFlameSkills = {
    SkillId::kFlameWizardFlameElemental,
    SkillId::kFlameWizard2GreaterFlameElemental,
    SkillId::kFlameWizard3GrandFlameElemental,
    SkillId::kFlameWizard4FinalFlameElemental,
};

// The two Fires of Creation picks of CFlameSpirit::OnKey 0x8A0960
inline constexpr std::array<SkillId, 2> kFlameSpiritSkills = {
    SkillId::kFlameWizard4FiresOfCreation13,
    SkillId::kFlameWizard4FiresOfCreation14,
};

// The tier of a cast or atom id, or null
[[nodiscard]] const FlameOrbTier* FindFlameOrbTier(int32_t skill_id);
// get_flame_orb_skillid 0xC14230: the highest learned cast, 0 for none
[[nodiscard]] int32_t GetFlameOrbSkill(const user::User& user);
// get_element_flame_skillid 0x1488360: the highest learned elemental
[[nodiscard]] int32_t GetElementFlameSkill(const user::User& user);
// The user's Fires of Creation spirit, or null
[[nodiscard]] const summoned::Summoned* FindFlameSpirit(const user::User& user);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_CYGNUS_FLAME_WIZARD_FLAME_WIZARD_H_

#ifndef LONEMS_GAME_CONSTANTS_JOB_MERCEDES_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_MERCEDES_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>

#include "game/skill/skill_id.h"

namespace lonems::game::constants {

inline constexpr int32_t kMercedesStartFieldId = 910150000;
inline constexpr int32_t kMagicArrows = 1352000;
inline constexpr std::array kMercedesCreationSkills = {
    skill::SkillId::kMercedesJrElvenHealing,
    skill::SkillId::kMercedesJrUpdraft,
    skill::SkillId::kMercedesJrElvenGrace,
    skill::SkillId::kMercedesJrElvenBlessing,
    skill::SkillId::kUnknownMercedesJrSkill1166,
    skill::SkillId::kUnknownMercedesJrSkill1181,
};
inline constexpr auto kElvenHealingInterval = std::chrono::seconds(4);
inline constexpr auto kLinkCooltimeCut = std::chrono::seconds(1);
inline constexpr std::array kLinkCooltimeCutSkills = {
    skill::SkillId::kMercedes4SpikesRoyale,
    skill::SkillId::kMercedes4WrathOfEnlil,
};
inline constexpr std::array kElementalKnights = {
    skill::SkillId::kMercedes3ElementalKnights1008,
    skill::SkillId::kMercedes3ElementalKnights1009,
    skill::SkillId::kMercedes3ElementalKnights1010,
};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_MERCEDES_CONSTANTS_H_

#ifndef LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_MAGICIAN_H_
#define LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_MAGICIAN_H_

#include <array>
#include <chrono>
#include <cstdint>

#include "game/stat/character_temporary_stat.h"

namespace lonems::game::skill {

// Arcane Aim's text: a stack needs this many hits in a row first
inline constexpr int32_t kArcaneAimHitsBeforeStack = 3;
// Arcane Aim has no time: stacks and the hit chain last this long unfed
inline constexpr std::chrono::seconds kArcaneAimStackTime{5};

// The diseases Elemental Adaptation and Divine Protection call critical
inline constexpr std::array kCriticalMobDiseases = {
    stat::CharacterTemporaryStat::kStun,
    stat::CharacterTemporaryStat::kSeal,
    stat::CharacterTemporaryStat::kDarkness,
    stat::CharacterTemporaryStat::kWeakness,
    stat::CharacterTemporaryStat::kCurse,
    stat::CharacterTemporaryStat::kPoison,
    stat::CharacterTemporaryStat::kAttract,
    stat::CharacterTemporaryStat::kReverseInput,
    stat::CharacterTemporaryStat::kStopMotion,
    stat::CharacterTemporaryStat::kFear,
    stat::CharacterTemporaryStat::kFrozen,
};

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_MAGICIAN_MAGICIAN_H_

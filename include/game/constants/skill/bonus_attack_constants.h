#ifndef LONEMS_GAME_CONSTANTS_SKILL_BONUS_ATTACK_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SKILL_BONUS_ATTACK_CONSTANTS_H_

#include <chrono>
#include <cstddef>

namespace lonems::game::constants {

// TryDoingBonusAttack 0x1513D20 attacks at most 15 of the mobs LP 723 names
inline constexpr size_t kMaxBonusAttackMobs = 15;
// How long after LP 723 its CP 105 / 107 is accepted
inline constexpr std::chrono::milliseconds kBonusAttackTicketWindow{3000};
// LP 723s answered at once, as an automatic and a skill bite can overlap
inline constexpr size_t kMaxBonusAttackTickets = 4;
// How much later each LP 723 mob is hit than the one before it
inline constexpr std::chrono::milliseconds kBonusAttackMobDelay{150};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SKILL_BONUS_ATTACK_CONSTANTS_H_

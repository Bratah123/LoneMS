#ifndef LONEMS_GAME_CONSTANTS_BONUS_ATTACK_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BONUS_ATTACK_CONSTANTS_H_

#include <chrono>
#include <cstddef>

namespace lonems::game::constants {

// The most mobs one LP 723 names, the largest jaguar summon info mobCount
inline constexpr size_t kMaxBonusAttackMobs = 8;
// How long after LP 723 its CP 105 / 107 is accepted
inline constexpr std::chrono::milliseconds kBonusAttackTicketWindow{3000};
// LP 723s answered at once, as an automatic and a skill bite can overlap
inline constexpr size_t kMaxBonusAttackTickets = 4;
// How much later each LP 723 mob is hit than the one before it
inline constexpr std::chrono::milliseconds kBonusAttackMobDelay{150};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_BONUS_ATTACK_CONSTANTS_H_

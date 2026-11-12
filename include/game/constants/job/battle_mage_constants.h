#ifndef LONEMS_GAME_CONSTANTS_JOB_BATTLE_MAGE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_BATTLE_MAGE_CONSTANTS_H_

#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// How often an aura drains MP and reaches or drops party members
inline constexpr std::chrono::milliseconds kBMageAuraSyncInterval{1000};
// Draining Aura's passive heal period, its text says every 4 sec
inline constexpr std::chrono::milliseconds kDrainingAuraRecoveryInterval{4000};
// The most of a holder's max HP one attack heals under Draining Aura
inline constexpr int32_t kDrainingAuraMaxHealR = 10;
// How long the death summon's CP 503 is accepted after LP 759
inline constexpr std::chrono::milliseconds kDeathAssistTicketWindow{3000};
// How long after CP 509 a CP 503 the client sent beside it still counts
inline constexpr std::chrono::milliseconds kDeathAssistDoneGrace{500};
// How long Sweeping Staff's second swing is accepted after the first
inline constexpr std::chrono::milliseconds kSweepingStaffFollowUpWindow{3000};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_BATTLE_MAGE_CONSTANTS_H_

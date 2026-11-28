#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_SQUAD_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_SQUAD_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// CUIUniverseRanking::InitUniverseRanking 0x13B9EF0 allocates 30 rows
inline constexpr size_t kMaxSquadMembers = 30;
inline constexpr int32_t kMinSquadRegisterSeconds = 30;
inline constexpr int32_t kMaxSquadRegisterSeconds = 3600;
inline constexpr std::chrono::seconds kSquadTickInterval{1};
inline constexpr size_t kMaxSquadEventNameLength = 32;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_SQUAD_CONSTANTS_H_

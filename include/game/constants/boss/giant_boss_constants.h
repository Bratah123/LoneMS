#ifndef LONEMS_GAME_CONSTANTS_BOSS_GIANT_BOSS_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_GIANT_BOSS_CONSTANTS_H_

#include <array>
#include <cstdint>

namespace lonems::game::constants {

inline constexpr int32_t kGiantBossMemories = 863010000;
inline constexpr int32_t kGiantBossRoad = 863010100;
inline constexpr int32_t kGiantBossAbdomen = 863010240;
inline constexpr int32_t kGiantBossRightShoulder = 863010330;
inline constexpr int32_t kGiantBossLeftShoulder = 863010430;
inline constexpr int32_t kGiantBossHead = 863010600;
inline constexpr int32_t kGiantBossRewardField = 863010700;
inline constexpr std::array kGiantBossRooms{kGiantBossRoad,
                                            863010200,
                                            863010210,
                                            863010220,
                                            863010230,
                                            kGiantBossAbdomen,
                                            863010300,
                                            863010310,
                                            863010320,
                                            kGiantBossRightShoulder,
                                            863010400,
                                            863010410,
                                            863010420,
                                            kGiantBossLeftShoulder,
                                            863010500,
                                            kGiantBossHead,
                                            kGiantBossRewardField};
inline constexpr uint8_t kGiantBossRightShoulderBit = 1;
inline constexpr uint8_t kGiantBossLeftShoulderBit = 2;
inline constexpr uint8_t kGiantBossAbdomenBit = 4;
inline constexpr uint8_t kGiantBossExchangeSummonLevel = 88;
// Map.wz info/fieldType of every Gollux room, the client's CField_GiantBoss
inline constexpr int32_t kGiantBossFieldType = 55;
// The guardian whose dialogue confirms leaving the fight
inline constexpr int32_t kGiantBossExitNpc = 9390126;

}  // namespace lonems::game::constants

#endif

#ifndef LONEMS_GAME_MOB_BEHAVIOR_PINK_BEAN_H_
#define LONEMS_GAME_MOB_BEHAVIOR_PINK_BEAN_H_

#include <array>
#include <cstdint>

namespace lonems::game::mob {

inline constexpr int32_t kPinkBeanSpawner = 8820008;
inline constexpr int32_t kPinkBeanStageSpawner = 8820009;
inline constexpr int32_t kPinkBeanCore = 8820000;
inline constexpr int32_t kPinkBean = 8820001;
inline constexpr std::array<int32_t, 5> kPinkBeanStages{
    8820010, 8820011, 8820012, 8820013, 8820014};
inline constexpr int32_t kPinkBeanLastStage = 8820014;
inline constexpr std::array<int32_t, 9> kPinkBeanGuardians{
    8820002, 8820003, 8820004, 8820005, 8820006,
    8820015, 8820016, 8820017, 8820018};
inline constexpr std::array<int32_t, 15> kPinkBeanCoreGuards{
    kPinkBeanStageSpawner, 8820010, 8820011, 8820012, 8820013, 8820014,
    8820002, 8820003, 8820004, 8820005, 8820006, 8820015, 8820016, 8820017,
    8820018};

}

#endif

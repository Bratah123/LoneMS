#ifndef LONEMS_GAME_CHARACTER_JOB_H_
#define LONEMS_GAME_CHARACTER_JOB_H_

#include <cstdint>

namespace lonems::game::character {

[[nodiscard]] bool IsExtendSpJob(int32_t job);
[[nodiscard]] bool IsZeroJob(int32_t job);
[[nodiscard]] bool IsDemonJob(int32_t job);
[[nodiscard]] bool IsXenonJob(int32_t job);
[[nodiscard]] bool IsBeastTamerJob(int32_t job);
[[nodiscard]] bool IsMercedesJob(int32_t job);
[[nodiscard]] bool HasDefFaceAcc(int32_t job);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_JOB_H_

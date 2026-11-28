#ifndef LONEMS_GAME_MOB_PIERROT_H_
#define LONEMS_GAME_MOB_PIERROT_H_

#include <algorithm>
#include <array>
#include <cstdint>

namespace lonems::game::mob {

inline constexpr std::array<int32_t, 4> kPierrotMobs = {8900001, 8900002,
                                                        8900101, 8900102};
inline constexpr std::array<int32_t, 2> kPierrotDebuff190Mobs = {8900002,
                                                                 8900102};
inline constexpr std::array<int32_t, 2> kPierrotDebuff189Mobs = {8900001,
                                                                 8900101};
inline constexpr int32_t kPierrotDebuff190 = 190;
inline constexpr int32_t kPierrotDebuff189 = 189;
inline constexpr int32_t kPierrotReasonMask = 0xFFFF;

[[nodiscard]] inline bool IsPierrotMob(const int32_t template_id) {
  return std::ranges::contains(kPierrotMobs, template_id);
}

[[nodiscard]] inline bool IsMatchPierrotDebuff(const int32_t template_id,
                                               const int32_t reason) {
  return (std::ranges::contains(kPierrotDebuff190Mobs, template_id) &&
          reason == kPierrotDebuff190) ||
         (std::ranges::contains(kPierrotDebuff189Mobs, template_id) &&
          reason == kPierrotDebuff189);
}

}  // namespace lonems::game::mob

#endif

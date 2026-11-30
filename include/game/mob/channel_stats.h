#ifndef LONEMS_GAME_MOB_CHANNEL_STATS_H_
#define LONEMS_GAME_MOB_CHANNEL_STATS_H_

#include <cstdint>

namespace lonems::wz {
class MobTemplate;
}  // namespace lonems::wz

namespace lonems::game::mob {

struct MobSpawnStats {
  const wz::MobTemplate* forced_stat = nullptr;
  int32_t maple_points = 0;
};

void InitMobChannelStats();

// A class tutorial or job line field: a buffed channel keeps its mobs stock
[[nodiscard]] bool IsJobLineField(int32_t field_id);

[[nodiscard]] MobSpawnStats GetMobSpawnStats(int32_t field_id,
                                             int32_t mob_template_id,
                                             bool buffed);

[[nodiscard]] int32_t MobMaplePoints(const wz::MobTemplate& mob);

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_CHANNEL_STATS_H_

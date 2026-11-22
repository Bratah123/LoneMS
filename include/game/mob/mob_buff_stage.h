#ifndef LONEMS_GAME_MOB_MOB_BUFF_STAGE_H_
#define LONEMS_GAME_MOB_MOB_BUFF_STAGE_H_

#include <array>
#include <cstddef>
#include <cstdint>

#include "wz/mob_info.h"

namespace lonems::game::mob {

inline constexpr size_t kMobBuffStageStatCount = 4;

using MobBuffStageStats = std::array<int32_t, kMobBuffStageStatCount>;

struct MobBuffStageView {
  int32_t stage = 0;
  MobBuffStageStats stats{};
  bool has_stats = false;

  friend bool operator==(const MobBuffStageView&,
                         const MobBuffStageView&) = default;
};

class MobBuffStageState {
 public:
  [[nodiscard]] int32_t kills() const { return kills_; }
  void AddKill();
  [[nodiscard]] const MobBuffStageView& shown() const { return shown_; }
  void set_shown(const MobBuffStageView& shown) { shown_ = shown; }

 private:
  int32_t kills_ = 0;
  MobBuffStageView shown_;
};

[[nodiscard]] bool HasKillBuffStages(const wz::MobTemplate& mob_template);
[[nodiscard]] bool HasHpBandBuffStages(const wz::MobTemplate& mob_template);
[[nodiscard]] MobBuffStageView ComputeMobBuffStage(
    const wz::MobTemplate& mob_template, int32_t kills, uint8_t hp_percent);

}  // namespace lonems::game::mob

#endif

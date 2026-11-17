#include "game/mob/mob_buff_stage.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

#include "game/mob/mob_skill.h"
#include "util/numeric.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

[[nodiscard]] int32_t BuffStageAttackAdd(const int32_t base,
                                         const int32_t absolute,
                                         const int32_t rate) {
  return util::ClampToInt32(int64_t{absolute} +
                            (int64_t{base} * rate / util::kPercent));
}

[[nodiscard]] MobBuffStageStats BuffStageRowStats(
    const wz::MobTemplate& mob_template, const wz::MobBuffStage& row) {
  MobBuffStageStats stats{};
  stats[kAddBuffStatPadExtra] = BuffStageAttackAdd(
      mob_template.pa_damage(), row.pa_damage, row.pad_rate);
  stats[kAddBuffStatMadExtra] = BuffStageAttackAdd(
      mob_template.ma_damage(), row.ma_damage, row.mad_rate);
  stats[kAddBuffStatPdrExtra] = row.pd_rate;
  stats[kAddBuffStatMdrExtra] = row.md_rate;
  return stats;
}

void TakeLargerBuffStageStats(MobBuffStageStats& into,
                              const MobBuffStageStats& row) {
  for (size_t index = 0; index < into.size(); ++index) {
    into[index] = std::max(into[index], row[index]);
  }
}

}

void MobBuffStageState::AddKill() {
  if (kills_ < std::numeric_limits<int32_t>::max()) {
    ++kills_;
  }
}

bool HasKillBuffStages(const wz::MobTemplate& mob_template) {
  return std::ranges::any_of(
      mob_template.buff_stages(),
      [](const wz::MobBuffStage& row) { return row.con_kill_count > 0; });
}

bool HasHpBandBuffStages(const wz::MobTemplate& mob_template) {
  return std::ranges::any_of(mob_template.buff_stages(),
                             &wz::MobBuffStage::hp_band);
}

MobBuffStageView ComputeMobBuffStage(const wz::MobTemplate& mob_template,
                                     const int32_t kills,
                                     const uint8_t hp_percent) {
  MobBuffStageView view;
  const wz::MobBuffStage* reached = nullptr;
  for (const wz::MobBuffStage& row : mob_template.buff_stages()) {
    if (row.con_kill_count <= 0 || row.con_kill_count > kills) {
      continue;
    }
    ++view.stage;
    if (reached == nullptr || row.con_kill_count > reached->con_kill_count) {
      reached = &row;
    }
  }
  if (reached != nullptr) {
    TakeLargerBuffStageStats(view.stats,
                             BuffStageRowStats(mob_template, *reached));
    view.has_stats = true;
  }
  for (const wz::MobBuffStage& row : mob_template.buff_stages()) {
    if (row.hp_band && std::cmp_greater_equal(hp_percent, row.con_hp_min) &&
        std::cmp_less_equal(hp_percent, row.con_hp_max)) {
      TakeLargerBuffStageStats(view.stats,
                               BuffStageRowStats(mob_template, row));
      view.has_stats = true;
    }
  }
  return view;
}

}

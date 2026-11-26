#include <cstdint>

#include "game/profession/gather.h"
#include "game/reward/reward.h"
#include "util/rng.h"
#include "wz/making_skill_recipe_info.h"

namespace lonems::game::profession {

void RollGatherDrops(const reward::RewardInfo& rewards,
                     const int32_t reactor_template_id,
                     const int32_t gather_drop_r,
                     const wz::GatheringToolItem* tool, util::Rng& rng,
                     reward::RewardRollList& out) {
  const reward::ReactorRollBoost boost{
      .drop_rate_percent = gather_drop_r,
      .extra_count = tool != nullptr ? tool->inc_num : 0,
      .extra_count_prob = tool != nullptr ? tool->inc_num_prob : 0};
  reward::RollReactor(rewards, reactor_template_id, boost, rng, out);
}

}  // namespace lonems::game::profession

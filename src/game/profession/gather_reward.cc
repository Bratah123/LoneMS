#include <algorithm>
#include <cstdint>

#include "game/constants/item/reward_constants.h"
#include "game/item/item.h"
#include "game/profession/gather.h"
#include "game/reward/reward.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/item_info.h"
#include "wz/making_skill_recipe_info.h"

namespace lonems::game::profession {

void RollGatherDrops(const reward::RewardInfo& rewards,
                     const int32_t reactor_template_id,
                     const int32_t gather_drop_r,
                     const wz::GatheringToolItem* tool, util::Rng& rng,
                     reward::RewardRollList& out) {
  const reward::ReactorReward* table = rewards.GetReactor(reactor_template_id);
  if (table == nullptr) {
    return;
  }
  const int64_t factor = util::kPercent + std::max(gather_drop_r, 0);
  for (const reward::RewardEntry& entry : rewards.entries(*table)) {
    if (out.size == out.rolls.size()) {
      return;
    }
    const int64_t prob =
        std::min<int64_t>(constants::kRewardProbMax,
                          int64_t{entry.prob} * factor / util::kPercent);
    if (rng.NextInt(0, constants::kRewardProbMax - 1) >= prob) {
      continue;
    }
    int32_t count = rng.NextInt(entry.min, entry.max);
    if (tool != nullptr && tool->inc_num > 0 &&
        rng.NextInt(0, util::kPercent32 - 1) < tool->inc_num_prob) {
      count += tool->inc_num;
    }
    if (const wz::ItemTemplate* item =
            wz::ItemInfo::Get().GetItem(entry.item_id)) {
      count = std::min(count, item::GetSlotMax(*item));
    }
    out.rolls[out.size++] = reward::RewardRoll{.item_id = entry.item_id,
                                               .count = count,
                                               .meso = 0,
                                               .quest_id = 0,
                                               .period_minutes = 0};
  }
}

}  // namespace lonems::game::profession

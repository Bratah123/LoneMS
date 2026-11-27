#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/constants/item/reward_constants.h"
#include "game/profession/gather.h"
#include "game/quest/quest_demand.h"
#include "game/reward/reward.h"
#include "util/rng.h"
#include "wz/making_skill_recipe_info.h"

namespace lonems::game::profession {

void RollGatherDrops(const reward::RewardInfo& rewards,
                     const int32_t reactor_template_id,
                     const int32_t gather_drop_r,
                     const wz::GatheringToolItem* tool,
                     const character::CharacterData& gatherer, util::Rng& rng,
                     reward::RewardRollList& out) {
  const reward::ReactorReward* table = rewards.GetReactor(reactor_template_id);
  if (table == nullptr) {
    return;
  }
  std::array<uint16_t, constants::kMaxRewardsPerKill> quests{};
  size_t quest_count = 0;
  for (const reward::RewardEntry& entry : rewards.entries(*table)) {
    const std::span<const uint16_t> found =
        std::span(quests).first(quest_count);
    if (entry.quest_id != 0 && quest_count < quests.size() &&
        !std::ranges::contains(found, entry.quest_id) &&
        quest::GetQuestState(gatherer, entry.quest_id) ==
            quest::QuestState::kPerform) {
      quests[quest_count++] = entry.quest_id;
    }
  }
  const reward::ReactorRollBoost boost{
      .drop_rate_percent = gather_drop_r,
      .extra_count = tool != nullptr ? tool->inc_num : 0,
      .extra_count_prob = tool != nullptr ? tool->inc_num_prob : 0};
  reward::RollReactor(rewards, reactor_template_id, boost,
                      std::span(quests).first(quest_count), rng, out);
}

}  // namespace lonems::game::profession

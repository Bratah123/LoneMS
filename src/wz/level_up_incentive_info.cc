#include "wz/level_up_incentive_info.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>

#include "wz/game_data.h"
#include "wz/wz_loader.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// Step 2 gift 31 holds a null count node, read as one item
constexpr int32_t kLevelUpIncentiveDefaultCount = 1;

std::optional<int32_t> ParseIncentiveIndex(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size() || value < 0) {
    return std::nullopt;
  }
  return value;
}

}  // namespace

LevelUpIncentiveInfo LevelUpIncentiveInfo::Load(const WzPackage& etc_wz) {
  LevelUpIncentiveInfo info;
  const WzProperty image = etc_wz.root()["LevelUpIncentiveBT.img"];
  for (const WzProperty job : image["info"]["TargetJob"]) {
    if (const std::optional<int32_t> id = ParseIncentiveIndex(job.name())) {
      info.target_jobs_.push_back(*id);
    }
  }
  std::ranges::sort(info.target_jobs_);
  for (const WzProperty step : image["step"]) {
    const std::optional<int32_t> step_id = ParseIncentiveIndex(step.name());
    if (!step_id) {
      continue;
    }
    const WzProperty step_info = step["info"];
    LevelUpIncentiveStep entry{
        .step = *step_id,
        .min_level = step_info.GetInt("minLevel", 0),
        .max_level = step_info.GetInt("maxLevel", 0),
        .total_prob = 0,
        .first_gift = static_cast<uint32_t>(info.gifts_.size()),
        .gift_count = 0};
    for (const WzProperty gift : step) {
      if (!ParseIncentiveIndex(gift.name())) {
        continue;
      }
      const LevelUpIncentiveGift parsed{
          .item_id = gift.GetInt("itemID", 0),
          .count = gift.GetInt("count", kLevelUpIncentiveDefaultCount),
          .prob = gift.GetInt("prob", 0),
          .period = gift.GetInt("period", 0)};
      if (parsed.item_id <= 0 || parsed.count <= 0 || parsed.prob <= 0) {
        continue;
      }
      info.gifts_.push_back(parsed);
      entry.total_prob += parsed.prob;
      ++entry.gift_count;
    }
    if (entry.gift_count > 0 && entry.min_level > 0 &&
        entry.min_level <= entry.max_level) {
      info.steps_.push_back(entry);
    }
  }
  std::ranges::sort(info.steps_, {}, &LevelUpIncentiveStep::step);
  info.gifts_.shrink_to_fit();
  return info;
}

const LevelUpIncentiveInfo& LevelUpIncentiveInfo::Get() {
  return GameData::Get().level_up_incentive_info();
}

const LevelUpIncentiveStep* LevelUpIncentiveInfo::GetStep(
    const int32_t step) const {
  return FindSorted(steps_, step, &LevelUpIncentiveStep::step);
}

const LevelUpIncentiveStep* LevelUpIncentiveInfo::GetStepOfLevel(
    const int32_t level) const {
  const auto found =
      std::ranges::find_if(steps_, [&](const LevelUpIncentiveStep& step) {
        return level >= step.min_level && level <= step.max_level;
      });
  return found != steps_.end() ? &*found : nullptr;
}

std::span<const LevelUpIncentiveGift> LevelUpIncentiveInfo::GetGifts(
    const LevelUpIncentiveStep& step) const {
  return std::span(gifts_).subspan(step.first_gift, step.gift_count);
}

bool LevelUpIncentiveInfo::IsTargetJob(const int32_t job) const {
  return std::ranges::binary_search(target_jobs_, job);
}

}  // namespace lonems::wz

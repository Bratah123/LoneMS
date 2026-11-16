#ifndef LONEMS_WZ_LEVEL_UP_INCENTIVE_INFO_H_
#define LONEMS_WZ_LEVEL_UP_INCENTIVE_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

// Etc/LevelUpIncentiveBT.img step/<n>/<i>: one weighted gift of a pool
struct LevelUpIncentiveGift {
  int32_t item_id = 0;
  int32_t count = 0;
  int32_t prob = 0;
  // Minutes the gift lasts, 0 when it never expires
  int32_t period = 0;
};

// step/<n>: the levels that earn its coin and its gift pool
struct LevelUpIncentiveStep {
  int32_t step = 0;
  int32_t min_level = 0;
  int32_t max_level = 0;
  int32_t total_prob = 0;
  uint32_t first_gift = 0;
  uint32_t gift_count = 0;
};

// The Beast Tamer Guardian's Blessings table, built once at startup
class LevelUpIncentiveInfo {
 public:
  [[nodiscard]] static LevelUpIncentiveInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const LevelUpIncentiveInfo& Get();

  [[nodiscard]] const LevelUpIncentiveStep* GetStep(int32_t step) const;
  // The step whose [minLevel, maxLevel] holds the level
  [[nodiscard]] const LevelUpIncentiveStep* GetStepOfLevel(int32_t level) const;
  [[nodiscard]] std::span<const LevelUpIncentiveGift> GetGifts(
      const LevelUpIncentiveStep& step) const;
  // info/TargetJob, the jobs whose window the client opens
  [[nodiscard]] bool IsTargetJob(int32_t job) const;

  [[nodiscard]] std::span<const LevelUpIncentiveStep> steps() const {
    return steps_;
  }
  [[nodiscard]] size_t gift_count() const { return gifts_.size(); }

 private:
  std::vector<LevelUpIncentiveGift> gifts_;
  std::vector<LevelUpIncentiveStep> steps_;
  std::vector<int32_t> target_jobs_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_LEVEL_UP_INCENTIVE_INFO_H_

#ifndef LONEMS_GAME_REWARD_REWARD_H_
#define LONEMS_GAME_REWARD_REWARD_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "game/constants/reward_constants.h"
#include "util/rng.h"
#include "wz/mob_info.h"

namespace lonems::game::reward {

// One item a mob may drop. prob is in millionths
struct RewardEntry {
  int32_t item_id = 0;
  int32_t min = 1;
  int32_t max = 1;
  int32_t prob = 0;
  // Only killers with this quest in progress roll it and see it, 0 = anyone
  uint16_t quest_id = 0;
  // Minutes of life from pickup, 0 = no expiry
  int32_t period_minutes = 0;
};

struct MesoReward {
  int32_t min = 0;
  int32_t max = 0;
  int32_t prob = 0;
};

struct MobReward {
  int32_t mob_id = 0;
  // Overrides the meso rule when set
  std::optional<MesoReward> meso;
  uint32_t first_entry = 0;
  uint32_t entry_count = 0;
};

// A drop from every mob whose level is in [min_level, max_level]
struct GlobalReward {
  RewardEntry entry;
  int32_t min_level = 0;
  int32_t max_level = 0;
};

// Every reward table, sorted by mob id. Immutable once built
class RewardInfo {
 public:
  RewardInfo() = default;
  RewardInfo(std::vector<MobReward> mobs, std::vector<RewardEntry> entries,
             std::vector<GlobalReward> globals);

  [[nodiscard]] const MobReward* GetMob(int32_t mob_id) const;
  [[nodiscard]] std::span<const RewardEntry> entries(
      const MobReward& mob) const {
    return std::span(entries_).subspan(mob.first_entry, mob.entry_count);
  }
  [[nodiscard]] std::span<const MobReward> mobs() const { return mobs_; }
  [[nodiscard]] std::span<const GlobalReward> globals() const {
    return globals_;
  }
  [[nodiscard]] size_t entry_count() const { return entries_.size(); }

 private:
  std::vector<MobReward> mobs_;
  std::vector<RewardEntry> entries_;
  std::vector<GlobalReward> globals_;
};

struct RewardRates {
  int32_t drop_rate = 1;
  int32_t meso_rate = 1;
};

// One rolled drop. meso is set for a meso drop, item_id otherwise
struct RewardRoll {
  int32_t item_id = 0;
  int32_t count = 0;
  int32_t meso = 0;
  uint16_t quest_id = 0;
  int32_t period_minutes = 0;
};

// What one kill drops, in table order, meso first
struct RewardRollList {
  std::array<RewardRoll, constants::kMaxRewardsPerKill> rolls{};
  size_t size = 0;

  [[nodiscard]] std::span<const RewardRoll> view() const {
    return std::span(rolls).first(size);
  }
};

// The server meso rule for a mob without a meso entry
[[nodiscard]] std::optional<MesoReward> GetMesoRule(const wz::MobTemplate& mob);

// Pure. A quest entry rolls only when active_quests holds its quest
void Roll(const RewardInfo& info, const wz::MobTemplate& mob,
          const RewardRates& rates, std::span<const uint16_t> active_quests,
          util::Rng& rng, RewardRollList& out);

struct RewardLoadError {
  std::string path;
  int32_t line = 0;
  std::string key;
  std::string message;

  [[nodiscard]] std::string ToString() const;
};

struct RewardLoadResult {
  std::shared_ptr<const RewardInfo> info = std::make_shared<const RewardInfo>();
  std::vector<RewardLoadError> errors;
  std::vector<std::string> warnings;
};

// data/reward under LONEMS_DATA_DIR, or LONEMS_REWARD_DIR
[[nodiscard]] std::filesystem::path RewardRootFromEnvironment();

// Reads <root>/global.toml and <root>/mob/*.toml. Errors leave info empty
[[nodiscard]] RewardLoadResult LoadRewardInfo(
    const std::filesystem::path& root);

}  // namespace lonems::game::reward

#endif  // LONEMS_GAME_REWARD_REWARD_H_

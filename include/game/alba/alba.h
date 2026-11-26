#ifndef LONEMS_GAME_ALBA_ALBA_H_
#define LONEMS_GAME_ALBA_ALBA_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/character/alba_constants.h"
#include "net/packet.h"
#include "util/load_error.h"
#include "util/rng.h"

namespace lonems::game::alba {

// AlbaSlot::Init 0xDBDF00 switch on nAlbaActivityID
enum class AlbaActivity : uint8_t {
  kNone = 0,
  kRelax = 1,
  kGatherHerb = 2,
  kGatherMine = 3,
  kConsumeShop = 4,
  kEquipShop = 5,
};

[[nodiscard]] constexpr bool IsValidAlbaActivity(const uint8_t activity_id) {
  return activity_id >= std::to_underlying(AlbaActivity::kRelax) &&
         activity_id <= std::to_underlying(AlbaActivity::kEquipShop);
}

[[nodiscard]] std::string_view AlbaActivityName(uint8_t activity_id);

enum class AlbaPhase : uint8_t {
  kIdle,
  kWorking,
  kCompleted,
};

[[nodiscard]] std::string_view AlbaPhaseName(AlbaPhase phase);

enum class AlbaClaimResult : uint8_t {
  kClaimed,
  kNone,
  kFull,
};

[[nodiscard]] std::string_view AlbaClaimResultName(AlbaClaimResult result);

struct AlbaState {
  uint8_t activity_id = 0;
  int64_t start_time = 0;
  int32_t duration = 0;
  bool special_reward = false;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);

  friend bool operator==(const AlbaState&, const AlbaState&) = default;
};

[[nodiscard]] constexpr AlbaPhase GetAlbaPhase(const AlbaState& state) {
  if (!IsValidAlbaActivity(state.activity_id)) {
    return AlbaPhase::kIdle;
  }
  return state.duration > 0 ? AlbaPhase::kCompleted : AlbaPhase::kWorking;
}

[[nodiscard]] constexpr int32_t AlbaWorkedHours(const int64_t start_time,
                                                const int64_t now) {
  if (start_time <= 0 || now <= start_time) {
    return 0;
  }
  const int64_t elapsed = (now - start_time) / constants::kAlbaHourMillis;
  return static_cast<int32_t>(
      std::clamp<int64_t>(elapsed, 0, constants::kAlbaMaxHours));
}

struct AlbaGeneralReward {
  int32_t hours = 0;
  int32_t min_profession_level = 0;
  int32_t max_profession_level = 0;
  int32_t item_id = 0;
  int32_t count = 0;
  int32_t count_per_hour = 0;
};

struct AlbaSpecialReward {
  int32_t hours = 0;
  int32_t item_id = 0;
  int32_t count = 1;
  int32_t weight = 1;
};

struct AlbaActivityRewards {
  uint8_t activity_id = 0;
  std::array<int32_t, static_cast<size_t>(constants::kAlbaMaxHours)>
      special_chance{};
  std::vector<AlbaGeneralReward> general;
  std::vector<AlbaSpecialReward> special;
  std::vector<int32_t> special_equips;
};

struct AlbaRewardItem {
  int32_t item_id = 0;
  int32_t count = 0;
};

struct AlbaRewardRoll {
  std::array<AlbaRewardItem, 2> items{};
  size_t size = 0;

  [[nodiscard]] std::span<const AlbaRewardItem> view() const {
    return std::span(items).first(size);
  }
};

class AlbaRewardTable {
 public:
  AlbaRewardTable() = default;
  explicit AlbaRewardTable(
      std::array<AlbaActivityRewards, constants::kAlbaActivityCount>
          activities);

  [[nodiscard]] const AlbaActivityRewards* GetActivity(
      uint8_t activity_id) const;
  [[nodiscard]] int32_t SpecialChance(uint8_t activity_id, int32_t hours) const;
  [[nodiscard]] bool loaded() const { return loaded_; }
  [[nodiscard]] size_t special_equip_count() const;

 private:
  std::array<AlbaActivityRewards, constants::kAlbaActivityCount> activities_{};
  bool loaded_ = false;
};

[[nodiscard]] bool RollAlbaSpecialReward(const AlbaRewardTable& table,
                                         uint8_t activity_id, int32_t hours,
                                         int32_t special_roll);

[[nodiscard]] util::Rng MakeAlbaRewardRng(uint32_t character_id,
                                          const AlbaState& state);

[[nodiscard]] AlbaRewardRoll RollAlbaReward(const AlbaRewardTable& table,
                                            const AlbaState& state,
                                            int32_t herbalism_level,
                                            int32_t mining_level,
                                            util::Rng& rng);

using AlbaRewardLoadError = util::LoadError;

struct AlbaRewardLoadResult {
  std::shared_ptr<const AlbaRewardTable> info =
      std::make_shared<const AlbaRewardTable>();
  std::vector<AlbaRewardLoadError> errors;
  std::vector<std::string> warnings;
};

[[nodiscard]] std::filesystem::path AlbaRewardPathFromEnvironment();
[[nodiscard]] AlbaRewardLoadResult LoadAlbaRewardTable(
    const std::filesystem::path& path);

}  // namespace lonems::game::alba

#endif  // LONEMS_GAME_ALBA_ALBA_H_

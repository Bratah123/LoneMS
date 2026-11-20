#ifndef LONEMS_GAME_FIELD_VOYAGE_VOYAGE_DATA_H_
#define LONEMS_GAME_FIELD_VOYAGE_VOYAGE_DATA_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "wz/mob_info.h"

namespace lonems::game::field {

// A mob falls from here to the first foothold below, whose layer draws it
struct VoyageSpawnPoint {
  int32_t x = 0;
  int32_t y = 0;
};

struct VoyageMobGroup {
  int32_t template_id = 0;
  int32_t count = 0;
  // The reef runners' max HP. Null: the WZ or changeable mob stats
  std::shared_ptr<const wz::MobTemplate> hp_override;
  // Null: a random spot of the deck spawn area
  std::optional<VoyageSpawnPoint> spawn_point;
};

struct VoyageWave {
  std::vector<VoyageMobGroup> groups;
  std::chrono::milliseconds limit{};
  // Stops the ship (LP 1017/7 kind 1) while a reef runner or a boss is out
  bool halt = false;
  // Spawns its groups again every stream interval and never ends early
  bool stream = false;
  int32_t mob_count = 0;
};

struct VoyageRouteData {
  uint8_t destination = 0;
  // Merchant Union only
  int32_t freight = 0;
  // A repeated wave is one entry per run of it
  std::vector<VoyageWave> waves;
  std::chrono::milliseconds nominal{};
  std::chrono::milliseconds sail_gap{};
  // The gap after the last wave, which also takes the split's remainder
  std::chrono::milliseconds last_sail_gap{};
};

struct VoyageSpawnArea {
  int32_t left = 0;
  int32_t right = 0;
  int32_t top = 0;
};

struct VoyageLoadResult {
  size_t route_count = 0;
  std::vector<std::string> errors;
};

// Server-only content of data/commerce/voyages.toml, checked against WZ
class VoyageData {
 public:
  // Replaces the loaded data only when the file has no error
  [[nodiscard]] static VoyageLoadResult Load(const std::filesystem::path& path);
  // Loads the file on first use. Null when it failed to load
  [[nodiscard]] static const VoyageData* Get();

  [[nodiscard]] const VoyageRouteData* FindSolo(uint8_t destination) const;
  [[nodiscard]] std::span<const VoyageRouteData> merchant_union_routes() const {
    return merchant_union_;
  }
  [[nodiscard]] const VoyageSpawnArea& spawn_area() const {
    return spawn_area_;
  }
  [[nodiscard]] std::chrono::milliseconds stream_interval() const {
    return stream_interval_;
  }
  [[nodiscard]] size_t max_live_mobs() const { return max_live_mobs_; }

 private:
  std::vector<VoyageRouteData> solo_;
  std::vector<VoyageRouteData> merchant_union_;
  VoyageSpawnArea spawn_area_;
  std::chrono::milliseconds stream_interval_{};
  size_t max_live_mobs_ = 0;
};

[[nodiscard]] std::filesystem::path VoyageDataPathFromEnvironment();

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_VOYAGE_VOYAGE_DATA_H_

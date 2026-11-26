#ifndef LONEMS_GAME_FIELD_ENCOUNTER_FALLING_CATCHER_RAIN_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_FALLING_CATCHER_RAIN_H_

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>

#include "game/field/encounter/encounter.h"
#include "game/field/pool/falling_catcher_pool.h"
#include "wz/field_info.h"

namespace lonems::util {
class Rng;
}

namespace lonems::game::field {

enum class FallingCatcherLayout : uint8_t {
  kRandom,
  kRow,
  kLattice,
};

struct FallingCatcherRainPlan {
  std::string_view effect;
  int64_t interval_ms = 0;
  int64_t interval_max_ms = 0;
  int32_t count_min = 0;
  int32_t count_max = 0;
  FallingCatcherLayout layout = FallingCatcherLayout::kRandom;
  int32_t slots = 0;
  int32_t spacing = 0;
  FallingCatcherHit hit;
};

class FallingCatcherRain {
 public:
  [[nodiscard]] static std::expected<FallingCatcherRain, std::string> Build(
      const FallingCatcherRainPlan& plan, const wz::FieldTemplate& field);

  void Start(FieldClock::time_point now, util::Rng* rng);
  void Stop();
  [[nodiscard]] bool running() const {
    return next_wave_ != FieldClock::time_point::max();
  }
  [[nodiscard]] FieldClock::time_point next_wave() const { return next_wave_; }
  void Fire(EncounterContext& context, int32_t field_id,
            FieldClock::time_point now);
  void FireNow(EncounterContext& context, int32_t field_id,
               FieldClock::time_point now);

 private:
  [[nodiscard]] FieldClock::time_point NextWaveAfter(
      FieldClock::time_point now, util::Rng* rng) const;
  [[nodiscard]] size_t PlaceLattice(
      util::Rng* rng,
      std::span<FallingCatcherPoint, kMaxFallingCatcherPoints> points) const;
  [[nodiscard]] size_t PlaceRandom(
      util::Rng* rng, size_t count,
      std::span<FallingCatcherPoint, kMaxFallingCatcherPoints> points) const;
  [[nodiscard]] size_t PlaceRow(
      util::Rng* rng, size_t count,
      std::span<FallingCatcherPoint, kMaxFallingCatcherPoints> points) const;

  FallingCatcherRainPlan plan_;
  int32_t floor_left_ = 0;
  int32_t floor_right_ = 0;
  int32_t floor_y_ = 0;
  FieldClock::time_point next_wave_ = FieldClock::time_point::max();
};

}

#endif

#include "game/field/encounter/falling_catcher_rain.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "game/field/encounter/encounter.h"
#include "game/field/encounter/obtacle_atom_rain.h"
#include "game/field/pool/falling_catcher_pool.h"
#include "util/rng.h"
#include "wz/effect_art_info.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kMaxFallingCatcherRainSlots = 64;
constexpr int64_t kMaxFallingCatcherRainRowWidth = 65535;

[[nodiscard]] int32_t RollFallingCatcherRain(util::Rng* rng, const int32_t low,
                                             const int32_t high,
                                             const int32_t fallback) {
  if (high <= low) {
    return low;
  }
  return rng != nullptr ? rng->NextInt(low, high) : fallback;
}

[[nodiscard]] std::optional<std::string> CheckFallingCatcherRainPlan(
    const FallingCatcherRainPlan& plan) {
  if (plan.effect.empty()) {
    return std::string("the rain has no effect");
  }
  if (wz::EffectArtInfo::Get().GetDebuffEffectArt(plan.effect) == nullptr) {
    return std::format("Effect.wz has no DebuffEffect.img/{} range",
                       plan.effect);
  }
  if (plan.interval_ms <= 0) {
    return std::format("a wave every {} ms is out of range", plan.interval_ms);
  }
  if (plan.count_min < 1 || plan.count_max < plan.count_min ||
      std::cmp_greater(plan.count_max, kMaxFallingCatcherPoints)) {
    return std::format(
        "{} to {} stones a wave is out of range, it takes 1 to {}",
        plan.count_min, plan.count_max, kMaxFallingCatcherPoints);
  }
  if (plan.layout == FallingCatcherLayout::kRow) {
    if (plan.slots < plan.count_max ||
        plan.slots > kMaxFallingCatcherRainSlots || plan.spacing <= 0 ||
        int64_t{plan.slots - 1} * plan.spacing >
            kMaxFallingCatcherRainRowWidth) {
      return std::format(
          "a row of {} slots {} px apart for up to {} stones is out of range",
          plan.slots, plan.spacing, plan.count_max);
    }
  } else if (plan.layout != FallingCatcherLayout::kRandom) {
    return std::string("an unknown layout");
  }
  return std::nullopt;
}

}

std::expected<FallingCatcherRain, std::string> FallingCatcherRain::Build(
    const FallingCatcherRainPlan& plan, const wz::FieldTemplate& field) {
  if (std::optional<std::string> error = CheckFallingCatcherRainPlan(plan)) {
    return std::unexpected(std::move(*error));
  }
  const std::optional<ObtacleAtomRainFloor> floor =
      ObtacleAtomRain::FindFloor(field);
  if (!floor) {
    return std::unexpected(
        std::format("field {} has no flat floor", field.field_id()));
  }
  FallingCatcherRain rain;
  rain.plan_ = plan;
  rain.floor_left_ = floor->left;
  rain.floor_right_ = floor->right;
  rain.floor_y_ = floor->y;
  return rain;
}

void FallingCatcherRain::Start(const FieldClock::time_point now) {
  next_wave_ = now + std::chrono::milliseconds(plan_.interval_ms);
}

void FallingCatcherRain::Stop() { next_wave_ = FieldClock::time_point::max(); }

void FallingCatcherRain::Fire(EncounterContext& context, const int32_t field_id,
                              const FieldClock::time_point now) {
  if (now < next_wave_) {
    return;
  }
  next_wave_ = now + std::chrono::milliseconds(plan_.interval_ms);
  util::Rng* rng = context.rng();
  const auto count = static_cast<size_t>(RollFallingCatcherRain(
      rng, plan_.count_min, plan_.count_max, plan_.count_max));
  std::array<FallingCatcherPoint, kMaxFallingCatcherPoints> points{};
  const size_t placed = plan_.layout == FallingCatcherLayout::kRow
                            ? PlaceRow(rng, count, points)
                            : PlaceRandom(rng, count, points);
  if (placed == 0) {
    return;
  }
  static_cast<void>(context.CreateFallingCatchers(
      field_id, plan_.effect, std::span(points).first(placed), plan_.hit));
}

size_t FallingCatcherRain::PlaceRandom(
    util::Rng* rng, const size_t count,
    const std::span<FallingCatcherPoint, kMaxFallingCatcherPoints> points)
    const {
  const size_t placed = std::min(count, points.size());
  for (size_t index = 0; index < placed; ++index) {
    const auto spaced_x = static_cast<int32_t>(
        floor_left_ + ((int64_t{floor_right_ - floor_left_} *
                        static_cast<int64_t>(index + 1)) /
                       static_cast<int64_t>(placed + 1)));
    points[index] = FallingCatcherPoint{
        .x = RollFallingCatcherRain(rng, floor_left_, floor_right_, spaced_x),
        .y = floor_y_};
  }
  return placed;
}

size_t FallingCatcherRain::PlaceRow(
    util::Rng* rng, const size_t count,
    const std::span<FallingCatcherPoint, kMaxFallingCatcherPoints> points)
    const {
  const int64_t row_width = int64_t{plan_.slots - 1} * plan_.spacing;
  const int64_t last_start = int64_t{floor_right_} - row_width;
  const auto low =
      static_cast<int32_t>(std::min<int64_t>(floor_left_, last_start));
  const auto high =
      static_cast<int32_t>(std::max<int64_t>(floor_left_, last_start));
  const int32_t start = RollFallingCatcherRain(rng, low, high, low);
  std::array<int32_t, kMaxFallingCatcherRainSlots> on_floor{};
  size_t on_floor_count = 0;
  for (int32_t slot = 0; slot < plan_.slots; ++slot) {
    const int64_t x = int64_t{start} + (int64_t{slot} * plan_.spacing);
    if (x >= floor_left_ && x <= floor_right_) {
      on_floor[on_floor_count++] = static_cast<int32_t>(x);
    }
  }
  const size_t placed = std::min({count, on_floor_count, points.size()});
  for (size_t index = 0; index < placed; ++index) {
    const auto pick = static_cast<size_t>(RollFallingCatcherRain(
        rng, static_cast<int32_t>(index),
        static_cast<int32_t>(on_floor_count - 1),
        static_cast<int32_t>(index)));
    std::swap(on_floor[index], on_floor[pick]);
    points[index] = FallingCatcherPoint{.x = on_floor[index], .y = floor_y_};
  }
  return placed;
}

}

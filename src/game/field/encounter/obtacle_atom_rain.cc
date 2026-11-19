#include "game/field/encounter/obtacle_atom_rain.h"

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

#include "game/field/field_config.h"
#include "net/packets/field/field_packet.h"
#include "util/rng.h"
#include "wz/effect_art_info.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

constexpr uint32_t kObtacleAtomRainStraightDown = 0;
constexpr int32_t kObtacleAtomRainMaxDamageR = 100;

[[nodiscard]] bool IsObtacleAtomRainFlat(const wz::StaticFoothold& foothold) {
  return foothold.y1 == foothold.y2 && foothold.x1 != foothold.x2;
}

[[nodiscard]] bool ContinuesObtacleAtomRainRun(
    const wz::StaticFoothold* foothold, const int32_t y) {
  return foothold != nullptr && IsObtacleAtomRainFlat(*foothold) &&
         foothold->y1 == y;
}

[[nodiscard]] ObtacleAtomRainFloor WalkObtacleAtomRainRun(
    const wz::FieldTemplate& field, const wz::StaticFoothold& first) {
  ObtacleAtomRainFloor run{.left = std::min(first.x1, first.x2),
                           .right = std::max(first.x1, first.x2),
                           .y = first.y1};
  const wz::StaticFoothold* current = &first;
  for (size_t step = 0; step < field.footholds().size(); ++step) {
    const wz::StaticFoothold* next =
        current->next != 0 ? field.GetFoothold(current->next) : nullptr;
    if (!ContinuesObtacleAtomRainRun(next, run.y) || next == &first) {
      break;
    }
    run.left = std::min({run.left, static_cast<int32_t>(next->x1),
                         static_cast<int32_t>(next->x2)});
    run.right = std::max({run.right, static_cast<int32_t>(next->x1),
                          static_cast<int32_t>(next->x2)});
    current = next;
  }
  return run;
}

[[nodiscard]] bool IsBetterObtacleAtomRainFloor(
    const ObtacleAtomRainFloor& candidate, const ObtacleAtomRainFloor& best) {
  const int32_t candidate_width = candidate.right - candidate.left;
  const int32_t best_width = best.right - best.left;
  if (candidate_width != best_width) {
    return candidate_width > best_width;
  }
  return candidate.y > best.y;
}

[[nodiscard]] int32_t RollObtacleAtomRain(util::Rng* rng, const int32_t low,
                                          const int32_t high,
                                          const int32_t fallback) {
  if (high <= low) {
    return low;
  }
  return rng != nullptr ? rng->NextInt(low, high) : fallback;
}

[[nodiscard]] std::optional<std::string> CheckObtacleAtomRainPlan(
    const ObtacleAtomRainPlan& plan) {
  if (plan.kind_count == 0 || plan.kind_count > kMaxObtacleAtomRainKinds) {
    return std::format("the rain has {} stone kinds, it needs 1 to {}",
                       plan.kind_count, kMaxObtacleAtomRainKinds);
  }
  const std::span<const ObtacleAtomKind> kinds =
      std::span(plan.kinds).first(plan.kind_count);
  for (const ObtacleAtomKind& kind : kinds) {
    if (kind.from_stage < kObtacleAtomRainFirstStage ||
        kind.from_stage > kObtacleAtomRainStageCount ||
        std::cmp_greater(kind.damage_r, kObtacleAtomRainMaxDamageR)) {
      return std::format(
          "stone type {} has damage {} or first stage {} out of range",
          kind.type, kind.damage_r, kind.from_stage);
    }
  }
  if (std::ranges::none_of(kinds, [](const ObtacleAtomKind& kind) {
        return kind.from_stage == kObtacleAtomRainFirstStage;
      })) {
    return std::string("no stone kind falls from the first stage");
  }
  for (const ObtacleAtomWave& wave : plan.waves) {
    if (wave.interval_ms <= 0 || wave.count <= 0 ||
        std::cmp_greater(wave.count, kMaxObstacleAtomsPerPacket)) {
      return std::format("a wave of {} stones every {} ms is out of range",
                         wave.count, wave.interval_ms);
    }
  }
  if (plan.speed <= 0 || plan.speed_factor <= 0 || plan.spread_ms < 0) {
    return std::format("speed {}, factor {} or spread {} ms is out of range",
                       plan.speed, plan.speed_factor, plan.spread_ms);
  }
  return std::nullopt;
}

}

std::optional<ObtacleAtomRainFloor> ObtacleAtomRain::FindFloor(
    const wz::FieldTemplate& field) {
  std::optional<ObtacleAtomRainFloor> best;
  for (const wz::StaticFoothold& foothold : field.footholds()) {
    if (!IsObtacleAtomRainFlat(foothold)) {
      continue;
    }
    const wz::StaticFoothold* previous =
        foothold.prev != 0 ? field.GetFoothold(foothold.prev) : nullptr;
    if (ContinuesObtacleAtomRainRun(previous, foothold.y1)) {
      continue;
    }
    const ObtacleAtomRainFloor run = WalkObtacleAtomRainRun(field, foothold);
    if (!best || IsBetterObtacleAtomRainFloor(run, *best)) {
      best = run;
    }
  }
  return best;
}

std::expected<ObtacleAtomRain, std::string> ObtacleAtomRain::Build(
    const ObtacleAtomRainPlan& plan, const wz::FieldTemplate& field) {
  if (std::optional<std::string> error = CheckObtacleAtomRainPlan(plan)) {
    return std::unexpected(std::move(*error));
  }
  ObtacleAtomRain rain;
  rain.plan_ = plan;
  const wz::EffectArtInfo& art = wz::EffectArtInfo::Get();
  for (size_t index = 0; index < plan.kind_count; ++index) {
    const uint32_t type = plan.kinds[index].type;
    const std::optional<wz::EffectArtSize> size = art.GetObtacleAtomSize(type);
    if (!size || size->width <= 0) {
      return std::unexpected(std::format(
          "Effect.wz has no ObtacleAtom/{}/ing/0 art for the stone", type));
    }
    rain.radii_[index] = static_cast<uint32_t>(std::max(1, size->width / 2));
  }
  const std::optional<ObtacleAtomRainFloor> floor = FindFloor(field);
  if (!floor) {
    return std::unexpected(
        std::format("field {} has no flat floor", field.field_id()));
  }
  if (field.vr_top() >= floor->y) {
    return std::unexpected(
        std::format("field {} has its VR top {} at or below its floor y {}",
                    field.field_id(), field.vr_top(), floor->y));
  }
  rain.floor_ = *floor;
  rain.start_y_ = field.vr_top();
  rain.distance_ = static_cast<uint32_t>(floor->y - field.vr_top());
  return rain;
}

void ObtacleAtomRain::Start(const int32_t stage,
                            const FieldClock::time_point now) {
  stage_ = std::clamp(stage, kObtacleAtomRainFirstStage,
                      kObtacleAtomRainStageCount);
  next_wave_ = now + interval();
}

void ObtacleAtomRain::SetStage(const int32_t stage,
                               const FieldClock::time_point now) {
  const int32_t clamped = std::clamp(stage, kObtacleAtomRainFirstStage,
                                     kObtacleAtomRainStageCount);
  if (clamped == stage_) {
    return;
  }
  stage_ = clamped;
  next_wave_ = std::min(next_wave_, now + interval());
}

void ObtacleAtomRain::Fire(EncounterContext& context, const int32_t field_id,
                           const FieldClock::time_point now) {
  if (now < next_wave_) {
    return;
  }
  next_wave_ = now + interval();
  std::array<size_t, kMaxObtacleAtomRainKinds> eligible{};
  size_t eligible_count = 0;
  for (size_t index = 0; index < plan_.kind_count; ++index) {
    if (plan_.kinds[index].from_stage <= stage_) {
      eligible[eligible_count++] = index;
    }
  }
  if (eligible_count == 0) {
    return;
  }
  util::Rng* rng = context.rng();
  const auto count = static_cast<size_t>(wave().count);
  std::array<net::packets::field::ObtacleAtomInfo, kMaxObstacleAtomsPerPacket>
      atoms{};
  for (size_t index = 0; index < count; ++index) {
    const auto spaced_x = static_cast<int32_t>(
        floor_.left + ((static_cast<int64_t>(floor_.right - floor_.left) *
                        static_cast<int64_t>(index + 1)) /
                       static_cast<int64_t>(count + 1)));
    const auto pick = static_cast<size_t>(RollObtacleAtomRain(
        rng, 0, static_cast<int32_t>(eligible_count) - 1,
        static_cast<int32_t>(index % eligible_count)));
    const size_t kind_index = eligible[pick];
    const ObtacleAtomKind& kind = plan_.kinds[kind_index];
    atoms[index] = net::packets::field::ObtacleAtomInfo{
        .type = kind.type,
        .key = 0,
        .x = RollObtacleAtomRain(rng, floor_.left, floor_.right, spaced_x),
        .y = start_y_,
        .speed = plan_.speed,
        .speed_factor = plan_.speed_factor,
        .unused = 0,
        .radius = radii_[kind_index],
        .damage_r = kind.damage_r,
        .delay_ms = static_cast<uint32_t>(
            RollObtacleAtomRain(rng, 0, plan_.spread_ms - 1, 0)),
        .distance = distance_,
        .angle = kObtacleAtomRainStraightDown};
  }
  context.CreateObtacleAtoms(field_id, std::span(atoms).first(count));
}

const ObtacleAtomWave& ObtacleAtomRain::wave() const {
  return plan_.waves[static_cast<size_t>(stage_ - kObtacleAtomRainFirstStage)];
}

FieldClock::duration ObtacleAtomRain::interval() const {
  return std::chrono::milliseconds(wave().interval_ms);
}

}

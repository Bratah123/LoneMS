#include "game/field/pool/falling_catcher_pool.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/constants/skill/combat_constants.h"
#include "wz/effect_art_info.h"

namespace lonems::game::field {

namespace {

[[nodiscard]] std::chrono::milliseconds FallingCatcherStateMs(
    const int32_t duration_ms) {
  return std::chrono::milliseconds(std::max(duration_ms, 0));
}

[[nodiscard]] FallingCatcherCatch RefuseFallingCatcher(
    const FallingCatcherRefusal refusal) {
  return {.refusal = refusal, .on_hit = {}};
}

}  // namespace

bool FallingCatcherCall::WasHitBy(const uint32_t character_id) const {
  return std::ranges::contains(std::span(hit_by).first(hit_count),
                               character_id);
}

std::string_view FallingCatcherRefusalName(
    const FallingCatcherRefusal refusal) {
  switch (refusal) {
    case FallingCatcherRefusal::kNone:
      return "accepted";
    case FallingCatcherRefusal::kNotLiving:
      return "dead or not in the field";
    case FallingCatcherRefusal::kUnknownKey:
      return "no live stone has the key";
    case FallingCatcherRefusal::kOutsideWindow:
      return "outside the warning's end window";
    case FallingCatcherRefusal::kAlreadyHit:
      return "already hit by the key";
    case FallingCatcherRefusal::kHitListFull:
      return "the stone's hit list is full";
    case FallingCatcherRefusal::kOutOfRange:
      return "not under any stone";
  }
  return "unknown";
}

uint32_t FallingCatcherPool::Create(
    const wz::DebuffEffectArt& effect,
    const std::span<const FallingCatcherPoint> points,
    const FallingCatcherHit on_hit, const FallingCatcherClock::time_point now) {
  if (points.empty() || points.size() > kMaxFallingCatcherPoints) {
    return 0;
  }
  Sweep(now);
  if (full()) {
    return 0;
  }
  FallingCatcherCall& call = calls_.emplace_back();
  call.key = NextKey();
  call.effect = &effect;
  std::ranges::copy(points, call.points.begin());
  call.point_count = points.size();
  call.created = now;
  call.warning_end = now + FallingCatcherStateMs(effect.area_warning_ms);
  call.expires = call.warning_end + FallingCatcherStateMs(effect.start_ms) +
                 FallingCatcherStateMs(effect.loop_ms) +
                 FallingCatcherStateMs(effect.end_ms);
  call.retire_at = std::max(
      call.expires,
      call.warning_end + std::chrono::milliseconds(kFallingCatcherHitLateMs));
  call.on_hit = on_hit;
  return call.key;
}

FallingCatcherCatch FallingCatcherPool::Catch(
    const uint32_t key, const uint32_t character_id, const int32_t x,
    const int32_t y, const FallingCatcherClock::time_point now) {
  FallingCatcherCall* call = FindCall(key);
  if (call == nullptr || call->retire_at <= now) {
    return RefuseFallingCatcher(FallingCatcherRefusal::kUnknownKey);
  }
  if (now < call->warning_end -
                std::chrono::milliseconds(kFallingCatcherHitEarlyMs) ||
      now > call->warning_end +
                std::chrono::milliseconds(kFallingCatcherHitLateMs)) {
    return RefuseFallingCatcher(FallingCatcherRefusal::kOutsideWindow);
  }
  if (call->WasHitBy(character_id)) {
    return RefuseFallingCatcher(FallingCatcherRefusal::kAlreadyHit);
  }
  if (call->hit_count >= call->hit_by.size()) {
    return RefuseFallingCatcher(FallingCatcherRefusal::kHitListFull);
  }
  if (!IsInRange(*call, x, y)) {
    return RefuseFallingCatcher(FallingCatcherRefusal::kOutOfRange);
  }
  call->hit_by[call->hit_count++] = character_id;
  return {.refusal = FallingCatcherRefusal::kNone, .on_hit = call->on_hit};
}

void FallingCatcherPool::Sweep(const FallingCatcherClock::time_point now) {
  std::erase_if(calls_, [now](const FallingCatcherCall& call) {
    return call.retire_at <= now;
  });
}

uint32_t FallingCatcherPool::NextKey() {
  do {
    ++last_key_;
  } while (last_key_ == 0 || FindCall(last_key_) != nullptr);
  return last_key_;
}

FallingCatcherCall* FallingCatcherPool::FindCall(const uint32_t key) {
  const auto found = std::ranges::find(calls_, key, &FallingCatcherCall::key);
  return found == calls_.end() ? nullptr : &*found;
}

bool FallingCatcherPool::IsInRange(const FallingCatcherCall& call,
                                   const int32_t x, const int32_t y) {
  const wz::EffectArtRect& range = call.effect->range;
  return std::ranges::any_of(
      call.live_points(), [&](const FallingCatcherPoint& point) {
        return x + constants::kUserBodyHalfWidth >=
                   point.x + range.left - kFallingCatcherRangeSlack &&
               x - constants::kUserBodyHalfWidth <=
                   point.x + range.right + kFallingCatcherRangeSlack &&
               y >= point.y + range.top - kFallingCatcherRangeSlack &&
               y - constants::kUserBodyHeight <=
                   point.y + range.bottom + kFallingCatcherRangeSlack;
      });
}

}  // namespace lonems::game::field

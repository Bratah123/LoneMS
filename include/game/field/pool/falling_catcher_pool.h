#ifndef LONEMS_GAME_FIELD_POOL_FALLING_CATCHER_POOL_H_
#define LONEMS_GAME_FIELD_POOL_FALLING_CATCHER_POOL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace lonems::wz {
struct DebuffEffectArt;
}

namespace lonems::game::field {

using FallingCatcherClock = std::chrono::steady_clock;

inline constexpr size_t kMaxFallingCatcherPoints = 32;
inline constexpr size_t kMaxFallingCatchers = 64;
inline constexpr size_t kMaxFallingCatcherHits = 16;
inline constexpr int64_t kFallingCatcherHitEarlyMs = 300;
inline constexpr int64_t kFallingCatcherHitLateMs = 1000;
inline constexpr int32_t kFallingCatcherRangeSlack = 30;

struct FallingCatcherPoint {
  int32_t x = 0;
  int32_t y = 0;
};

struct FallingCatcherHit {
  int32_t skill = 0;
  int32_t level = 0;
};

struct FallingCatcherCall {
  uint32_t key = 0;
  const wz::DebuffEffectArt* effect = nullptr;
  std::array<FallingCatcherPoint, kMaxFallingCatcherPoints> points{};
  size_t point_count = 0;
  FallingCatcherClock::time_point created;
  FallingCatcherClock::time_point warning_end;
  FallingCatcherClock::time_point expires;
  FallingCatcherClock::time_point retire_at;
  FallingCatcherHit on_hit;
  std::array<uint32_t, kMaxFallingCatcherHits> hit_by{};
  size_t hit_count = 0;

  [[nodiscard]] std::span<const FallingCatcherPoint> live_points() const {
    return std::span(points).first(point_count);
  }
  [[nodiscard]] bool WasHitBy(uint32_t character_id) const;
};

enum class FallingCatcherRefusal : uint8_t {
  kNone,
  kNotLiving,
  kUnknownKey,
  kOutsideWindow,
  kAlreadyHit,
  kHitListFull,
  kOutOfRange,
};

struct FallingCatcherCatch {
  FallingCatcherRefusal refusal = FallingCatcherRefusal::kNone;
  FallingCatcherHit on_hit;

  [[nodiscard]] bool accepted() const {
    return refusal == FallingCatcherRefusal::kNone;
  }
};

[[nodiscard]] std::string_view FallingCatcherRefusalName(
    FallingCatcherRefusal refusal);

class FallingCatcherPool {
 public:
  [[nodiscard]] uint32_t Create(const wz::DebuffEffectArt& effect,
                                std::span<const FallingCatcherPoint> points,
                                FallingCatcherHit on_hit,
                                FallingCatcherClock::time_point now);
  [[nodiscard]] FallingCatcherCatch Catch(uint32_t key, uint32_t character_id,
                                          int32_t x, int32_t y,
                                          FallingCatcherClock::time_point now);
  void Sweep(FallingCatcherClock::time_point now);
  void Clear() { calls_.clear(); }
  [[nodiscard]] bool empty() const { return calls_.empty(); }
  [[nodiscard]] bool full() const {
    return calls_.size() >= kMaxFallingCatchers;
  }
  [[nodiscard]] std::span<const FallingCatcherCall> calls() const {
    return calls_;
  }

 private:
  [[nodiscard]] uint32_t NextKey();
  [[nodiscard]] FallingCatcherCall* FindCall(uint32_t key);
  [[nodiscard]] static bool IsInRange(const FallingCatcherCall& call, int32_t x,
                                      int32_t y);

  std::vector<FallingCatcherCall> calls_;
  uint32_t last_key_ = 0;
};

}  // namespace lonems::game::field

#endif

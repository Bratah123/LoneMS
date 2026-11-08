#ifndef LONEMS_UTIL_LOAD_GATE_H_
#define LONEMS_UTIL_LOAD_GATE_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace lonems::util {

enum class LoadState : uint8_t {
  kLoading,
  kLoaded,
  kFailed,
};

enum class LoadGateResult : uint8_t {
  kRan,
  kQueued,
  kDiscarded,
  kQueueFull,
};

// Holds requests in order until a startup load lands, drops them if it fails
class LoadGate {
 public:
  explicit LoadGate(const size_t max_queued) : max_queued_(max_queued) {}

  [[nodiscard]] LoadState state() const { return state_; }

  [[nodiscard]] LoadGateResult RunOrQueue(std::function<void()> request) {
    switch (state_) {
      case LoadState::kLoaded:
        request();
        return LoadGateResult::kRan;
      case LoadState::kFailed:
        return LoadGateResult::kDiscarded;
      case LoadState::kLoading:
        break;
    }
    if (queued_.size() >= max_queued_) {
      return LoadGateResult::kQueueFull;
    }
    queued_.push_back(std::move(request));
    return LoadGateResult::kQueued;
  }

  void Open() {
    if (state_ != LoadState::kLoading) {
      return;
    }
    state_ = LoadState::kLoaded;
    const std::vector<std::function<void()>> queued = std::move(queued_);
    queued_.clear();
    for (const std::function<void()>& request : queued) {
      request();
    }
  }

  void Fail() {
    if (state_ != LoadState::kLoading) {
      return;
    }
    state_ = LoadState::kFailed;
    queued_.clear();
  }

 private:
  LoadState state_ = LoadState::kLoading;
  size_t max_queued_;
  std::vector<std::function<void()>> queued_;
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_LOAD_GATE_H_

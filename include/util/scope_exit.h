#ifndef LONEMS_UTIL_SCOPE_EXIT_H_
#define LONEMS_UTIL_SCOPE_EXIT_H_

#include <concepts>
#include <utility>

namespace lonems::util {

template <std::invocable F>
class [[nodiscard]] ScopeExit {
 public:
  explicit ScopeExit(F function) : function_(std::move(function)) {}
  ScopeExit(const ScopeExit&) = delete;
  ScopeExit& operator=(const ScopeExit&) = delete;
  ScopeExit(ScopeExit&&) = delete;
  ScopeExit& operator=(ScopeExit&&) = delete;
  ~ScopeExit() { function_(); }

 private:
  F function_;
};

// Raises a reentrancy flag for the scope and restores it on every exit
class [[nodiscard]] ScopedFlag {
 public:
  explicit ScopedFlag(bool& flag)
      : flag_(flag), previous_(std::exchange(flag, true)) {}
  ScopedFlag(const ScopedFlag&) = delete;
  ScopedFlag& operator=(const ScopedFlag&) = delete;
  ScopedFlag(ScopedFlag&&) = delete;
  ScopedFlag& operator=(ScopedFlag&&) = delete;
  ~ScopedFlag() { flag_ = previous_; }

 private:
  bool& flag_;
  bool previous_;
};

// Sets a value for the scope and restores the previous one on every exit
template <typename T>
class [[nodiscard]] ScopedValue {
 public:
  ScopedValue(T& slot, T value)
      : slot_(slot), previous_(std::exchange(slot, std::move(value))) {}
  ScopedValue(const ScopedValue&) = delete;
  ScopedValue& operator=(const ScopedValue&) = delete;
  ScopedValue(ScopedValue&&) = delete;
  ScopedValue& operator=(ScopedValue&&) = delete;
  ~ScopedValue() { slot_ = std::move(previous_); }

 private:
  T& slot_;
  T previous_;
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_SCOPE_EXIT_H_

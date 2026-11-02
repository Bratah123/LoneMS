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

}  // namespace lonems::util

#endif  // LONEMS_UTIL_SCOPE_EXIT_H_

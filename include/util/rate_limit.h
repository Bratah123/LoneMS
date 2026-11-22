#ifndef LONEMS_UTIL_RATE_LIMIT_H_
#define LONEMS_UTIL_RATE_LIMIT_H_

#include <algorithm>
#include <chrono>
#include <cstdint>

namespace lonems::util {

struct RequestBudget {
  int64_t burst = 0;
  int64_t refill_per_second = 0;
};

// Refills by whole requests, then spends one
inline bool TakeRequestBudget(const RequestBudget& rule, int64_t& budget,
                              std::chrono::steady_clock::time_point& refilled,
                              const std::chrono::steady_clock::time_point now) {
  const auto refill =
      std::chrono::duration_cast<std::chrono::steady_clock::duration>(
          std::chrono::seconds(1)) /
      rule.refill_per_second;
  if (now > refilled) {
    const auto elapsed = now - refilled;
    const int64_t refills = elapsed / refill;
    if (refills > 0) {
      budget = std::min(rule.burst, budget + std::min(refills, rule.burst));
      refilled += refills * refill;
    }
  }
  if (budget <= 0) {
    return false;
  }
  --budget;
  return true;
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_RATE_LIMIT_H_

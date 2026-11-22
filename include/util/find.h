#ifndef LONEMS_UTIL_FIND_H_
#define LONEMS_UTIL_FIND_H_

#include <algorithm>
#include <functional>
#include <iterator>
#include <ranges>
#include <type_traits>

namespace lonems::util {

template <typename R>
using RangeElementPointer = std::add_pointer_t<
    std::remove_reference_t<std::ranges::range_reference_t<R>>>;

template <std::ranges::random_access_range R, typename Key,
          typename Proj = std::identity>
[[nodiscard]] constexpr RangeElementPointer<R> FindSorted(R& values,
                                                          const Key& key,
                                                          Proj proj = {}) {
  const auto found = std::ranges::lower_bound(values, key, {}, proj);
  return found != std::ranges::end(values) && std::invoke(proj, *found) == key
             ? std::addressof(*found)
             : nullptr;
}

template <std::ranges::input_range R, typename Value,
          typename Proj = std::identity>
[[nodiscard]] constexpr RangeElementPointer<R> FindPtr(R& values,
                                                       const Value& value,
                                                       Proj proj = {}) {
  const auto found = std::ranges::find(values, value, proj);
  return found != std::ranges::end(values) ? std::addressof(*found) : nullptr;
}

template <std::ranges::input_range R, typename Pred>
[[nodiscard]] constexpr RangeElementPointer<R> FindPtrIf(R& values, Pred pred) {
  const auto found = std::ranges::find_if(values, pred);
  return found != std::ranges::end(values) ? std::addressof(*found) : nullptr;
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_FIND_H_

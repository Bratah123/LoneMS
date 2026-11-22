#ifndef LONEMS_UTIL_FIXED_VECTOR_H_
#define LONEMS_UTIL_FIXED_VECTOR_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <span>

namespace lonems::util {

// At most N values inline: no allocation, trivially copyable when T is
template <typename T, size_t N>
class FixedVector {
 public:
  using value_type = T;
  using iterator = T*;
  using const_iterator = const T*;

  [[nodiscard]] static constexpr size_t capacity() { return N; }
  [[nodiscard]] constexpr size_t size() const { return size_; }
  [[nodiscard]] constexpr bool empty() const { return size_ == 0; }
  [[nodiscard]] constexpr bool full() const { return size_ == N; }

  [[nodiscard]] constexpr T* begin() { return items_.data(); }
  [[nodiscard]] constexpr T* end() { return items_.data() + size_; }
  [[nodiscard]] constexpr const T* begin() const { return items_.data(); }
  [[nodiscard]] constexpr const T* end() const { return items_.data() + size_; }
  [[nodiscard]] constexpr T& operator[](const size_t index) {
    return items_[index];
  }
  [[nodiscard]] constexpr const T& operator[](const size_t index) const {
    return items_[index];
  }
  [[nodiscard]] constexpr std::span<T> span() {
    return std::span(items_).first(size_);
  }
  [[nodiscard]] constexpr std::span<const T> span() const {
    return std::span(items_).first(size_);
  }

  // The stored value, null when the list is full
  constexpr T* TryPush(const T& value) {
    if (size_ == N) {
      return nullptr;
    }
    items_[size_] = value;
    return &items_[size_++];
  }

  template <typename Value, typename Proj = std::identity>
  [[nodiscard]] constexpr bool Contains(const Value& value,
                                        Proj proj = {}) const {
    return std::ranges::contains(span(), value, proj);
  }

  // Moves the last value into the erased slot, so the order changes
  constexpr void EraseUnordered(T* const position) {
    *position = items_[size_ - 1];
    --size_;
  }

  constexpr void Erase(T* const position) {
    std::ranges::rotate(position, position + 1, end());
    --size_;
  }

  // Calls erase once per value, in order, and keeps the rest in order
  template <typename Pred>
  constexpr size_t EraseIf(Pred erase) {
    size_t kept = 0;
    for (size_t index = 0; index < size_; ++index) {
      T& value = items_[index];
      if (!std::invoke(erase, value)) {
        items_[kept++] = value;
      }
    }
    const size_t erased = size_ - kept;
    size_ = kept;
    return erased;
  }

  // Like EraseIf, but returns the erased values in their order
  template <typename Pred>
  [[nodiscard]] constexpr FixedVector TakeIf(Pred take) {
    FixedVector taken;
    size_t kept = 0;
    for (size_t index = 0; index < size_; ++index) {
      T& value = items_[index];
      if (std::invoke(take, value)) {
        taken.items_[taken.size_++] = value;
      } else {
        items_[kept++] = value;
      }
    }
    size_ = kept;
    return taken;
  }

  [[nodiscard]] constexpr FixedVector Take() {
    FixedVector taken = *this;
    size_ = 0;
    return taken;
  }

  constexpr size_t Take(const std::span<T, N> out) {
    const size_t count = size_;
    std::copy_n(items_.begin(), count, out.begin());
    size_ = 0;
    return count;
  }

  constexpr void clear() { size_ = 0; }

 private:
  std::array<T, N> items_{};
  size_t size_ = 0;
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_FIXED_VECTOR_H_

#ifndef LONEMS_UTIL_INPLACE_VECTOR_H_
#define LONEMS_UTIL_INPLACE_VECTOR_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <new>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace lonems::util {

// Fixed-capacity inline vector matching the hot subset of C++26
// std::inplace_vector without zero-initializing unused backing storage.
template <typename T, size_t N>
class InplaceVector {
  static_assert(N > 0, "InplaceVector capacity must be positive");

 public:
  using value_type = T;
  using size_type = std::conditional_t<(N <= UINT16_MAX), uint16_t, uint32_t>;
  using difference_type = std::ptrdiff_t;
  using reference = T&;
  using const_reference = const T&;
  using pointer = T*;
  using const_pointer = const T*;
  using iterator = T*;
  using const_iterator = const T*;
  using reverse_iterator = std::reverse_iterator<iterator>;
  using const_reverse_iterator = std::reverse_iterator<const_iterator>;

  // User-provided default ctor intentionally leaves storage_ uninitialized on
  // both default-init (`InplaceVector v;`) and value-init (`InplaceVector v{};`).
  // NOLINTNEXTLINE(modernize-use-equals-default)
  InplaceVector() noexcept {}

  InplaceVector(std::initializer_list<T> init) {
    assert(init.size() <= N);
    std::uninitialized_copy_n(init.begin(), init.size(), SlotPtr(0));
    size_ = static_cast<size_type>(init.size());
  }

  InplaceVector(const InplaceVector& other) noexcept(
      std::is_nothrow_copy_constructible_v<T>) {
    if constexpr (std::is_trivially_copyable_v<T>) {
      if (other.size_ > 0) {
        std::memcpy(storage_.data(), other.storage_.data(),
                    static_cast<size_t>(other.size_) * sizeof(T));
      }
    } else {
      std::uninitialized_copy_n(other.data(), other.size_, SlotPtr(0));
    }
    size_ = other.size_;
  }

  InplaceVector(InplaceVector&& other) noexcept(
      std::is_nothrow_move_constructible_v<T> &&
      std::is_nothrow_destructible_v<T>) {
    if constexpr (std::is_trivially_copyable_v<T>) {
      if (other.size_ > 0) {
        std::memcpy(storage_.data(), other.storage_.data(),
                    static_cast<size_t>(other.size_) * sizeof(T));
      }
      size_ = other.size_;
      other.size_ = 0;
    } else {
      std::uninitialized_move_n(other.data(), other.size_, SlotPtr(0));
      size_ = other.size_;
      other.clear();
    }
  }

  InplaceVector& operator=(const InplaceVector& other) noexcept(
      std::is_nothrow_copy_assignable_v<T> &&
      std::is_nothrow_copy_constructible_v<T> &&
      std::is_nothrow_destructible_v<T>) {
    if (this == &other) {
      return *this;
    }
    if constexpr (std::is_trivially_copyable_v<T>) {
      if (other.size_ > 0) {
        std::memcpy(storage_.data(), other.storage_.data(),
                    static_cast<size_t>(other.size_) * sizeof(T));
      }
      size_ = other.size_;
    } else {
      const size_t common = std::min<size_t>(size_, other.size_);
      std::copy_n(other.data(), common, data());
      if (size_ > other.size_) {
        std::destroy_n(data() + other.size_, size_ - other.size_);
        size_ = other.size_;
      } else {
        for (size_t i = size_; i < other.size_; ++i) {
          std::construct_at(SlotPtr(i), other[i]);
          ++size_;
        }
      }
    }
    return *this;
  }

  InplaceVector& operator=(InplaceVector&& other) noexcept(
      std::is_nothrow_move_assignable_v<T> &&
      std::is_nothrow_move_constructible_v<T> &&
      std::is_nothrow_destructible_v<T>) {
    if (this == &other) {
      return *this;
    }
    if constexpr (std::is_trivially_copyable_v<T>) {
      if (other.size_ > 0) {
        std::memcpy(storage_.data(), other.storage_.data(),
                    static_cast<size_t>(other.size_) * sizeof(T));
      }
      size_ = other.size_;
      other.size_ = 0;
    } else {
      const size_t common = std::min<size_t>(size_, other.size_);
      std::move(other.data(), other.data() + common, data());
      if (size_ > other.size_) {
        std::destroy_n(data() + other.size_, size_ - other.size_);
        size_ = other.size_;
      } else {
        for (size_t i = size_; i < other.size_; ++i) {
          std::construct_at(SlotPtr(i), std::move(other[i]));
          ++size_;
        }
      }
      other.clear();
    }
    return *this;
  }

  ~InplaceVector() = default;
  ~InplaceVector() noexcept(std::is_nothrow_destructible_v<T>)
    requires(!std::is_trivially_destructible_v<T>)
  {
    clear();
  }

  template <typename... Args>
  reference emplace_back(Args&&... args) {
    assert(size_ < N);
    T* constructed =
        std::construct_at(SlotPtr(size_), std::forward<Args>(args)...);
    ++size_;
    return *constructed;
  }

  template <typename... Args>
  [[nodiscard]] pointer try_emplace_back(Args&&... args) {
    if (size_ >= N) {
      return nullptr;
    }
    return &emplace_back(std::forward<Args>(args)...);
  }

  reference push_back(const T& value) { return emplace_back(value); }
  reference push_back(T&& value) { return emplace_back(std::move(value)); }

  [[nodiscard]] pointer try_push_back(const T& value) {
    return try_emplace_back(value);
  }
  [[nodiscard]] pointer try_push_back(T&& value) {
    return try_emplace_back(std::move(value));
  }

  void pop_back() noexcept(std::is_nothrow_destructible_v<T>) {
    assert(size_ > 0);
    --size_;
    if constexpr (!std::is_trivially_destructible_v<T>) {
      std::destroy_at(data() + size_);
    }
  }

  void clear() noexcept(std::is_nothrow_destructible_v<T>) {
    if constexpr (!std::is_trivially_destructible_v<T>) {
      std::destroy_n(data(), size_);
    }
    size_ = 0;
  }

  void resize(const size_t count) {
    assert(count <= N);
    if (count < size_) {
      if constexpr (!std::is_trivially_destructible_v<T>) {
        std::destroy_n(data() + count, size_ - count);
      }
      size_ = static_cast<size_type>(count);
    } else {
      for (size_t i = size_; i < count; ++i) {
        std::construct_at(SlotPtr(i));
        ++size_;
      }
    }
  }

  void resize(const size_t count, const T& value) {
    assert(count <= N);
    if (count < size_) {
      if constexpr (!std::is_trivially_destructible_v<T>) {
        std::destroy_n(data() + count, size_ - count);
      }
      size_ = static_cast<size_type>(count);
    } else {
      for (size_t i = size_; i < count; ++i) {
        std::construct_at(SlotPtr(i), value);
        ++size_;
      }
    }
  }

  iterator erase(const_iterator pos) {
    assert(pos >= cbegin() && pos < cend());
    return erase(pos, pos + 1);
  }

  iterator erase(const_iterator first, const_iterator last) {
    assert(first >= cbegin() && first <= last && last <= cend());
    iterator dst = data() + (first - cbegin());
    iterator src = data() + (last - cbegin());
    if (dst != src) {
      iterator new_end = std::move(src, end(), dst);
      const size_t removed = static_cast<size_t>(end() - new_end);
      if constexpr (!std::is_trivially_destructible_v<T>) {
        std::destroy_n(new_end, removed);
      }
      size_ = static_cast<size_type>(size_ - removed);
    }
    return dst;
  }

  [[nodiscard]] pointer data() noexcept {
    return std::launder(reinterpret_cast<T*>(storage_.data()));
  }
  [[nodiscard]] const_pointer data() const noexcept {
    return std::launder(reinterpret_cast<const T*>(storage_.data()));
  }

  [[nodiscard]] size_t size() const noexcept { return size_; }
  [[nodiscard]] ptrdiff_t ssize() const noexcept {
    return static_cast<ptrdiff_t>(size_);
  }
  [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
  [[nodiscard]] bool full() const noexcept { return size_ == N; }
  [[nodiscard]] static constexpr size_t capacity() noexcept { return N; }
  [[nodiscard]] static constexpr size_t max_size() noexcept { return N; }

  [[nodiscard]] iterator begin() noexcept { return data(); }
  [[nodiscard]] const_iterator begin() const noexcept { return data(); }
  [[nodiscard]] const_iterator cbegin() const noexcept { return data(); }
  [[nodiscard]] iterator end() noexcept { return data() + size_; }
  [[nodiscard]] const_iterator end() const noexcept { return data() + size_; }
  [[nodiscard]] const_iterator cend() const noexcept { return data() + size_; }

  [[nodiscard]] reverse_iterator rbegin() noexcept {
    return reverse_iterator(end());
  }
  [[nodiscard]] const_reverse_iterator rbegin() const noexcept {
    return const_reverse_iterator(end());
  }
  [[nodiscard]] const_reverse_iterator crbegin() const noexcept {
    return const_reverse_iterator(cend());
  }
  [[nodiscard]] reverse_iterator rend() noexcept {
    return reverse_iterator(begin());
  }
  [[nodiscard]] const_reverse_iterator rend() const noexcept {
    return const_reverse_iterator(begin());
  }
  [[nodiscard]] const_reverse_iterator crend() const noexcept {
    return const_reverse_iterator(cbegin());
  }

  [[nodiscard]] reference operator[](const size_t index) noexcept {
    assert(index < size_);
    return data()[index];
  }
  [[nodiscard]] const_reference operator[](const size_t index) const noexcept {
    assert(index < size_);
    return data()[index];
  }

  [[nodiscard]] reference at(const size_t index) {
    if (index >= size_) {
      throw std::out_of_range("InplaceVector::at");
    }
    return data()[index];
  }
  [[nodiscard]] const_reference at(const size_t index) const {
    if (index >= size_) {
      throw std::out_of_range("InplaceVector::at");
    }
    return data()[index];
  }

  [[nodiscard]] reference front() noexcept {
    assert(size_ > 0);
    return data()[0];
  }
  [[nodiscard]] const_reference front() const noexcept {
    assert(size_ > 0);
    return data()[0];
  }
  [[nodiscard]] reference back() noexcept {
    assert(size_ > 0);
    return data()[size_ - 1];
  }
  [[nodiscard]] const_reference back() const noexcept {
    assert(size_ > 0);
    return data()[size_ - 1];
  }

  // NOLINTNEXTLINE(google-explicit-constructor)
  operator std::span<T>() noexcept { return {data(), size_}; }
  // NOLINTNEXTLINE(google-explicit-constructor)
  operator std::span<const T>() const noexcept { return {data(), size_}; }

  friend bool operator==(const InplaceVector& a, const InplaceVector& b)
    requires std::equality_comparable<T>
  {
    return std::ranges::equal(a, b);
  }

 private:
  [[nodiscard]] T* SlotPtr(const size_t index) noexcept {
    return reinterpret_cast<T*>(storage_.data() + index * sizeof(T));
  }
  [[nodiscard]] const T* SlotPtr(const size_t index) const noexcept {
    return reinterpret_cast<const T*>(storage_.data() + index * sizeof(T));
  }

  alignas(T) std::array<std::byte, sizeof(T) * N> storage_;
  size_type size_ = 0;
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_INPLACE_VECTOR_H_

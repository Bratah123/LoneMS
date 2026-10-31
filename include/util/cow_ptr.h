#ifndef LONEMS_UTIL_COW_PTR_H_
#define LONEMS_UTIL_COW_PTR_H_

#include <atomic>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace lonems::util {

// Thread-safe intrusive copy-on-write pointer backed by a single allocation
// containing `{ref_count, value}`. Copies increment ref_count atomically;
// mutable_get() / Detach() clones value only when shared (ref_count > 1).
template <typename T>
class CowPtr {
 public:
  using element_type = T;

  constexpr CowPtr() noexcept = default;
  // NOLINTNEXTLINE(google-explicit-constructor)
  constexpr CowPtr(std::nullptr_t) noexcept {}

  template <typename U>
    requires std::same_as<std::remove_cvref_t<U>, T>
  // NOLINTNEXTLINE(google-explicit-constructor)
  CowPtr(U&& value)
      : ptr_(new ControlBlock(std::in_place, std::forward<U>(value))) {}

  CowPtr(const CowPtr& other) noexcept : ptr_(other.ptr_) {
    if (ptr_ != nullptr) {
      ptr_->ref_count.fetch_add(1, std::memory_order_relaxed);
    }
  }

  CowPtr(CowPtr&& other) noexcept
      : ptr_(std::exchange(other.ptr_, nullptr)) {}

  CowPtr& operator=(const CowPtr& other) noexcept {
    if (this == &other || ptr_ == other.ptr_) {
      return *this;
    }
    if (other.ptr_ != nullptr) {
      other.ptr_->ref_count.fetch_add(1, std::memory_order_relaxed);
    }
    Release();
    ptr_ = other.ptr_;
    return *this;
  }

  CowPtr& operator=(CowPtr&& other) noexcept {
    if (this == &other) {
      return *this;
    }
    Release();
    ptr_ = std::exchange(other.ptr_, nullptr);
    return *this;
  }

  CowPtr& operator=(std::nullptr_t) noexcept {
    Release();
    return *this;
  }

  ~CowPtr() { Release(); }

  void reset() noexcept { Release(); }

  void swap(CowPtr& other) noexcept { std::swap(ptr_, other.ptr_); }

  [[nodiscard]] explicit operator bool() const noexcept {
    return ptr_ != nullptr;
  }

  [[nodiscard]] const T* get() const noexcept {
    return ptr_ != nullptr ? &ptr_->value : nullptr;
  }
  [[nodiscard]] const T& operator*() const noexcept {
    assert(ptr_ != nullptr);
    return ptr_->value;
  }
  [[nodiscard]] const T* operator->() const noexcept {
    assert(ptr_ != nullptr);
    return &ptr_->value;
  }

  [[nodiscard]] uint32_t use_count() const noexcept {
    return ptr_ != nullptr ? ptr_->ref_count.load(std::memory_order_acquire)
                           : 0;
  }
  [[nodiscard]] bool unique() const noexcept { return use_count() == 1; }

  // Returns a writable reference, cloning *ptr_ first if ref_count > 1.
  // Precondition: *this is non-null.
  [[nodiscard]] T& mutable_get() {
    assert(ptr_ != nullptr);
    if (ptr_->ref_count.load(std::memory_order_acquire) > 1) {
      // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
      auto* cloned = new ControlBlock(
          std::in_place, static_cast<const T&>(ptr_->value));
      Release();
      ptr_ = cloned;
    }
    return ptr_->value;
  }

  [[nodiscard]] T& Detach() { return mutable_get(); }

  // Default-constructs a new block if null; otherwise detaches if shared.
  [[nodiscard]] T& GetOrCreate() {
    if (ptr_ == nullptr) {
      // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
      ptr_ = new ControlBlock(std::in_place);
      return ptr_->value;
    }
    return mutable_get();
  }

  template <typename... Args>
  [[nodiscard]] static CowPtr Make(Args&&... args) {
    return CowPtr(new ControlBlock(std::in_place, std::forward<Args>(args)...));
  }

  friend bool operator==(const CowPtr& a, const CowPtr& b)
    requires std::equality_comparable<T>
  {
    if (a.ptr_ == b.ptr_) {
      return true;
    }
    if (a.ptr_ == nullptr || b.ptr_ == nullptr) {
      return false;
    }
    return a.ptr_->value == b.ptr_->value;
  }

  friend bool operator==(const CowPtr& p, std::nullptr_t) noexcept {
    return p.ptr_ == nullptr;
  }

 private:
  struct ControlBlock {
    mutable std::atomic<uint32_t> ref_count{1};
    T value;

    template <typename... Args>
    explicit ControlBlock(std::in_place_t, Args&&... args)
        : value(std::forward<Args>(args)...) {}
  };

  explicit CowPtr(ControlBlock* ptr) noexcept : ptr_(ptr) {}

  void Release() noexcept {
    if (ptr_ != nullptr &&
        ptr_->ref_count.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      delete ptr_;
    }
    ptr_ = nullptr;
  }

  ControlBlock* ptr_ = nullptr;
};

static_assert(sizeof(CowPtr<int>) == sizeof(void*));

template <typename T, typename... Args>
[[nodiscard]] CowPtr<T> MakeCow(Args&&... args) {
  return CowPtr<T>::Make(std::forward<Args>(args)...);
}

}  // namespace lonems::util

#endif  // LONEMS_UTIL_COW_PTR_H_

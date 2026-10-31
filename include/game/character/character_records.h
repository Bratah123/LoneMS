#ifndef LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_
#define LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "db/character_record_tables.h"
#include "net/packet.h"
#include "util/fixed_string.h"

namespace lonems::game::character {

// Single-pointer (8B) atomic copy-on-write vector, null when empty.
// Non-const iterators/accessors detach when shared, keeping iterator semantics
// across `lower_bound` -> `*it = v` / `insert(it, v)` / `erase(it)` matching
// std::vector while letting const accessors and copies stay zero-allocation.
template <typename T>
class CompactVec {
 public:
  using value_type = T;
  using size_type = size_t;
  using difference_type = ptrdiff_t;
  using reference = T&;
  using const_reference = const T&;
  using pointer = T*;
  using const_pointer = const T*;
  using iterator = T*;
  using const_iterator = const T*;

  constexpr CompactVec() noexcept = default;

  CompactVec(const CompactVec& other) noexcept : ptr_(other.ptr_) {
    if (ptr_ != nullptr) {
      ptr_->refs.fetch_add(1, std::memory_order_relaxed);
    }
  }

  CompactVec(CompactVec&& other) noexcept
      : ptr_(std::exchange(other.ptr_, nullptr)) {}

  // NOLINTNEXTLINE(google-explicit-constructor)
  CompactVec(std::span<const T> values) { AssignSpan(values); }
  // NOLINTNEXTLINE(google-explicit-constructor)
  CompactVec(const std::vector<T>& values) {
    AssignSpan(std::span<const T>(values));
  }

  CompactVec& operator=(const CompactVec& other) noexcept {
    if (this == &other || ptr_ == other.ptr_) {
      return *this;
    }
    if (other.ptr_ != nullptr) {
      other.ptr_->refs.fetch_add(1, std::memory_order_relaxed);
    }
    Release(ptr_);
    ptr_ = other.ptr_;
    return *this;
  }

  CompactVec& operator=(CompactVec&& other) noexcept {
    if (this == &other) {
      return *this;
    }
    Release(ptr_);
    ptr_ = std::exchange(other.ptr_, nullptr);
    return *this;
  }

  CompactVec& operator=(std::span<const T> values) {
    AssignSpan(values);
    return *this;
  }

  CompactVec& operator=(const std::vector<T>& values) {
    AssignSpan(std::span<const T>(values));
    return *this;
  }

  ~CompactVec() { Release(ptr_); }

  [[nodiscard]] size_t size() const noexcept {
    return ptr_ != nullptr ? ptr_->size : 0;
  }
  [[nodiscard]] size_t capacity() const noexcept {
    return ptr_ != nullptr ? ptr_->cap : 0;
  }
  [[nodiscard]] bool empty() const noexcept { return size() == 0; }

  [[nodiscard]] const T* data() const noexcept {
    return ptr_ != nullptr ? Data(ptr_) : nullptr;
  }
  [[nodiscard]] const T* cdata() const noexcept { return data(); }
  [[nodiscard]] T* data() {
    EnsureUnique();
    return ptr_ != nullptr ? Data(ptr_) : nullptr;
  }

  [[nodiscard]] const_iterator begin() const noexcept { return data(); }
  [[nodiscard]] const_iterator end() const noexcept { return data() + size(); }
  [[nodiscard]] const_iterator cbegin() const noexcept { return begin(); }
  [[nodiscard]] const_iterator cend() const noexcept { return end(); }

  [[nodiscard]] iterator begin() { return data(); }
  [[nodiscard]] iterator end() {
    EnsureUnique();
    return ptr_ != nullptr ? Data(ptr_) + ptr_->size : nullptr;
  }

  [[nodiscard]] const T& operator[](size_t index) const noexcept {
    assert(ptr_ != nullptr && index < ptr_->size);
    return Data(ptr_)[index];
  }
  [[nodiscard]] T& operator[](size_t index) {
    EnsureUnique();
    assert(ptr_ != nullptr && index < ptr_->size);
    return Data(ptr_)[index];
  }

  [[nodiscard]] const T& front() const noexcept { return (*this)[0]; }
  [[nodiscard]] T& front() { return (*this)[0]; }
  [[nodiscard]] const T& back() const noexcept { return (*this)[size() - 1]; }
  [[nodiscard]] T& back() { return (*this)[size() - 1]; }

  [[nodiscard]] std::span<const T> span() const noexcept {
    return {data(), size()};
  }
  // NOLINTNEXTLINE(google-explicit-constructor)
  operator std::span<const T>() const noexcept { return span(); }

  void clear() noexcept {
    if (ptr_ == nullptr) {
      return;
    }
    if (ptr_->refs.load(std::memory_order_acquire) == 1) {
      std::destroy_n(Data(ptr_), ptr_->size);
      ptr_->size = 0;
      return;
    }
    Release(ptr_);
    ptr_ = nullptr;
  }

  void reset() noexcept {
    Release(ptr_);
    ptr_ = nullptr;
  }

  void reserve(size_t new_cap) {
    if (new_cap == 0) {
      return;
    }
    const auto want = static_cast<uint32_t>(new_cap);
    if (ptr_ != nullptr && ptr_->refs.load(std::memory_order_acquire) == 1 &&
        ptr_->cap >= want) {
      return;
    }
    const uint32_t cur_size = ptr_ != nullptr ? ptr_->size : 0U;
    const uint32_t target = std::max(want, cur_size);
    Block* next = Alloc(target);
    if (cur_size > 0) {
      CopyOrMoveConstruct(next, cur_size);
      next->size = cur_size;
    }
    Release(ptr_);
    ptr_ = next;
  }

  void shrink_to_fit() {
    if (ptr_ == nullptr) {
      return;
    }
    if (ptr_->size == 0) {
      Release(ptr_);
      ptr_ = nullptr;
      return;
    }
    if (ptr_->cap == ptr_->size) {
      return;
    }
    const uint32_t n = ptr_->size;
    Block* next = Alloc(n);
    CopyOrMoveConstruct(next, n);
    next->size = n;
    Release(ptr_);
    ptr_ = next;
  }

  void push_back(const T& value) { EmplaceBackImpl(value); }
  void push_back(T&& value) { EmplaceBackImpl(std::move(value)); }

  template <typename... Args>
  T& emplace_back(Args&&... args) {
    return EmplaceBackImpl(std::forward<Args>(args)...);
  }

  void pop_back() noexcept {
    assert(!empty());
    EnsureUnique();
    --ptr_->size;
    std::destroy_at(Data(ptr_) + ptr_->size);
  }

  iterator insert(const_iterator pos, const T& value) {
    return InsertImpl(pos, value);
  }
  iterator insert(const_iterator pos, T&& value) {
    return InsertImpl(pos, std::move(value));
  }

  iterator erase(const_iterator pos) {
    assert(ptr_ != nullptr);
    const auto idx = static_cast<uint32_t>(pos - cdata());
    assert(idx < ptr_->size);
    EnsureUnique();
    T* d = Data(ptr_);
    const uint32_t last = ptr_->size - 1;
    for (uint32_t i = idx; i < last; ++i) {
      d[i] = std::move(d[i + 1]);
    }
    std::destroy_at(d + last);
    ptr_->size = last;
    return d + idx;
  }

  template <typename Pred>
  size_t EraseIf(Pred pred) {
    if (empty()) {
      return 0;
    }
    const T* cd = cdata();
    const uint32_t n = ptr_->size;
    uint32_t first_hit = n;
    for (uint32_t i = 0; i < n; ++i) {
      if (pred(cd[i])) {
        first_hit = i;
        break;
      }
    }
    if (first_hit == n) {
      return 0;
    }
    EnsureUnique();
    T* d = Data(ptr_);
    uint32_t write = first_hit;
    for (uint32_t read = first_hit + 1; read < n; ++read) {
      if (!pred(static_cast<const T&>(d[read]))) {
        d[write++] = std::move(d[read]);
      }
    }
    std::destroy_n(d + write, n - write);
    ptr_->size = write;
    return static_cast<size_t>(n - write);
  }

  friend bool operator==(const CompactVec& a, const CompactVec& b)
    requires std::equality_comparable<T>
  {
    if (a.ptr_ == b.ptr_) {
      return true;
    }
    if (a.size() != b.size()) {
      return false;
    }
    return std::equal(a.cbegin(), a.cend(), b.cbegin());
  }

 private:
  struct Block {
    mutable std::atomic<uint32_t> refs{1};
    uint32_t size = 0;
    uint32_t cap = 0;
  };

  static constexpr size_t kAlign =
      alignof(Block) > alignof(T) ? alignof(Block) : alignof(T);
  static constexpr size_t kDataOffset =
      (sizeof(Block) + alignof(T) - 1) & ~(alignof(T) - 1);

  [[nodiscard]] static T* Data(Block* b) noexcept {
    return std::launder(
        reinterpret_cast<T*>(reinterpret_cast<std::byte*>(b) + kDataOffset));
  }
  [[nodiscard]] static const T* Data(const Block* b) noexcept {
    return std::launder(reinterpret_cast<const T*>(
        reinterpret_cast<const std::byte*>(b) + kDataOffset));
  }

  [[nodiscard]] static Block* Alloc(uint32_t cap) {
    void* mem = ::operator new(kDataOffset + size_t{cap} * sizeof(T),
                               std::align_val_t{kAlign});
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto* b = ::new (mem) Block{};
    b->cap = cap;
    return b;
  }

  static void Release(Block* b) noexcept {
    if (b != nullptr &&
        b->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      std::destroy_n(Data(b), b->size);
      b->~Block();
      ::operator delete(b, std::align_val_t{kAlign});
    }
  }

  [[nodiscard]] static constexpr uint32_t NextCap(uint32_t cur) noexcept {
    if (cur == 0) {
      return 4;
    }
    if (cur < 8) {
      return 8;
    }
    return cur + (cur >> 2U);
  }

  void CopyOrMoveConstruct(Block* dst_block, uint32_t n) {
    T* dst = Data(dst_block);
    if (ptr_->refs.load(std::memory_order_acquire) == 1) {
      std::uninitialized_move_n(Data(ptr_), n, dst);
    } else {
      std::uninitialized_copy_n(static_cast<const T*>(Data(ptr_)), n, dst);
    }
  }

  void EnsureUnique() {
    if (ptr_ == nullptr || ptr_->refs.load(std::memory_order_acquire) == 1) {
      return;
    }
    const uint32_t n = ptr_->size;
    if (n == 0) {
      Release(ptr_);
      ptr_ = nullptr;
      return;
    }
    Block* next = Alloc(n);
    std::uninitialized_copy_n(static_cast<const T*>(Data(ptr_)), n, Data(next));
    next->size = n;
    Release(ptr_);
    ptr_ = next;
  }

  void AssignSpan(std::span<const T> values) {
    if (values.empty()) {
      clear();
      return;
    }
    const auto n = static_cast<uint32_t>(values.size());
    if (ptr_ != nullptr && ptr_->refs.load(std::memory_order_acquire) == 1 &&
        ptr_->cap >= n &&
        (values.data() < Data(ptr_) || values.data() >= Data(ptr_) + ptr_->cap)) {
      std::destroy_n(Data(ptr_), ptr_->size);
      std::uninitialized_copy_n(values.data(), n, Data(ptr_));
      ptr_->size = n;
      return;
    }
    Block* next = Alloc(n);
    std::uninitialized_copy_n(values.data(), n, Data(next));
    next->size = n;
    Release(ptr_);
    ptr_ = next;
  }

  template <typename... Args>
  T& EmplaceBackImpl(Args&&... args) {
    if (ptr_ != nullptr && ptr_->refs.load(std::memory_order_acquire) == 1 &&
        ptr_->size < ptr_->cap) {
      T* slot = std::construct_at(Data(ptr_) + ptr_->size,
                                  std::forward<Args>(args)...);
      ++ptr_->size;
      return *slot;
    }
    const uint32_t n = ptr_ != nullptr ? ptr_->size : 0U;
    const uint32_t cur_cap =
        (ptr_ != nullptr && ptr_->refs.load(std::memory_order_acquire) == 1)
            ? ptr_->cap
            : n;
    Block* next = Alloc(std::max(n + 1U, NextCap(cur_cap)));
    T* new_data = Data(next);
    // Construct new element first so self-referential `v.push_back(v[i])` works
    std::construct_at(new_data + n, std::forward<Args>(args)...);
    try {
      if (n > 0) {
        CopyOrMoveConstruct(next, n);
      }
    } catch (...) {
      std::destroy_at(new_data + n);
      next->~Block();
      ::operator delete(next, std::align_val_t{kAlign});
      throw;
    }
    next->size = n + 1U;
    Release(ptr_);
    ptr_ = next;
    return new_data[n];
  }

  template <typename U>
  iterator InsertImpl(const_iterator pos, U&& value) {
    const uint32_t n = ptr_ != nullptr ? ptr_->size : 0U;
    const auto idx = static_cast<uint32_t>(pos != nullptr ? pos - cdata() : 0);
    assert(idx <= n);
    if (ptr_ != nullptr && ptr_->refs.load(std::memory_order_acquire) == 1 &&
        n < ptr_->cap) {
      T* d = Data(ptr_);
      T tmp(std::forward<U>(value));
      if (idx == n) {
        std::construct_at(d + n, std::move(tmp));
      } else {
        std::construct_at(d + n, std::move(d[n - 1]));
        for (uint32_t i = n - 1; i > idx; --i) {
          d[i] = std::move(d[i - 1]);
        }
        d[idx] = std::move(tmp);
      }
      ptr_->size = n + 1U;
      return d + idx;
    }
    const uint32_t cur_cap =
        (ptr_ != nullptr && ptr_->refs.load(std::memory_order_acquire) == 1)
            ? ptr_->cap
            : n;
    Block* next = Alloc(std::max(n + 1U, NextCap(cur_cap)));
    T* nd = Data(next);
    std::construct_at(nd + idx, std::forward<U>(value));
    if (n > 0) {
      const T* src = Data(ptr_);
      if (ptr_->refs.load(std::memory_order_acquire) == 1) {
        T* msrc = Data(ptr_);
        std::uninitialized_move_n(msrc, idx, nd);
        std::uninitialized_move_n(msrc + idx, n - idx, nd + idx + 1U);
      } else {
        std::uninitialized_copy_n(src, idx, nd);
        std::uninitialized_copy_n(src + idx, n - idx, nd + idx + 1U);
      }
    }
    next->size = n + 1U;
    Release(ptr_);
    ptr_ = next;
    return nd + idx;
  }

  Block* ptr_ = nullptr;
};

static_assert(sizeof(CompactVec<int>) == sizeof(void*));

// 1-byte-aligned short-string-optimized CoW string with lossless heap fallback.
// Strings up to `InlineCap` bytes live inline with zero heap allocation; longer
// strings spill into an atomic-refcounted heap slab with zero truncation.
template <size_t InlineCap>
class CompactString {
  static_assert(InlineCap >= sizeof(void*) && InlineCap < 255);

 public:
  constexpr CompactString() noexcept = default;
  // NOLINTNEXTLINE(google-explicit-constructor)
  CompactString(std::string_view value) { InitFrom(value); }
  // NOLINTNEXTLINE(google-explicit-constructor)
  CompactString(const std::string& value) { InitFrom(value); }
  // NOLINTNEXTLINE(google-explicit-constructor)
  CompactString(const char* value) {
    InitFrom(value != nullptr ? std::string_view(value) : std::string_view{});
  }

  CompactString(const CompactString& other) noexcept
      : tag_(other.tag_), buf_(other.buf_) {
    if (is_heap()) [[unlikely]] {
      LoadSlab()->refs.fetch_add(1, std::memory_order_relaxed);
    }
  }

  CompactString(CompactString&& other) noexcept
      : tag_(other.tag_), buf_(other.buf_) {
    other.tag_ = 0;
  }

  CompactString& operator=(const CompactString& other) noexcept {
    if (this == &other) {
      return *this;
    }
    if (other.is_heap()) [[unlikely]] {
      other.LoadSlab()->refs.fetch_add(1, std::memory_order_relaxed);
    }
    ReleaseIfHeap();
    tag_ = other.tag_;
    buf_ = other.buf_;
    return *this;
  }

  CompactString& operator=(CompactString&& other) noexcept {
    if (this == &other) {
      return *this;
    }
    ReleaseIfHeap();
    tag_ = other.tag_;
    buf_ = other.buf_;
    other.tag_ = 0;
    return *this;
  }

  CompactString& operator=(std::string_view value) {
    assign(value);
    return *this;
  }
  CompactString& operator=(const std::string& value) {
    assign(value);
    return *this;
  }
  CompactString& operator=(const char* value) {
    assign(value != nullptr ? std::string_view(value) : std::string_view{});
    return *this;
  }

  ~CompactString() { ReleaseIfHeap(); }

  void assign(std::string_view value) {
    CompactString tmp(value);
    *this = std::move(tmp);
  }

  [[nodiscard]] const char* data() const noexcept {
    if (is_heap()) [[unlikely]] {
      return SlabChars(LoadSlab());
    }
    return buf_.data();
  }
  [[nodiscard]] size_t size() const noexcept {
    if (is_heap()) [[unlikely]] {
      return LoadSlab()->len;
    }
    return tag_;
  }
  [[nodiscard]] size_t length() const noexcept { return size(); }
  [[nodiscard]] bool empty() const noexcept { return tag_ == 0; }

  [[nodiscard]] std::string_view view() const noexcept {
    if (is_heap()) [[unlikely]] {
      const HeapSlab* slab = LoadSlab();
      return {SlabChars(slab), slab->len};
    }
    return {buf_.data(), tag_};
  }
  // NOLINTNEXTLINE(google-explicit-constructor)
  operator std::string_view() const noexcept { return view(); }

  [[nodiscard]] const char* begin() const noexcept { return data(); }
  [[nodiscard]] const char* end() const noexcept { return data() + size(); }

  friend bool operator==(const CompactString& a,
                         const CompactString& b) noexcept {
    return a.view() == b.view();
  }
  friend bool operator==(const CompactString& a, std::string_view b) noexcept {
    return a.view() == b;
  }

 private:
  static constexpr uint8_t kHeapTag = 0xFF;

  struct HeapSlab {
    mutable std::atomic<uint32_t> refs{1};
    uint32_t len = 0;
  };

  [[nodiscard]] static char* SlabChars(HeapSlab* slab) noexcept {
    return reinterpret_cast<char*>(slab) + sizeof(HeapSlab);
  }
  [[nodiscard]] static const char* SlabChars(const HeapSlab* slab) noexcept {
    return reinterpret_cast<const char*>(slab) + sizeof(HeapSlab);
  }

  [[nodiscard]] constexpr bool is_heap() const noexcept {
    return tag_ == kHeapTag;
  }

  [[nodiscard]] HeapSlab* LoadSlab() const noexcept {
    HeapSlab* ptr = nullptr;
    std::memcpy(static_cast<void*>(&ptr), buf_.data(), sizeof(HeapSlab*));
    return ptr;
  }

  void StoreSlab(HeapSlab* ptr) noexcept {
    std::memcpy(buf_.data(), static_cast<const void*>(&ptr), sizeof(HeapSlab*));
  }

  void InitFrom(std::string_view value) {
    if (value.size() <= InlineCap) [[likely]] {
      tag_ = static_cast<uint8_t>(value.size());
      if (!value.empty()) {
        std::memcpy(buf_.data(), value.data(), value.size());
      }
      return;
    }
    const auto len = static_cast<uint32_t>(value.size());
    void* mem = ::operator new(sizeof(HeapSlab) + len);
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto* slab = ::new (mem) HeapSlab{};
    slab->len = len;
    std::memcpy(SlabChars(slab), value.data(), value.size());
    tag_ = kHeapTag;
    StoreSlab(slab);
  }

  void ReleaseIfHeap() noexcept {
    if (!is_heap()) [[likely]] {
      return;
    }
    HeapSlab* slab = LoadSlab();
    if (slab->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
      slab->~HeapSlab();
      ::operator delete(slab);
    }
  }

  uint8_t tag_ = 0;
  std::array<char, InlineCap> buf_{};
};

// 4-byte 2-byte-aligned lossless int64_t timestamp cell.
// Stores 0 and whole-second Unix timestamps in [2000-01-01+1s, 2068-01-19]
// inline with zero allocation; sub-second or out-of-range int64_t values spill
// losslessly to a lock-free-read refcounted pool cell.
class alignas(2) CompactUnixMillis {
 public:
  constexpr CompactUnixMillis() noexcept = default;
  // NOLINTNEXTLINE(google-explicit-constructor)
  CompactUnixMillis(int64_t ms) { InitFrom(ms); }

  CompactUnixMillis(const CompactUnixMillis& other) noexcept
      : bytes_(other.bytes_) {
    const uint32_t raw = Raw();
    if ((raw & 1U) != 0) [[unlikely]] {
      RetainPool(raw >> 1U);
    }
  }

  CompactUnixMillis(CompactUnixMillis&& other) noexcept : bytes_(other.bytes_) {
    other.bytes_ = {};
  }

  CompactUnixMillis& operator=(const CompactUnixMillis& other) noexcept {
    if (this == &other) {
      return *this;
    }
    const uint32_t new_raw = other.Raw();
    if ((new_raw & 1U) != 0) [[unlikely]] {
      RetainPool(new_raw >> 1U);
    }
    ReleaseIfPooled();
    bytes_ = other.bytes_;
    return *this;
  }

  CompactUnixMillis& operator=(CompactUnixMillis&& other) noexcept {
    if (this == &other) {
      return *this;
    }
    ReleaseIfPooled();
    bytes_ = other.bytes_;
    other.bytes_ = {};
    return *this;
  }

  CompactUnixMillis& operator=(int64_t ms) {
    CompactUnixMillis tmp(ms);
    *this = std::move(tmp);
    return *this;
  }

  ~CompactUnixMillis() { ReleaseIfPooled(); }

  [[nodiscard]] int64_t value() const noexcept {
    const uint32_t raw = Raw();
    if (raw == 0) {
      return 0;
    }
    if ((raw & 1U) == 0) [[likely]] {
      return (static_cast<int64_t>(raw >> 1U) + kEpoch2000Seconds) * 1000LL;
    }
    return ReadPool(raw >> 1U);
  }
  // NOLINTNEXTLINE(google-explicit-constructor)
  operator int64_t() const noexcept { return value(); }

  friend bool operator==(const CompactUnixMillis& a,
                         const CompactUnixMillis& b) noexcept {
    return a.value() == b.value();
  }
  friend auto operator<=>(const CompactUnixMillis& a,
                          const CompactUnixMillis& b) noexcept {
    return a.value() <=> b.value();
  }
  template <std::integral Int>
  friend bool operator==(const CompactUnixMillis& a, Int b) noexcept {
    return a.value() == static_cast<int64_t>(b);
  }
  template <std::integral Int>
  friend auto operator<=>(const CompactUnixMillis& a, Int b) noexcept {
    return a.value() <=> static_cast<int64_t>(b);
  }

 private:
  static constexpr int64_t kEpoch2000Seconds = 946684800LL;

  [[nodiscard]] constexpr uint32_t Raw() const noexcept {
    return std::bit_cast<uint32_t>(bytes_);
  }
  constexpr void SetRaw(uint32_t raw) noexcept {
    bytes_ = std::bit_cast<std::array<uint8_t, 4>>(raw);
  }

  void InitFrom(int64_t ms) {
    if (ms == 0) {
      return;
    }
    if ((ms % 1000LL) == 0) [[likely]] {
      const int64_t sec_off = (ms / 1000LL) - kEpoch2000Seconds;
      if (sec_off >= 1 && sec_off <= 0x7FFFFFFFLL) [[likely]] {
        SetRaw(static_cast<uint32_t>(sec_off) << 1U);
        return;
      }
    }
    SetRaw((AllocPool(ms) << 1U) | 1U);
  }

  void ReleaseIfPooled() noexcept {
    const uint32_t raw = Raw();
    if ((raw & 1U) != 0) [[unlikely]] {
      ReleasePool(raw >> 1U);
    }
  }

  [[nodiscard]] static uint32_t AllocPool(int64_t ms);
  static void RetainPool(uint32_t index) noexcept;
  static void ReleasePool(uint32_t index) noexcept;
  [[nodiscard]] static int64_t ReadPool(uint32_t index) noexcept;

  std::array<uint8_t, 4> bytes_{};
};

static_assert(sizeof(CompactUnixMillis) == 4 && alignof(CompactUnixMillis) == 2);

inline constexpr size_t kRecordNameLength = 13;
inline constexpr size_t kRecordTextLength = 255;
// sub_6CA2D0 copies the New Year card message into a 121-byte buffer
inline constexpr size_t kNewYearCardMessageLength = 121;
inline constexpr size_t kJournalLookLength = 1024;
inline constexpr size_t kMonsterLifeKeyLength = 64;
inline constexpr size_t kRewardGradeCount = 64;
// RedLeafFriendshipInfo::Decode 0x6B5910: 4 key/point pairs after 4 u32s
inline constexpr size_t kRedLeafFriendshipEntriesLength = 32;

using RecordName = util::FixedString<kRecordNameLength>;
using RecordText = util::FixedString<kRecordTextLength>;

// m_lTour: ZList<long>, ordered in the database by seq
struct Tour {
  uint16_t seq = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(seq, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mCoolTimeOver: ZMap<long, FILETIME>
struct CoolTimeOver {
  int32_t key = 0;
  int64_t ends_at = 0;

  LONEMS_COLUMNS(key, ends_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct ExpConsumeItem {
  int32_t item_id = 0;
  int32_t min_level = 0;
  int32_t max_level = 0;
  int64_t remain_exp = 0;

  LONEMS_COLUMNS(item_id, min_level, max_level, remain_exp)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +1986 (GMS only): Potion Pot, keyed by character id
struct PotionPot {
  int32_t unknown_value0 = 0;
  int32_t character_id = 0;
  int32_t max_value = 0;
  int32_t hp = 0;
  int32_t mp = 0;
  int64_t unknown_date_20 = 0;
  int64_t date_expire = 0;

  LONEMS_COLUMNS(unknown_value0, character_id, max_value, hp, mp,
                 unknown_date_20, date_expire)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct MonsterBattleMobInfo {
  uint16_t seq = 0;
  uint32_t mob_id = 0;
  uint32_t level = 0;
  uint32_t exp = 0;
  int32_t monster_ability1 = 0;
  int32_t monster_ability2 = 0;
  int32_t monster_ability3 = 0;
  uint8_t mob_type = 0;
  uint32_t main_character_id = 0;
  int32_t slot_index = 0;

  LONEMS_COLUMNS(seq, mob_id, level, exp, monster_ability1, monster_ability2,
                 monster_ability3, mob_type, main_character_id, slot_index)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// aMonsterBattleSkillID: ZArray<long>
struct MonsterBattleSkill {
  uint16_t seq = 0;
  int32_t skill_id = 0;

  LONEMS_COLUMNS(seq, skill_id)
};

// BagData::nBagItemID. The bag's items live in the tab's inventory
struct ItemBag {
  uint8_t inventory_type = 0;
  uint8_t bag_index = 0;
  int32_t bag_item_id = 0;

  LONEMS_COLUMNS(inventory_type, bag_index, bag_item_id)
};

// mConsumeItemLimit: ZMap<long, FILETIME>
struct ConsumeItemLimit {
  int32_t item_id = 0;
  int64_t limit_at = 0;

  LONEMS_COLUMNS(item_id, limit_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mCashItemCoolTime: ZMap<unsigned __int64, FILETIME>
struct CashItemCoolTime {
  int64_t key = 0;
  int64_t ends_at = 0;

  LONEMS_COLUMNS(key, ends_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_ItemPotSlot, where slot is the aItemPotSlot index (1-3)
struct ItemPotSlot {
  uint8_t slot = 0;
  uint32_t life_id = 0;
  uint8_t level = 0;
  uint8_t last_state = 0;
  int32_t satiety = 0;
  int32_t friendly = 0;
  int32_t remain_able_friendly = 0;
  int32_t remain_friendly_time = 0;
  uint8_t maximum_inc_level = 0;
  int32_t maximum_inc_satiety = 0;
  int64_t last_eat_at = 0;
  int64_t last_sleep_start_at = 0;
  int64_t last_dec_satiety_at = 0;
  int64_t consumed_last_at = 0;

  LONEMS_COLUMNS(slot, life_id, level, last_state, satiety, friendly,
                 remain_able_friendly, remain_friendly_time, maximum_inc_level,
                 maximum_inc_satiety, last_eat_at, last_sleep_start_at,
                 last_dec_satiety_at, consumed_last_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mSkillCooltime: remain in seconds, minutes for 10001075 (0xCF6E09)
struct SkillCooltime {
  int32_t skill_id = 0;
  int32_t remain = 0;

  LONEMS_COLUMNS(skill_id, remain)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mLinkedSkillLevelUp: std::map<long, long>, a u16 level on the wire
struct LinkedSkillLevelUp {
  int32_t skill_id = 0;
  int16_t level = 0;

  LONEMS_COLUMNS(skill_id, level)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3063 (GMS only): ZMap<ZXString, ZXString>
struct QuestRecordString {
  RecordText key;
  RecordText value;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct MiniGameRecord {
  int32_t game_id = 0;
  int32_t win = 0;
  int32_t draw = 0;
  int32_t lose = 0;
  int32_t score = 0;

  LONEMS_COLUMNS(game_id, win, draw, lose, score)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_CoupleRecord: one 33-byte DecodeBuffer
struct CoupleRecord {
  uint32_t pair_character_id = 0;
  RecordName pair_character_name;
  int64_t sn = 0;
  int64_t pair_sn = 0;

  LONEMS_COLUMNS(pair_character_id, pair_character_name, sn, pair_sn)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_FriendRecord: one 37-byte DecodeBuffer
struct FriendRecord {
  uint32_t pair_character_id = 0;
  RecordName pair_character_name;
  int64_t sn = 0;
  int64_t pair_sn = 0;
  int32_t friend_item_id = 0;

  LONEMS_COLUMNS(pair_character_id, pair_character_name, sn, pair_sn,
                 friend_item_id)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_MarriageRecord: one 48-byte DecodeBuffer
struct MarriageRecord {
  uint32_t marriage_no = 0;
  uint32_t groom_id = 0;
  uint32_t bride_id = 0;
  uint16_t status = 0;
  int32_t groom_item_id = 0;
  int32_t bride_item_id = 0;
  RecordName groom_name;
  RecordName bride_name;

  LONEMS_COLUMNS(marriage_no, groom_id, bride_id, status, groom_item_id,
                 bride_item_id, groom_name, bride_name)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// adwMapTransfer (0), Ex (1), Premium (2), GMS Hyper Teleport Rock (3)
struct MapTransfer {
  uint8_t list = 0;
  uint8_t slot = 0;
  uint32_t field_id = 0;

  LONEMS_COLUMNS(list, slot, field_id)
};

// The last fame this character gave a target, the client keeps none of it
struct FameRecord {
  uint32_t target_id = 0;
  int64_t given_at = 0;

  LONEMS_COLUMNS(target_id, given_at)
};

// GW_MonsterBookCard. The client adds 2380000 to card_id
struct MonsterBookCard {
  uint16_t card_id = 0;
  uint8_t count = 0;

  LONEMS_COLUMNS(card_id, count)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3007 (GMS only): activated Monster Book set ids (0xB18180)
struct MonsterBookSetActivation {
  uint16_t set_id = 0;

  LONEMS_COLUMNS(set_id)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// dword_1ADCFBC: record +44 of a familiar that never expires, in 2079
inline constexpr int64_t kFamiliarNoExpire = 150842304000000000;

// CharacterData +3031 (GMS only): 54-byte familiars (0x6B9590), by familiar id
struct FamiliarRecord {
  uint32_t unknown_value0 = 0;
  uint32_t familiar_id = 0;
  RecordName name;
  uint8_t unknown_flag_21 = 0;
  uint16_t max_vitality = 0;
  uint32_t fatigue = 0;
  int64_t last_inc_date = 0;
  int64_t unknown_date_36 = 0;
  int64_t date_expire = 0;
  uint16_t vitality = 0;

  LONEMS_COLUMNS(unknown_value0, familiar_id, name, unknown_flag_21,
                 max_vitality, fatigue, last_inc_date, unknown_date_36,
                 date_expire, vitality)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +2679 (GMS only): GW_NewYearCardRecord (0x6CA2D0, LP173)
struct NewYearCardRecord {
  uint16_t seq = 0;
  uint32_t sn = 0;
  uint32_t owner_character_id = 0;
  RecordName sender_name;
  uint8_t sender_discard = 0;
  int64_t date_sent = 0;
  uint32_t target_id = 0;
  RecordName target_name;
  uint8_t target_discard = 0;
  uint8_t target_received = 0;
  int64_t date_received = 0;
  util::FixedString<kNewYearCardMessageLength> content;

  LONEMS_COLUMNS(seq, sn, owner_character_id, sender_name, sender_discard,
                 date_sent, target_id, target_name, target_discard,
                 target_received, date_received, content)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_mJournalAvatarData: ZMap<long, AvatarLook>, look holds it encoded
struct JournalAvatar {
  int32_t key = 0;
  util::FixedBytes<kJournalLookLength> look;

  LONEMS_COLUMNS(key, look)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mSignAccountRecord: ZMap<unsigned long, int>
struct SignAccountRecord {
  uint32_t key = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3247 (GMS only): mQuestComplete format, read after it
struct SupplementalQuestComplete {
  uint16_t quest_id = 0;
  int64_t completed_at = 0;

  LONEMS_COLUMNS(quest_id, completed_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// BuyLimitData. GW_NpcShopBuyLimit groups them by npc_id
struct BuyLimitData {
  uint32_t npc_id = 0;
  uint16_t item_index = 0;
  int32_t item_id = 0;
  uint16_t count = 0;
  int64_t bought_at = 0;

  LONEMS_COLUMNS(npc_id, item_index, item_id, count, bought_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// aStealMemoryInfo[job_level][slot]
struct StealMemory {
  uint8_t job_level = 0;
  uint8_t slot = 0;
  int32_t skill_id = 0;

  LONEMS_COLUMNS(job_level, slot, skill_id)
};

// mStealSkillInfo: Impeccable Memory skill -> stolen skill
struct StealSkill {
  int32_t skill_id = 0;
  int32_t stolen_skill_id = 0;

  LONEMS_COLUMNS(skill_id, stolen_skill_id)
};

// GW_CharacterPotentialSkill, keyed by nPos
struct CharacterPotentialSkill {
  uint8_t pos = 0;
  int32_t skill_id = 0;
  uint8_t skill_level = 0;
  uint8_t grade = 0;

  LONEMS_COLUMNS(pos, skill_id, skill_level, grade)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct SoulCollection {
  int16_t page = 0;
  int32_t set_soul = 0;

  LONEMS_COLUMNS(page, set_soul)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// MONSTERLIFE_INVITEINFO under its string key
struct MonsterLifeInviteInfo {
  util::FixedString<kMonsterLifeKeyLength> key;
  uint32_t owner_account_id = 0;
  RecordName owner_name;
  util::FixedBytes<kRewardGradeCount> reward_grades;

  LONEMS_COLUMNS(key, owner_account_id, owner_name, reward_grades)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_mEntryRecord[key][entry] = value
struct EntryRecord {
  uint16_t key = 0;
  int32_t entry = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(key, entry, value)
};

// GW_Core in m_aCoreCircuit (slot_type 0) or m_aCoreInven (1)
struct Core {
  uint8_t slot_type = 0;
  uint16_t slot = 0;
  int32_t core_id = 0;
  int32_t left_count = 0;

  LONEMS_COLUMNS(slot_type, slot, core_id, left_count)
};

struct FarmMonster {
  uint16_t seq = 0;
  uint32_t monster_id = 0;
  int64_t potential_expire = 0;

  LONEMS_COLUMNS(seq, monster_id, potential_expire)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_mTextEquipInfo: std::map<long, ZXString>
struct TextEquipInfo {
  int32_t key = 0;
  RecordText text;

  LONEMS_COLUMNS(key, text)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_aVoyageLicense entry (sub_6B5860)
struct VoyageLicense {
  uint16_t seq = 0;
  uint8_t destination = 0;
  uint32_t voyage_count = 0;
  uint32_t unknown_value2 = 0;

  LONEMS_COLUMNS(seq, destination, voyage_count, unknown_value2)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_aVoyageRecord entry (sub_6B58E0): trade goods bought today
struct VoyageRecord {
  uint16_t seq = 0;
  uint32_t item_id = 0;
  uint32_t count = 0;
  int64_t recorded_at = 0;

  LONEMS_COLUMNS(seq, item_id, count, recorded_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3836 (GMS only): level-up present step -> coin (LP728)
struct LevelUpPresentCoin {
  uint16_t key = 0;
  uint16_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3836 (GMS only): level-up present step -> gift id (LP726)
struct LevelUpPresentGift {
  uint16_t key = 0;
  uint32_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3551 (GMS only): u16 pairs the client never reads
struct UnknownShortMap3551 {
  uint16_t key = 0;
  uint16_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CWvsContext::OnEventNameTag 0x168BDA0 reads 5 categories
inline constexpr size_t kEventNameTagCategoryCount = 5;
// CUIEventNameTag sub_EE7E60 only applies a state string of 10 digits
inline constexpr size_t kEventNameTagsPerCategory = 10;
// CUser::DrawNameTags sub_1426720 draws no tag for a category at -1
inline constexpr int8_t kNoEventNameTag = -1;

// CWvsContext +0x77EC / +0x77F0 per category, LP 283 (not CharacterData)
struct EventNameTag {
  uint8_t category = 0;
  util::FixedString<kEventNameTagsPerCategory> tag_states;
  int8_t active_tag = kNoEventNameTag;

  LONEMS_COLUMNS(category, tag_states, active_tag)
  void Encode(net::OutPacket& packet) const;
};

// CCashShop LoadWish_Done 0x5D87D0 and SetWish_Done 0x5DA040 read 10 u32
inline constexpr size_t kWishListCount = 10;

// CCashShop::m_nWishList: one commodity SN per slot (not CharacterData)
struct WishItem {
  uint8_t slot = 0;
  int32_t commodity_sn = 0;

  LONEMS_COLUMNS(slot, commodity_sn)
};

#define LONEMS_RECORD_MEMBER(Type, member, ...) CompactVec<Type> member;
#define LONEMS_RECORD_EMPTY_CHECK(Type, member, ...) && member.empty()

// Every list-shaped CharacterData record, one vector per database table
struct CharacterRecords {
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_RECORD_MEMBER)

  [[nodiscard]] bool Empty() const noexcept {
    // NOLINTNEXTLINE(readability-simplify-boolean-expr)
    return true LONEMS_CHARACTER_RECORD_TABLES(LONEMS_RECORD_EMPTY_CHECK);
  }
};

#undef LONEMS_RECORD_EMPTY_CHECK
#undef LONEMS_RECORD_MEMBER

static_assert(sizeof(CharacterRecords) == 42 * sizeof(void*));

[[nodiscard]] EventNameTag GetEventNameTag(const CharacterRecords& records,
                                           uint8_t category);

// GW_WildHunterInfo: nRidingType, nIdx and adwCapturedMob[5]
struct WildHunterInfo {
  uint8_t riding_type = 0;
  uint8_t captured_mob_index = 0;
  uint32_t captured_mob1 = 0;
  uint32_t captured_mob2 = 0;
  uint32_t captured_mob3 = 0;
  uint32_t captured_mob4 = 0;
  uint32_t captured_mob5 = 0;

  friend bool operator==(const WildHunterInfo&, const WildHunterInfo&) = default;
  LONEMS_COLUMNS(riding_type, captured_mob_index, captured_mob1, captured_mob2,
                 captured_mob3, captured_mob4, captured_mob5)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// MonsterBattle_MobSkillSlot: dwCharacterID and three BMSkillSlot
struct MonsterBattleMobSkillSlot {
  uint32_t character_id = 0;
  int32_t attack_skill_slot1 = 0;
  int32_t defence_skill_slot1 = 0;
  int32_t attack_skill_slot2 = 0;
  int32_t defence_skill_slot2 = 0;
  int32_t attack_skill_slot3 = 0;
  int32_t defence_skill_slot3 = 0;

  friend bool operator==(const MonsterBattleMobSkillSlot&,
                         const MonsterBattleMobSkillSlot&) = default;
  LONEMS_COLUMNS(character_id, attack_skill_slot1, defence_skill_slot1,
                 attack_skill_slot2, defence_skill_slot2, attack_skill_slot3,
                 defence_skill_slot3)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct MonsterBattleLadderUserInfo {
  int32_t world_id = 0;
  uint32_t account_id = 0;
  uint32_t character_id = 0;
  int32_t point = 0;
  int32_t win = 0;
  int32_t defeat = 0;
  int32_t draw = 0;
  int32_t count_battle = 0;
  int32_t count_pvp = 0;
  int64_t bp_update_at = 0;
  int64_t pvp_update_at = 0;
  int64_t register_at = 0;

  friend bool operator==(const MonsterBattleLadderUserInfo&,
                         const MonsterBattleLadderUserInfo&) = default;
  LONEMS_COLUMNS(world_id, account_id, character_id, point, win, defeat, draw,
                 count_battle, count_pvp, bp_update_at, pvp_update_at,
                 register_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct DressUpInfo {
  int32_t face = 0;
  int32_t hair = 0;
  int32_t clothe = 0;
  uint8_t skin = 0;
  int32_t mix_base_hair_color = 0;
  int32_t mix_add_hair_color = 0;
  int32_t mix_hair_base_prob = 0;

  friend bool operator==(const DressUpInfo&, const DressUpInfo&) = default;
  LONEMS_COLUMNS(face, hair, clothe, skin, mix_base_hair_color,
                 mix_add_hair_color, mix_hair_base_prob)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3672 (GMS only): Effect/BasicEff.img effect and damage skin
struct BasicEffDamageSkin {
  int32_t effect_on = 0;
  int32_t effect_serial = 0;
  int64_t unknown_effect_time = 0;
  CompactString<15> effect_name;
  int32_t damage_skin_id = 0;

  friend bool operator==(const BasicEffDamageSkin&,
                         const BasicEffDamageSkin&) = default;
  void Encode(net::OutPacket& packet) const;
  // CUserRemote::Init 0x1571810 reads it without the FILETIME
  void EncodeForRemote(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// FarmUserInfo (decoded fields, the rest is client UI state)
struct FarmUserInfo {
  RecordName farm_name;
  int32_t farm_point = 0;
  int32_t farm_level = 0;
  int32_t farm_exp = 0;
  int32_t deco_point = 0;
  int32_t farm_cash = 0;
  uint8_t farm_gender = 0;
  int32_t farm_theme = 0;
  int32_t slot_extend = 0;
  int32_t locker_slot_count = 0;

  friend bool operator==(const FarmUserInfo&, const FarmUserInfo&) = default;
  LONEMS_COLUMNS(farm_name, farm_point, farm_level, farm_exp, deco_point,
                 farm_cash, farm_gender, farm_theme, slot_extend,
                 locker_slot_count)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct FarmSubInfo {
  int32_t last_world_id = 0;
  int32_t status = 0;

  friend bool operator==(const FarmSubInfo&, const FarmSubInfo&) = default;
  LONEMS_COLUMNS(last_world_id, status)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct LikePoint {
  int32_t point = 0;
  int64_t inc_at = 0;
  int32_t season = 0;

  friend bool operator==(const LikePoint&, const LikePoint&) = default;
  LONEMS_COLUMNS(point, inc_at, season)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_pVoyageVessel (Commerci, sub_6B5890), has_vessel is the leading u8
struct VoyageVessel {
  uint8_t has_vessel = 0;
  uint8_t rank = 0;
  uint32_t level = 0;
  uint32_t exp = 0;
  uint32_t energy = 0;
  int64_t unknown_time = 0;

  friend bool operator==(const VoyageVessel&, const VoyageVessel&) = default;
  LONEMS_COLUMNS(has_vessel, rank, level, exp, energy, unknown_time)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +555 (GMS only): Core Aura (0x6B49A0, CUICoreAura) + a u8
struct CoreAura {
  int32_t unknown_value0 = 0;
  int32_t unknown_value1 = 0;
  int32_t unknown_value2 = 0;
  int32_t level = 0;
  int32_t unknown_value4 = 0;
  int32_t pad = 0;
  int32_t dex = 0;
  int32_t luk = 0;
  int32_t mad = 0;
  int32_t int_ = 0;
  int32_t str = 0;
  int32_t unknown_value11 = 0;
  int32_t stat_max = 0;
  int32_t unknown_value13 = 0;
  int32_t unknown_value14 = 0;
  int64_t date_expire = 0;
  uint8_t expire_extended = 0;
  uint8_t show_remain_time = 0;

  friend bool operator==(const CoreAura&, const CoreAura&) = default;
  LONEMS_COLUMNS(unknown_value0, unknown_value1, unknown_value2, level,
                 unknown_value4, pad, dex, luk, mad, int_, str, unknown_value11,
                 stat_max, unknown_value13, unknown_value14, date_expire,
                 expire_extended, show_remain_time)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CWvsContext::OnSetTamingMobInfo 0x16D54E0 and CUserRemote::Init +0xB56C
struct TamingMobInfo {
  int32_t level = 0;
  int32_t exp = 0;
  int32_t fatigue = 0;

  friend bool operator==(const TamingMobInfo&, const TamingMobInfo&) = default;
  LONEMS_COLUMNS(level, exp, fatigue)
};

// CharacterData +3295: Red Leaf friendship, 4 x (u32 mob id, u32 points)
struct RedLeafFriendshipInfo {
  uint32_t unknown_value0 = 0;
  int32_t unknown_value1 = 0;
  int32_t count = 0;
  int32_t unknown_value3 = 0;
  util::FixedBytes<kRedLeafFriendshipEntriesLength> entries;

  friend bool operator==(const RedLeafFriendshipInfo&,
                         const RedLeafFriendshipInfo&) = default;
  LONEMS_COLUMNS(unknown_value0, unknown_value1, count, unknown_value3, entries)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// Every single-valued CharacterData member not in characters, one row each
struct CharacterDataEx {
  uint8_t friend_max = 0;
  RecordName parent_character;
  int32_t pet_active_skill_cool_time1 = 0;
  int32_t pet_active_skill_cool_time2 = 0;
  int32_t pet_active_skill_cool_time3 = 0;
  int64_t equip_ext_expire = 0;
  int32_t monster_book_cover_id = 0;
  int32_t monster_book_selected_set_id = 0;
  int32_t honor_level = 0;
  int32_t honor_exp = 0;
  int32_t return_effect_used_item_id = 0;
  int32_t memorial_cube_item_id = 0;
  int32_t memorial_cube_equip_position = 0;
  uint8_t farm_online = 0;
  uint8_t monster_life_invite_reward_grade = 0;
  uint8_t unknown_3832 = 0;
  uint8_t monster_battle_ladder_user = 0;
  WildHunterInfo wild_hunter_info;
  MonsterBattleMobSkillSlot monster_battle_skill_slot;
  MonsterBattleLadderUserInfo monster_battle_ladder_info;
  DressUpInfo dress_up_info;
  BasicEffDamageSkin basic_eff_damage_skin;
  FarmUserInfo farm_user_info;
  FarmSubInfo farm_sub_info;
  LikePoint like_point;
  VoyageVessel voyage_vessel;
  CoreAura core_aura;
  RedLeafFriendshipInfo red_leaf_friendship;
  TamingMobInfo taming_mob_info;

  friend bool operator==(const CharacterDataEx&,
                         const CharacterDataEx&) = default;
};

// Sets seq on every list-ordered record to its index before a save
void RenumberRecords(CharacterRecords& records);

// mQuestComplete dates are YYMMDDHHMM numbers ("20%d", %04d%02d%02d%02d%02d)
[[nodiscard]] uint32_t EncodeQuestDate(int64_t unix_millis);
[[nodiscard]] int64_t DecodeQuestDate(uint32_t date);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_

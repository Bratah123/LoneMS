#ifndef LONEMS_UTIL_BUFFER_POOL_H_
#define LONEMS_UTIL_BUFFER_POOL_H_

#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace lonems::util {

// Leaves resized bytes uninitialized, so growing a buffer needs no memset
template <typename T>
class DefaultInitAllocator : public std::allocator<T> {
 public:
  using std::allocator<T>::allocator;

  template <typename U>
  void construct(U* pointer) noexcept {
    ::new (static_cast<void*>(pointer)) U;
  }
  template <typename U, typename... Args>
  void construct(U* pointer, Args&&... args) {
    std::construct_at(pointer, std::forward<Args>(args)...);
  }
};

using Buffer = std::vector<uint8_t, DefaultInitAllocator<uint8_t>>;

class BufferPool {
 public:
  static Buffer Acquire();
  static void Release(Buffer buffer);
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_BUFFER_POOL_H_

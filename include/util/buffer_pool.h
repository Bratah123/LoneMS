#ifndef LONEMS_UTIL_BUFFER_POOL_H_
#define LONEMS_UTIL_BUFFER_POOL_H_

#include <cstdint>
#include <vector>

namespace lonems::util {

using Buffer = std::vector<uint8_t>;

class BufferPool {
 public:
  static Buffer Acquire();
  static void Release(Buffer buffer);
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_BUFFER_POOL_H_

#include "util/buffer_pool.h"

#include <cstddef>
#include <mutex>
#include <utility>
#include <vector>

namespace lonems::util {
namespace {

constexpr size_t kInitialCapacity = 256;
constexpr size_t kMaxPooledCapacity = size_t{32} * 1024 + 64;
constexpr size_t kLocalLimit = 64;
constexpr size_t kTransferBatch = kLocalLimit / 2;
constexpr size_t kSharedByteLimit = size_t{32} * 1024 * 1024;

class SharedPool {
 public:
  void Give(std::vector<Buffer>& from, size_t count) {
    const std::scoped_lock lock(mutex_);
    while (count-- > 0 && !from.empty()) {
      const size_t capacity = from.back().capacity();
      if (pooled_bytes_ + capacity <= kSharedByteLimit) {
        pooled_bytes_ += capacity;
        buffers_.push_back(std::move(from.back()));
      }
      from.pop_back();
    }
  }

  void Take(std::vector<Buffer>& into, size_t count) {
    const std::scoped_lock lock(mutex_);
    while (count-- > 0 && !buffers_.empty()) {
      pooled_bytes_ -= buffers_.back().capacity();
      into.push_back(std::move(buffers_.back()));
      buffers_.pop_back();
    }
  }

 private:
  std::mutex mutex_;
  std::vector<Buffer> buffers_;
  size_t pooled_bytes_ = 0;
};

SharedPool& Shared() {
  static SharedPool pool;
  return pool;
}

// Trades batches with the shared pool so cross-thread frees get reused
class LocalCache {
 public:
  LocalCache() : shared_(Shared()) { buffers_.reserve(kLocalLimit); }
  // Frees its buffers: MinGW destroys the main thread's cache after Shared()
  ~LocalCache() = default;

  LocalCache(const LocalCache&) = delete;
  LocalCache& operator=(const LocalCache&) = delete;
  LocalCache(LocalCache&&) = delete;
  LocalCache& operator=(LocalCache&&) = delete;

  Buffer Acquire() {
    if (buffers_.empty()) {
      shared_.Take(buffers_, kTransferBatch);
    }
    if (buffers_.empty()) {
      Buffer buffer;
      buffer.reserve(kInitialCapacity);
      return buffer;
    }
    Buffer buffer = std::move(buffers_.back());
    buffers_.pop_back();
    return buffer;
  }

  void Release(Buffer buffer) {
    if (buffer.capacity() == 0 || buffer.capacity() > kMaxPooledCapacity) {
      return;
    }
    buffer.clear();
    if (buffers_.size() >= kLocalLimit) {
      shared_.Give(buffers_, kTransferBatch);
    }
    buffers_.push_back(std::move(buffer));
  }

 private:
  SharedPool& shared_;
  std::vector<Buffer> buffers_;
};

LocalCache& Local() {
  thread_local LocalCache cache;
  return cache;
}

}  // namespace

Buffer BufferPool::Acquire() { return Local().Acquire(); }

void BufferPool::Release(Buffer buffer) { Local().Release(std::move(buffer)); }

}  // namespace lonems::util

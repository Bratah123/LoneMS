#include "util/buffer_pool.h"

#include <cstddef>
#include <mutex>
#include <utility>
#include <vector>

namespace lonems::util {
namespace {

constexpr size_t kInitialCapacity = 256;
constexpr size_t kMaxPooledCapacity = 0x10000 + 64;
constexpr size_t kLocalLimit = 64;
constexpr size_t kTransferBatch = kLocalLimit / 2;
constexpr size_t kSharedLimit = 8192;

class SharedPool {
 public:
  void Give(std::vector<Buffer>& from, size_t count) {
    const std::scoped_lock lock(mutex_);
    while (count-- > 0 && !from.empty()) {
      if (buffers_.size() < kSharedLimit) {
        buffers_.push_back(std::move(from.back()));
      }
      from.pop_back();
    }
  }

  void Take(std::vector<Buffer>& into, size_t count) {
    const std::scoped_lock lock(mutex_);
    while (count-- > 0 && !buffers_.empty()) {
      into.push_back(std::move(buffers_.back()));
      buffers_.pop_back();
    }
  }

 private:
  std::mutex mutex_;
  std::vector<Buffer> buffers_;
};

SharedPool& Shared() {
  static SharedPool pool;
  return pool;
}

// Per-thread cache that trades half its buffers with the shared pool, so buffers freed on another thread still get reused.
class LocalCache {
 public:
  LocalCache() : shared_(Shared()) { buffers_.reserve(kLocalLimit); }
  ~LocalCache() { shared_.Give(buffers_, buffers_.size()); }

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

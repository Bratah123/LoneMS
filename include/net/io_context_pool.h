#ifndef LONEMS_NET_IO_CONTEXT_POOL_H_
#define LONEMS_NET_IO_CONTEXT_POOL_H_

#include <asio/executor_work_guard.hpp>
#include <asio/io_context.hpp>
#include <atomic>
#include <cstddef>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace lonems::net {

class IoContextPool {
 public:
  IoContextPool(std::string name, size_t size);
  ~IoContextPool();

  IoContextPool(const IoContextPool&) = delete;
  IoContextPool& operator=(const IoContextPool&) = delete;
  IoContextPool(IoContextPool&&) = delete;
  IoContextPool& operator=(IoContextPool&&) = delete;

  asio::io_context& Next();
  asio::io_context& Main() { return *contexts_.front(); }
  asio::io_context& At(size_t index) { return *contexts_[index]; }
  [[nodiscard]] const std::string& name() const { return name_; }
  [[nodiscard]] size_t size() const { return contexts_.size(); }

  void Start();
  void Stop();
  void Join();
  void Drain();
  // Waits two post hops on each running context; must not run on this pool
  void Fence();
  [[nodiscard]] bool started() const noexcept {
    return started_.load(std::memory_order_acquire);
  }

 private:
  void RunUntilStopped(asio::io_context& context) const;

  using WorkGuard = asio::executor_work_guard<asio::io_context::executor_type>;

  std::string name_;
  std::vector<std::unique_ptr<asio::io_context>> contexts_;
  std::vector<WorkGuard> work_guards_;
  std::vector<std::jthread> threads_;
  std::atomic<bool> started_ = false;
  std::atomic<size_t> next_ = 0;
};

}  // namespace lonems::net

#endif  // LONEMS_NET_IO_CONTEXT_POOL_H_

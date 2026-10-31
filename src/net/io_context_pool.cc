#include "net/io_context_pool.h"

#include <algorithm>
#include <asio/io_context.hpp>
#include <asio/post.hpp>
#include <cstddef>
#include <exception>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "util/log.h"

namespace lonems::net {

IoContextPool::IoContextPool(std::string name, size_t size)
    : name_(std::move(name)) {
  size = std::max<size_t>(size, 1);
  contexts_.reserve(size);
  work_guards_.reserve(size);
  for (size_t i = 0; i < size; ++i) {
    contexts_.push_back(std::make_unique<asio::io_context>(1));
    work_guards_.push_back(asio::make_work_guard(*contexts_.back()));
  }
}

IoContextPool::~IoContextPool() {
  Stop();
  Join();
}

asio::io_context& IoContextPool::Next() {
  return *contexts_[next_.fetch_add(1, std::memory_order_relaxed) %
                    contexts_.size()];
}

void IoContextPool::Start() {
  threads_.reserve(contexts_.size());
  for (const auto& context : contexts_) {
    threads_.emplace_back(
        [this, context = context.get()] { RunUntilStopped(*context); });
  }
  started_.store(true, std::memory_order_release);
}

void IoContextPool::RunUntilStopped(asio::io_context& context) const {
  for (;;) {
    try {
      context.run();
      return;
    } catch (const std::exception& error) {
      util::LogError("[{}] A handler threw and was skipped: {}", name_,
                     error.what());
    } catch (...) {
      util::LogError(
          "[{}] A handler threw an unknown exception and was "
          "skipped.",
          name_);
    }
  }
}

void IoContextPool::Stop() {
  work_guards_.clear();
  for (const auto& context : contexts_) {
    context->stop();
  }
}

void IoContextPool::Join() {
  threads_.clear();
  started_.store(false, std::memory_order_release);
}

void IoContextPool::Drain() {
  work_guards_.clear();
  Join();
}

void IoContextPool::Fence() {
  if (!started_.load(std::memory_order_acquire)) {
    return;
  }
  std::vector<std::future<void>> futures;
  futures.reserve(contexts_.size());
  for (const auto& context : contexts_) {
    if (context->stopped() ||
        context->get_executor().running_in_this_thread()) {
      continue;
    }
    auto done = std::make_shared<std::promise<void>>();
    futures.push_back(done->get_future());
    asio::post(*context,
               [ctx = context.get(), done = std::move(done)] mutable {
                 asio::post(*ctx, [done = std::move(done)] mutable {
                   done->set_value();
                 });
               });
  }
  for (std::future<void>& future : futures) {
    future.get();
  }
}

}  // namespace lonems::net

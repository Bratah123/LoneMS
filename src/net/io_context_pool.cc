#include "net/io_context_pool.h"

#include <algorithm>
#include <asio/io_context.hpp>
#include <cstddef>
#include <exception>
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

void IoContextPool::Join() { threads_.clear(); }

void IoContextPool::Drain() {
  work_guards_.clear();
  Join();
}

}  // namespace lonems::net

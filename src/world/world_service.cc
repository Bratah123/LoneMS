#include "world/world_service.h"

#include <asio/post.hpp>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <string_view>
#include <utility>

#include "util/load_gate.h"
#include "util/log.h"

namespace lonems::world {

WorldRequestGate::WorldRequestGate(asio::io_context& context,
                                   const std::string_view log_tag,
                                   const uint8_t world_id,
                                   const size_t max_queued,
                                   const size_t max_posted)
    : context_(context),
      log_tag_(log_tag),
      world_id_(world_id),
      max_posted_(max_posted),
      load_gate_(max_queued) {}

void WorldRequestGate::RunOrQueue(std::function<void()> request) {
  if (load_gate_.RunOrQueue(std::move(request)) ==
      util::LoadGateResult::kQueueFull) {
    util::LogWarn("{} World {} request dropped before the load.", log_tag_,
                  world_id_);
  }
}

void WorldRequestGate::Submit(std::function<void()> request) {
  asio::post(context_, [this, request = std::move(request)] mutable {
    RunOrQueue(std::move(request));
  });
}

void WorldRequestGate::SubmitClientRequest(std::function<void()> request) {
  if (posted_client_requests_.fetch_add(1, std::memory_order_relaxed) >=
      max_posted_) {
    posted_client_requests_.fetch_sub(1, std::memory_order_relaxed);
    return;
  }
  asio::post(context_, [this, request = std::move(request)] mutable {
    posted_client_requests_.fetch_sub(1, std::memory_order_relaxed);
    RunOrQueue(std::move(request));
  });
}

// A post made on the context's thread is queued behind the first hop
void WorldRequestGate::Drain() const {
  std::promise<void> drained;
  asio::post(context_, [this, &drained] {
    asio::post(context_, [&drained] { drained.set_value(); });
  });
  drained.get_future().wait();
}

}  // namespace lonems::world

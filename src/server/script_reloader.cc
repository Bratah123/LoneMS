#include "server/script_reloader.h"

#include <asio/post.hpp>
#include <exception>
#include <memory>
#include <utility>

#include "script/script_library.h"
#include "util/log.h"

namespace lonems::server {

ScriptReloader::ScriptReloader(script::ScriptLibrary& library)
    : library_(library),
      worker_guard_(asio::make_work_guard(worker_context_)),
      worker_([this] {
        while (true) {
          try {
            worker_context_.run();
            return;
          } catch (const std::exception& exception) {
            util::LogError("[Script] reload thread: {}", exception.what());
          }
        }
      }) {}

ScriptReloader::~ScriptReloader() {
  worker_guard_.reset();
  worker_context_.stop();
  if (worker_.joinable()) {
    worker_.join();
  }
}

void ScriptReloader::Subscribe(asio::io_context& context, Publish publish) {
  subscribers_.push_back({.context = &context, .publish = std::move(publish)});
}

void ScriptReloader::Reload(asio::io_context& reply_context, ReloadDone done) {
  asio::post(worker_context_, [this, &reply_context,
                               done = std::move(done)] mutable {
    auto result = std::make_shared<script::ScriptLoadResult>(library_.Load());
    if (result->errors.empty()) {
      for (const Subscriber& subscriber : subscribers_) {
        asio::post(*subscriber.context,
                   [publish = subscriber.publish, snapshot = result->snapshot] {
                     publish(snapshot);
                   });
      }
    }
    asio::post(reply_context,
               [result, done = std::move(done)] mutable { done(*result); });
  });
}

}  // namespace lonems::server

#include "server/field_data_library.h"

#include <asio/post.hpp>
#include <cstdint>
#include <exception>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

#include "game/field/field_data.h"
#include "util/log.h"

namespace lonems::server {

FieldDataLibrary::FieldDataLibrary(std::filesystem::path root)
    : root_(std::move(root)),
      current_(std::make_shared<const game::field::FieldDataInfo>()),
      worker_guard_(asio::make_work_guard(worker_context_)),
      worker_([this] {
        while (true) {
          try {
            worker_context_.run();
            return;
          } catch (const std::exception& exception) {
            util::LogError("[Field] field data thread: {}", exception.what());
          }
        }
      }) {}

FieldDataLibrary::~FieldDataLibrary() {
  worker_guard_.reset();
  worker_context_.stop();
  if (worker_.joinable()) {
    worker_.join();
  }
}

game::field::FieldDataLoadResult FieldDataLibrary::Load() {
  game::field::FieldDataLoadResult result =
      game::field::LoadFieldDataInfo(root_);
  if (result.errors.empty()) {
    const std::scoped_lock lock(mutex_);
    current_ = result.info;
  }
  return result;
}

std::shared_ptr<const game::field::FieldDataInfo> FieldDataLibrary::current()
    const {
  const std::scoped_lock lock(mutex_);
  return current_;
}

void FieldDataLibrary::Subscribe(asio::io_context& context, Publish publish) {
  subscribers_.push_back({.context = &context, .publish = std::move(publish)});
}

void FieldDataLibrary::Finish(FieldDataReloadResult result,
                              asio::io_context& reply_context,
                              ReloadDone done) {
  auto shared =
      std::make_shared<const FieldDataReloadResult>(std::move(result));
  if (shared->ok()) {
    {
      const std::scoped_lock lock(mutex_);
      current_ = shared->load.info;
    }
    for (const Subscriber& subscriber : subscribers_) {
      asio::post(*subscriber.context,
                 [publish = subscriber.publish, info = shared->load.info] {
                   publish(info);
                 });
    }
  }
  asio::post(reply_context,
             [shared, done = std::move(done)] mutable { done(*shared); });
}

void FieldDataLibrary::LoadEdited(
    const int32_t field_id,
    const std::expected<std::optional<std::string>, std::string>& before,
    asio::io_context& reply_context, ReloadDone done) {
  FieldDataReloadResult result;
  if (!before) {
    result.edit_error = before.error();
    Finish(std::move(result), reply_context, std::move(done));
    return;
  }
  result.load = game::field::LoadFieldDataInfo(root_);
  if (!result.load.errors.empty()) {
    game::field::RestoreFieldData(root_, field_id, *before);
  }
  Finish(std::move(result), reply_context, std::move(done));
}

void FieldDataLibrary::Reload(asio::io_context& reply_context,
                              ReloadDone done) {
  asio::post(worker_context_,
             [this, &reply_context, done = std::move(done)] mutable {
               FieldDataReloadResult result;
               result.load = game::field::LoadFieldDataInfo(root_);
               Finish(std::move(result), reply_context, std::move(done));
             });
}

void FieldDataLibrary::AddNpc(const int32_t field_id,
                              const game::field::FieldNpcEntry entry,
                              asio::io_context& reply_context,
                              ReloadDone done) {
  asio::post(worker_context_, [this, field_id, entry, &reply_context,
                               done = std::move(done)] mutable {
    LoadEdited(field_id, game::field::AppendFieldNpc(root_, field_id, entry),
               reply_context, std::move(done));
  });
}

void FieldDataLibrary::RemoveNpc(const int32_t field_id,
                                 game::field::FieldNpcPlacement placement,
                                 asio::io_context& reply_context,
                                 ReloadDone done) {
  asio::post(worker_context_, [this, field_id, placement, &reply_context,
                               done = std::move(done)] mutable {
    LoadEdited(field_id,
               game::field::RemoveFieldNpc(root_, field_id, placement),
               reply_context, std::move(done));
  });
}

}  // namespace lonems::server

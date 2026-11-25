#ifndef LONEMS_SERVER_DATA_LIBRARY_H_
#define LONEMS_SERVER_DATA_LIBRARY_H_

#include <asio/executor_work_guard.hpp>
#include <asio/io_context.hpp>
#include <asio/post.hpp>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "server/data_library_fwd.h"

namespace lonems::server {

// A task's exception is logged as "<label>: <what>" and the thread runs on
class LibraryWorker {
 public:
  explicit LibraryWorker(std::string_view label);
  ~LibraryWorker();
  LibraryWorker(const LibraryWorker&) = delete;
  LibraryWorker& operator=(const LibraryWorker&) = delete;
  LibraryWorker(LibraryWorker&&) = delete;
  LibraryWorker& operator=(LibraryWorker&&) = delete;

  template <typename Task>
  void Post(Task&& task) {
    asio::post(context_, std::forward<Task>(task));
  }

  // Drops the queued tasks and joins. Idempotent
  void Stop();

 private:
  std::string label_;
  asio::io_context context_;
  asio::executor_work_guard<asio::io_context::executor_type> guard_;
  std::thread thread_;
};

template <typename Snapshot>
class SnapshotSubscribers {
 public:
  using Publish = std::function<void(std::shared_ptr<const Snapshot>)>;

  void Add(asio::io_context& context, Publish publish) {
    subscribers_.push_back(
        {.context = &context, .publish = std::move(publish)});
  }

  void PostToAll(const std::shared_ptr<const Snapshot>& snapshot) const {
    for (const Subscriber& subscriber : subscribers_) {
      asio::post(*subscriber.context, [publish = subscriber.publish, snapshot] {
        publish(snapshot);
      });
    }
  }

 private:
  struct Subscriber {
    asio::io_context* context = nullptr;
    Publish publish;
  };

  std::vector<Subscriber> subscribers_;
};

// Traits has Info, LoadResult, kThreadLabel and a static Load(root)
template <typename Traits>
class DataLibrary {
 public:
  using Info = Traits::Info;
  using LoadResult = Traits::LoadResult;
  using Publish = SnapshotSubscribers<Info>::Publish;
  using ReloadDone = std::move_only_function<void(const LoadResult&)>;

  explicit DataLibrary(std::filesystem::path root)
      : root_(std::move(root)),
        current_(std::make_shared<const Info>()),
        worker_(Traits::kThreadLabel) {}
  ~DataLibrary() = default;
  DataLibrary(const DataLibrary&) = delete;
  DataLibrary& operator=(const DataLibrary&) = delete;
  DataLibrary(DataLibrary&&) = delete;
  DataLibrary& operator=(DataLibrary&&) = delete;

  [[nodiscard]] const std::filesystem::path& root() const { return root_; }

  // Startup, on the caller's thread. Keeps the snapshot only without errors
  [[nodiscard]] LoadResult Load() {
    LoadResult result = Traits::Load(root_);
    if (result.errors.empty()) {
      const std::scoped_lock lock(mutex_);
      current_ = result.info;
    }
    return result;
  }

  [[nodiscard]] std::shared_ptr<const Info> current() const {
    const std::scoped_lock lock(mutex_);
    return current_;
  }

  // Only before any Reload. Each publish is posted to its context
  void Subscribe(asio::io_context& context, Publish publish) {
    subscribers_.Add(context, std::move(publish));
  }

  // Reads the files on the library thread. A failed reload changes nothing
  void Reload(asio::io_context& reply_context, ReloadDone done) {
    worker_.Post([this, &reply_context, done = std::move(done)] mutable {
      const auto result = std::make_shared<LoadResult>(Traits::Load(root_));
      if (result->errors.empty()) {
        PublishSnapshot(result->info);
      }
      asio::post(reply_context,
                 [result, done = std::move(done)] mutable { done(*result); });
    });
  }

 protected:
  [[nodiscard]] LibraryWorker& worker() { return worker_; }

  // On the library thread: makes info current and posts it to every context
  void PublishSnapshot(const std::shared_ptr<const Info>& info) {
    {
      const std::scoped_lock lock(mutex_);
      current_ = info;
    }
    subscribers_.PostToAll(info);
  }

 private:
  std::filesystem::path root_;
  mutable std::mutex mutex_;
  std::shared_ptr<const Info> current_;
  SnapshotSubscribers<Info> subscribers_;
  // Last, so it joins before the members its tasks use are destroyed
  LibraryWorker worker_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_DATA_LIBRARY_H_

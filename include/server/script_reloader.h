#ifndef LONEMS_SERVER_SCRIPT_RELOADER_H_
#define LONEMS_SERVER_SCRIPT_RELOADER_H_

#include <asio/io_context.hpp>
#include <filesystem>
#include <functional>

#include "script/script_library.h"
#include "server/data_library.h"

namespace lonems::server {

// Recompiles the scripts off the game threads and publishes them per channel
class ScriptReloader {
 public:
  using Publish = SnapshotSubscribers<script::ScriptSnapshot>::Publish;
  using ReloadDone =
      std::move_only_function<void(const script::ScriptLoadResult&)>;

  explicit ScriptReloader(script::ScriptLibrary& library);
  ~ScriptReloader();
  ScriptReloader(const ScriptReloader&) = delete;
  ScriptReloader& operator=(const ScriptReloader&) = delete;
  ScriptReloader(ScriptReloader&&) = delete;
  ScriptReloader& operator=(ScriptReloader&&) = delete;

  [[nodiscard]] const std::filesystem::path& root() const {
    return library_.root();
  }

  // Only before any Reload. Each publish is posted to its context
  void Subscribe(asio::io_context& context, Publish publish);

  // A reload with a compile error publishes nothing
  void Reload(asio::io_context& reply_context, ReloadDone done);

 private:
  script::ScriptLibrary& library_;
  SnapshotSubscribers<script::ScriptSnapshot> subscribers_;
  // Last, so it joins before the members its tasks use are destroyed
  LibraryWorker worker_{"[Script] reload thread"};
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_SCRIPT_RELOADER_H_

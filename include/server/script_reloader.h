#ifndef LONEMS_SERVER_SCRIPT_RELOADER_H_
#define LONEMS_SERVER_SCRIPT_RELOADER_H_

#include <asio/executor_work_guard.hpp>
#include <asio/io_context.hpp>
#include <filesystem>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

#include "script/script_library.h"

namespace lonems::server {

// Recompiles the scripts off the game threads and publishes them per channel
class ScriptReloader {
 public:
  using Publish =
      std::function<void(std::shared_ptr<const script::ScriptSnapshot>)>;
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
  struct Subscriber {
    asio::io_context* context = nullptr;
    Publish publish;
  };

  script::ScriptLibrary& library_;
  std::vector<Subscriber> subscribers_;
  asio::io_context worker_context_;
  asio::executor_work_guard<asio::io_context::executor_type> worker_guard_;
  std::thread worker_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_SCRIPT_RELOADER_H_

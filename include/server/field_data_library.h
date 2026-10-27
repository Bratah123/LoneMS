#ifndef LONEMS_SERVER_FIELD_DATA_LIBRARY_H_
#define LONEMS_SERVER_FIELD_DATA_LIBRARY_H_

#include <asio/executor_work_guard.hpp>
#include <asio/io_context.hpp>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "game/field/field_data.h"

namespace lonems::server {

// What a reload or a !npc edit did. edit_error is set when no file changed
struct FieldDataReloadResult {
  game::field::FieldDataLoadResult load;
  std::string edit_error;

  [[nodiscard]] bool ok() const {
    return edit_error.empty() && load.errors.empty();
  }
};

// Loads, edits (!npc) and reloads the field files off the game threads
class FieldDataLibrary {
 public:
  using Publish =
      std::function<void(std::shared_ptr<const game::field::FieldDataInfo>)>;
  using ReloadDone =
      std::move_only_function<void(const FieldDataReloadResult&)>;

  explicit FieldDataLibrary(std::filesystem::path root);
  ~FieldDataLibrary();
  FieldDataLibrary(const FieldDataLibrary&) = delete;
  FieldDataLibrary& operator=(const FieldDataLibrary&) = delete;
  FieldDataLibrary(FieldDataLibrary&&) = delete;
  FieldDataLibrary& operator=(FieldDataLibrary&&) = delete;

  [[nodiscard]] const std::filesystem::path& root() const { return root_; }

  // Startup, on the caller's thread. Keeps the snapshot only without errors
  [[nodiscard]] game::field::FieldDataLoadResult Load();
  [[nodiscard]] std::shared_ptr<const game::field::FieldDataInfo> current()
      const;

  // Only before any Reload. Each publish is posted to its context
  void Subscribe(asio::io_context& context, Publish publish);

  // Reads the files on the library thread. A failed reload changes nothing
  void Reload(asio::io_context& reply_context, ReloadDone done);
  // Appends an [[npc]], then reloads. A file that fails to load is put back
  void AddNpc(int32_t field_id, game::field::FieldNpcEntry entry,
              asio::io_context& reply_context, ReloadDone done);
  // Removes the [[npc]] the placement came from, then reloads
  void RemoveNpc(int32_t field_id, game::field::FieldNpcPlacement placement,
                 asio::io_context& reply_context, ReloadDone done);

 private:
  struct Subscriber {
    asio::io_context* context = nullptr;
    Publish publish;
  };

  // On the library thread: publishes a loaded result, then replies
  void Finish(FieldDataReloadResult result, asio::io_context& reply_context,
              ReloadDone done);
  // After a file edit: loads, and puts the file back when that fails
  void LoadEdited(
      int32_t field_id,
      const std::expected<std::optional<std::string>, std::string>& before,
      asio::io_context& reply_context, ReloadDone done);

  std::filesystem::path root_;
  mutable std::mutex mutex_;
  std::shared_ptr<const game::field::FieldDataInfo> current_;
  std::vector<Subscriber> subscribers_;
  asio::io_context worker_context_;
  asio::executor_work_guard<asio::io_context::executor_type> worker_guard_;
  std::thread worker_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_FIELD_DATA_LIBRARY_H_

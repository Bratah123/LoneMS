#ifndef LONEMS_SERVER_FIELD_DATA_LIBRARY_H_
#define LONEMS_SERVER_FIELD_DATA_LIBRARY_H_

#include <asio/io_context.hpp>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "game/field/field_data.h"
#include "server/data_library.h"

namespace lonems::server {

// What a reload or a !npc edit did. edit_error is set when no file changed
struct FieldDataReloadResult {
  game::field::FieldDataLoadResult load;
  std::string edit_error;

  [[nodiscard]] bool ok() const {
    return edit_error.empty() && load.errors.empty();
  }
};

struct FieldDataLibraryTraits {
  using Info = game::field::FieldDataInfo;
  using LoadResult = game::field::FieldDataLoadResult;
  static constexpr std::string_view kThreadLabel = "[Field] field data thread";

  [[nodiscard]] static LoadResult Load(const std::filesystem::path& root);
};

extern template class DataLibrary<FieldDataLibraryTraits>;

// Loads, edits (!npc) and reloads the field files off the game threads
class FieldDataLibrary : private DataLibrary<FieldDataLibraryTraits> {
 public:
  using DataLibrary::Publish;
  using ReloadDone =
      std::move_only_function<void(const FieldDataReloadResult&)>;

  using DataLibrary::DataLibrary;
  ~FieldDataLibrary();
  FieldDataLibrary(const FieldDataLibrary&) = delete;
  FieldDataLibrary& operator=(const FieldDataLibrary&) = delete;
  FieldDataLibrary(FieldDataLibrary&&) = delete;
  FieldDataLibrary& operator=(FieldDataLibrary&&) = delete;

  using DataLibrary::current;
  using DataLibrary::Load;
  using DataLibrary::root;
  using DataLibrary::Subscribe;

  // Reads the files on the library thread. A failed reload changes nothing
  void Reload(asio::io_context& reply_context, ReloadDone done);
  // Appends an [[npc]], then reloads. A file that fails to load is put back
  void AddNpc(int32_t field_id, game::field::FieldNpcEntry entry,
              asio::io_context& reply_context, ReloadDone done);
  // Removes the [[npc]] the placement came from, then reloads
  void RemoveNpc(int32_t field_id, game::field::FieldNpcPlacement placement,
                 asio::io_context& reply_context, ReloadDone done);

 private:
  // On the library thread: publishes a loaded result, then replies
  void Finish(FieldDataReloadResult result, asio::io_context& reply_context,
              ReloadDone done);
  // After a file edit: loads, and puts the file back when that fails
  void LoadEdited(
      int32_t field_id,
      const std::expected<std::optional<std::string>, std::string>& before,
      asio::io_context& reply_context, ReloadDone done);
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_FIELD_DATA_LIBRARY_H_

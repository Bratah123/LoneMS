#include "server/field_data_library.h"

#include <asio/post.hpp>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "game/field/field_data.h"
#include "server/data_library.h"

namespace lonems::server {

FieldDataLibraryTraits::LoadResult FieldDataLibraryTraits::Load(
    const std::filesystem::path& root) {
  return game::field::LoadFieldDataInfo(root);
}

template class DataLibrary<FieldDataLibraryTraits>;

// The edit tasks call FieldDataLibrary members, so they must stop first
FieldDataLibrary::~FieldDataLibrary() { worker().Stop(); }

void FieldDataLibrary::Finish(FieldDataReloadResult result,
                              asio::io_context& reply_context,
                              ReloadDone done) {
  const auto shared =
      std::make_shared<const FieldDataReloadResult>(std::move(result));
  if (shared->ok()) {
    PublishSnapshot(shared->load.info);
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
  result.load = game::field::LoadFieldDataInfo(root());
  if (!result.load.errors.empty()) {
    game::field::RestoreFieldData(root(), field_id, *before);
  }
  Finish(std::move(result), reply_context, std::move(done));
}

void FieldDataLibrary::Reload(asio::io_context& reply_context,
                              ReloadDone done) {
  worker().Post([this, &reply_context, done = std::move(done)] mutable {
    FieldDataReloadResult result;
    result.load = game::field::LoadFieldDataInfo(root());
    Finish(std::move(result), reply_context, std::move(done));
  });
}

void FieldDataLibrary::AddNpc(const int32_t field_id,
                              const game::field::FieldNpcEntry entry,
                              asio::io_context& reply_context,
                              ReloadDone done) {
  worker().Post([this, field_id, entry, &reply_context,
                 done = std::move(done)] mutable {
    LoadEdited(field_id, game::field::AppendFieldNpc(root(), field_id, entry),
               reply_context, std::move(done));
  });
}

void FieldDataLibrary::RemoveNpc(const int32_t field_id,
                                 game::field::FieldNpcPlacement placement,
                                 asio::io_context& reply_context,
                                 ReloadDone done) {
  worker().Post([this, field_id, placement, &reply_context,
                 done = std::move(done)] mutable {
    LoadEdited(field_id,
               game::field::RemoveFieldNpc(root(), field_id, placement),
               reply_context, std::move(done));
  });
}

}  // namespace lonems::server

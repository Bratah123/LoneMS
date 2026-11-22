#ifndef LONEMS_SERVER_GACHAPON_LIBRARY_H_
#define LONEMS_SERVER_GACHAPON_LIBRARY_H_

#include <filesystem>
#include <string_view>

#include "game/gachapon/gachapon.h"
#include "server/data_library.h"

namespace lonems::server {

struct GachaponLibraryTraits {
  using Info = game::gachapon::GachaponInfo;
  using LoadResult = game::gachapon::GachaponLoadResult;
  static constexpr std::string_view kThreadLabel = "[Gachapon] reload thread";

  [[nodiscard]] static LoadResult Load(const std::filesystem::path& root);
};

extern template class DataLibrary<GachaponLibraryTraits>;
using GachaponLibrary = DataLibrary<GachaponLibraryTraits>;

}  // namespace lonems::server

#endif  // LONEMS_SERVER_GACHAPON_LIBRARY_H_

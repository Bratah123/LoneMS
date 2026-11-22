#include "server/gachapon_library.h"

#include <filesystem>

#include "game/gachapon/gachapon.h"
#include "server/data_library.h"

namespace lonems::server {

GachaponLibraryTraits::LoadResult GachaponLibraryTraits::Load(
    const std::filesystem::path& root) {
  return game::gachapon::LoadGachaponInfo(root);
}

template class DataLibrary<GachaponLibraryTraits>;

}  // namespace lonems::server

#include "server/alba_reward_library.h"

#include <filesystem>

#include "game/alba/alba.h"
#include "server/data_library.h"

namespace lonems::server {

AlbaRewardLibraryTraits::LoadResult AlbaRewardLibraryTraits::Load(
    const std::filesystem::path& root) {
  return game::alba::LoadAlbaRewardTable(root);
}

template class DataLibrary<AlbaRewardLibraryTraits>;

}  // namespace lonems::server

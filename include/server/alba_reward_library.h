#ifndef LONEMS_SERVER_ALBA_REWARD_LIBRARY_H_
#define LONEMS_SERVER_ALBA_REWARD_LIBRARY_H_

#include <filesystem>
#include <string_view>

#include "game/alba/alba.h"
#include "server/data_library.h"

namespace lonems::server {

struct AlbaRewardLibraryTraits {
  using Info = game::alba::AlbaRewardTable;
  using LoadResult = game::alba::AlbaRewardLoadResult;
  static constexpr std::string_view kThreadLabel = "[Alba] reload thread";

  [[nodiscard]] static LoadResult Load(const std::filesystem::path& root);
};

using AlbaRewardLibrary = DataLibrary<AlbaRewardLibraryTraits>;

extern template class DataLibrary<AlbaRewardLibraryTraits>;

}  // namespace lonems::server

#endif  // LONEMS_SERVER_ALBA_REWARD_LIBRARY_H_

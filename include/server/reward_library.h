#ifndef LONEMS_SERVER_REWARD_LIBRARY_H_
#define LONEMS_SERVER_REWARD_LIBRARY_H_

#include <filesystem>
#include <string_view>

#include "game/reward/reward.h"
#include "server/data_library.h"

namespace lonems::server {

struct RewardLibraryTraits {
  using Info = game::reward::RewardInfo;
  using LoadResult = game::reward::RewardLoadResult;
  static constexpr std::string_view kThreadLabel = "[Reward] reload thread";

  [[nodiscard]] static LoadResult Load(const std::filesystem::path& root);
};

extern template class DataLibrary<RewardLibraryTraits>;
using RewardLibrary = DataLibrary<RewardLibraryTraits>;

}  // namespace lonems::server

#endif  // LONEMS_SERVER_REWARD_LIBRARY_H_

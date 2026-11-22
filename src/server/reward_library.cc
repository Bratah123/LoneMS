#include "server/reward_library.h"

#include <filesystem>

#include "game/reward/reward.h"
#include "server/data_library.h"

namespace lonems::server {

RewardLibraryTraits::LoadResult RewardLibraryTraits::Load(
    const std::filesystem::path& root) {
  return game::reward::LoadRewardInfo(root);
}

template class DataLibrary<RewardLibraryTraits>;

}  // namespace lonems::server

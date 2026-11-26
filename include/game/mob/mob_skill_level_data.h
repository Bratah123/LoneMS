#ifndef LONEMS_GAME_MOB_MOB_SKILL_LEVEL_DATA_H_
#define LONEMS_GAME_MOB_MOB_SKILL_LEVEL_DATA_H_

#include <cstddef>
#include <filesystem>
#include <vector>

#include "util/load_error.h"

namespace lonems::wz {
class SkillInfo;
}

namespace lonems::game::mob {

struct MobSkillLevelLoadResult {
  size_t level_count = 0;
  std::vector<util::LoadError> errors;
};

[[nodiscard]] std::filesystem::path MobSkillLevelPathFromEnvironment();

// Startup only, before the first mob skill lookup caches the levels
[[nodiscard]] MobSkillLevelLoadResult LoadMobSkillLevelData(
    const std::filesystem::path& path, wz::SkillInfo& skills);

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_MOB_SKILL_LEVEL_DATA_H_

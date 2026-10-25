#ifndef LONEMS_WZ_GAME_DATA_H_
#define LONEMS_WZ_GAME_DATA_H_

#include <filesystem>

#include "wz/skill_info.h"

namespace lonems::wz {

struct WzConfig {
  std::filesystem::path source_dir;
  std::filesystem::path cache_dir;

  [[nodiscard]] static WzConfig FromEnvironment();
};

// Everything the server reads from WZ, loaded once before any server thread
// starts and immutable afterwards, so every thread may read it without locks.
class GameData {
 public:
  explicit GameData(const WzConfig& config);
  ~GameData();

  GameData(const GameData&) = delete;
  GameData& operator=(const GameData&) = delete;
  GameData(GameData&&) = delete;
  GameData& operator=(GameData&&) = delete;

  [[nodiscard]] static const GameData& Get();

  [[nodiscard]] const SkillInfo& skill_info() const { return skill_info_; }

 private:
  SkillInfo skill_info_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_GAME_DATA_H_

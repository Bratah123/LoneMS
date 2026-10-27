#ifndef LONEMS_GAME_SKILL_INSTANCE_TABLE_H_
#define LONEMS_GAME_SKILL_INSTANCE_TABLE_H_

#include <cstdint>
#include <string_view>

namespace lonems::game::skill {

// sub_1720830 0x1720830 prefetches it. Wide string at 0x1B09608
inline constexpr std::string_view kHyperTable = "hyper";
// sub_CE1F60 0xCE1F60 asks it for Beast Tamer. Wide string at 0x1B09614
inline constexpr std::string_view kHyperShamanTable = "hyper_shaman";

// KMST HYPER_SKILL_START_LEVEL. The first level sub_CE1F60 counts
inline constexpr int32_t kHyperSkillStartLevel = 140;
// KMST HYPER_SKILL_END_LEVEL. The last row sub_1720830 prefetches
inline constexpr int32_t kHyperSkillEndLevel = 250;
// KMST HYPER_SKILL_LEVEL_INTERVAL. sub_CE1F60 asks for row level / 5
inline constexpr int32_t kHyperSkillLevelInterval = 5;

// sub_CE1F60 asks row level / 5 and column Skill.wz hyper - 1
enum class HyperSkillColumn : int32_t {
  kPassiveStat = 0,
  kPassiveSkill = 1,
  kActive = 2,
};

// KMST CWvsContext::ResultInstanceTableInfo
struct InstanceTableResult {
  bool right_result = false;
  int32_t value = 0;
};

// The server's answer to CWvsContext::RequestInstanceTable 0x171FF70
[[nodiscard]] InstanceTableResult GetInstanceTable(std::string_view table,
                                                   int32_t row, int32_t column);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_INSTANCE_TABLE_H_

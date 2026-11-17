#ifndef LONEMS_GAME_SKILL_ITEM_SKILL_ITEM_SKILL_H_
#define LONEMS_GAME_SKILL_ITEM_SKILL_ITEM_SKILL_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/skill/skill_id.h"

namespace lonems::game::skill {

// The Decent skills by get_novice_skill_from_race id minus 8000
enum class DecentSkill : uint8_t {
  kHaste,
  kMysticDoor,
  kSharpEyes,
  kHyperBody,
  kCombatOrders,
  kAdvancedBlessing,
  kSpeedInfusion,
};

inline constexpr size_t kDecentSkillCount = 7;

// The Decent Haste of each novice root, the other six follow it in order
[[nodiscard]] std::span<const SkillId> DecentHasteSkills();

// is_all_race_common_skill 0xC6E6B0 without 1005: the novice skill 8000-8006
[[nodiscard]] std::optional<DecentSkill> GetDecentSkill(int32_t skill_id);
// The job's novice root copy of the skill, 0 when Skill.wz has none
[[nodiscard]] int32_t GetDecentSkillOfJob(int32_t job, DecentSkill decent);
// The skill an ItemOption.img "Enables the <Decent ...> skill" line grants
[[nodiscard]] std::optional<DecentSkill> GetPotentialDecentSkill(
    int32_t option_id);
// The skill the nebulite in a socket grants, the socket being its id - 3060000
[[nodiscard]] std::optional<DecentSkill> GetNebuliteDecentSkill(int32_t socket);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_ITEM_SKILL_ITEM_SKILL_H_

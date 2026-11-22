#ifndef LONEMS_GAME_PROFESSION_PROFESSION_H_
#define LONEMS_GAME_PROFESSION_PROFESSION_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "wz/making_skill_recipe_info.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::profession {

// recipe_code_to_making_skill_code 0x5B1DF0
[[nodiscard]] int32_t RecipeCodeToMakingSkillCode(int32_t recipe_id);
[[nodiscard]] bool IsGatheringSkill(int32_t skill_id);
[[nodiscard]] bool IsCraftingSkill(int32_t skill_id);
// The gathering skill a crafting skill needs (Mining or Herbalism), else 0
[[nodiscard]] int32_t RequiredGatheringSkill(int32_t crafting_skill_id);
// 10 for Herbalism and Mining, 12 for the crafts
[[nodiscard]] int32_t GetMaxMakingSkillLevel(int32_t skill_id);
// is_recipe_open_item 0x6DA070: a 251xxxx item
[[nodiscard]] bool IsRecipeOpenItem(int32_t item_id);
// get_gather_reactor_type_from_id 0x63CF30: 1 herb, 2 vein, else 0
[[nodiscard]] int32_t GetGatherReactorType(int32_t reactor_template_id);
// The skill a gather reactor type needs
[[nodiscard]] int32_t GatherSkillOfReactorType(int32_t reactor_type);
// get_gather_base_tool_item 0x63CFA0
[[nodiscard]] int32_t GatherBaseToolOfReactorType(int32_t reactor_type);
// is_gather_tool_item 0x471A60 with the family the reactor type wants
[[nodiscard]] bool IsGatherToolOfReactorType(int32_t item_id,
                                             int32_t reactor_type);
// is_decomposer_install_item 0x6DA0A0: a 3049xxx item
[[nodiscard]] bool IsDecomposerInstallItem(int32_t item_id);
// get_making_skill_name 0xC7ECC0 (StringPool 8444-8448), empty for others
[[nodiscard]] std::string_view MakingSkillName(int32_t skill_id);

// The value of a making skill record (CSkillInfo::GetMakingSkillProficiency)
struct MakingSkillRecord {
  int32_t level = 0;
  int32_t proficiency = 0;

  [[nodiscard]] int32_t Pack() const;
  [[nodiscard]] static MakingSkillRecord Unpack(int32_t value);
};

// The character's record of a making skill. Level 0 when not learned
[[nodiscard]] MakingSkillRecord GetMakingSkillRecord(
    const character::CharacterData& character, int32_t skill_id);
// Skill.wz 920x level x: the proficiency that fills the level. 0 at the cap
[[nodiscard]] int32_t GetMaxProficiency(int32_t skill_id, int32_t level);
[[nodiscard]] bool IsProficiencyFull(int32_t skill_id,
                                     const MakingSkillRecord& record);

// Why a learn, level up or forget is refused, for the script's message
enum class ProfessionRefusal : uint8_t {
  kNotMakingSkill,
  kLevelTooLow,
  kJobTooLow,
  kAlreadyKnown,
  kTooMany,
  kTooManyCrafts,
  kNeedsGathering,
  kNotKnown,
  kNotFull,
  kNeedsQuest,
  kMaxLevel,
  kHasDependent,
};
[[nodiscard]] std::string_view ProfessionRefusalText(ProfessionRefusal refusal);

[[nodiscard]] std::optional<ProfessionRefusal> CheckLearn(
    const character::CharacterData& character, int32_t skill_id);
// Levels 1-9 at a full bar, 5-9 also need Grant's Master of X quest
[[nodiscard]] std::optional<ProfessionRefusal> CheckLevelUp(
    const character::CharacterData& character, int32_t skill_id);
[[nodiscard]] std::optional<ProfessionRefusal> CheckForget(
    const character::CharacterData& character, int32_t skill_id);
// Grant's Master of X quest 7930-7954 for leaving `level`, 0 below level 5
[[nodiscard]] uint16_t MasterOfQuest(int32_t skill_id, int32_t level);

// MAKING_SKILL_RECIPE::GetIncProficiency 0xA359B0, never premium
[[nodiscard]] int32_t GetIncProficiency(const wz::MakingSkillRecipe& recipe,
                                        int32_t skill_level, bool success);
// MAKING_SKILL_RECIPE::GetPremiumProb 0xA35950: the better-attribute percent
[[nodiscard]] int32_t GetPremiumProb(int32_t skill_level);
// MAKING_SKILL_RECIPE::GetPeriodForMaxGauge 0xA35500, in milliseconds
[[nodiscard]] int32_t GetPeriodForMaxGauge(const wz::MakingSkillRecipe& recipe);
// Diligence a craft of the recipe gives
[[nodiscard]] int32_t GetCraftTraitExp(const wz::MakingSkillRecipe& recipe);

// Dello's class: the LP 684 sent, waiting for the CP 548 that echoes it
struct MirrorStudy {
  int32_t skill_id = 0;
  // CUIStudyMakingSkill::DoStudy 0x1322BC0 grades 0-3
  int32_t grade = 0;
  int32_t inc_mastery = 0;
  int32_t fatigue = 0;
};

// last_fatigue_update_time is hours since the Unix epoch
[[nodiscard]] int32_t FatigueHour(int64_t unix_millis);

struct FatigueRest {
  uint8_t fatigue = 0;
  int32_t hour = 0;
  // Fatigue went down
  bool rested = false;
};
// kFatigueRestPerHour per whole hour since the stamp, 0 on a new server day
[[nodiscard]] FatigueRest ApplyFatigueRest(uint8_t fatigue, int32_t last_hour,
                                           int64_t now_unix_millis);

}  // namespace lonems::game::profession

#endif  // LONEMS_GAME_PROFESSION_PROFESSION_H_

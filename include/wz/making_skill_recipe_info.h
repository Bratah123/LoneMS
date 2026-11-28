#ifndef LONEMS_WZ_MAKING_SKILL_RECIPE_INFO_H_
#define LONEMS_WZ_MAKING_SKILL_RECIPE_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "util/find.h"
#include "wz/wz_loader.h"
#include "wz/wz_package.h"

namespace lonems::wz {

// is_decomposition_recipe 0xA356C0 (_cube 0xA35620, _scroll 0xA35670)
inline constexpr int32_t kEquipDecompositionRecipe = 92049000;
inline constexpr int32_t kCubeDecompositionRecipe = 92049002;
inline constexpr int32_t kFirstScrollDecompositionRecipe = 92049003;
inline constexpr int32_t kLastScrollDecompositionRecipe = 92049006;
// is_synthesize_recipe 0xA355A0: a recipe whose id % 10000 is 9001
inline constexpr int32_t kSynthesizeRecipeSuffix = 9001;
inline constexpr int32_t kRecipeSuffixDivisor = 10'000;

[[nodiscard]] constexpr bool IsDecompositionRecipe(const int32_t recipe_id) {
  return recipe_id == kEquipDecompositionRecipe ||
         recipe_id == kCubeDecompositionRecipe ||
         (recipe_id >= kFirstScrollDecompositionRecipe &&
          recipe_id <= kLastScrollDecompositionRecipe);
}

[[nodiscard]] constexpr bool IsSynthesizeRecipe(const int32_t recipe_id) {
  return recipe_id % kRecipeSuffixDivisor == kSynthesizeRecipeSuffix;
}

// Client TARGET_ELEM
struct MakingSkillTarget {
  int32_t item_id = 0;
  // 0 in the extraction recipe 92049000, whose yield is the server's
  int32_t count = 0;
  int32_t prob_weight = 1;
};

// Client INGREDIENT_ELEM
struct MakingSkillIngredient {
  int32_t item_id = 0;
  int32_t count = 0;
};

// Client MAKING_SKILL_RECIPE (CMakingSkillRecipe::RegisterRecipeInfo 0xA39430)
struct MakingSkillRecipe {
  int32_t recipe_id = 0;
  // 10000 * (recipe / 10000)
  int32_t req_skill_id = 0;
  // KMST nRecommandedSkillLevel: a hard gate only at 11 and 12
  int32_t req_skill_level = 0;
  int32_t req_skill_proficiency = 0;
  int32_t req_meso = 0;
  int32_t inc_skill_proficiency = 0;
  int32_t inc_skill_proficiency_on_failure = 0;
  int32_t inc_fatigability = 0;
  int32_t inc_skill_master_proficiency = 0;
  int32_t inc_skill_master_proficiency_on_failure = 0;
  int32_t cool_time_sec = 0;
  // Seconds the gauge runs longer than the skill's base time
  int32_t added_time_taken = 0;
  // Minutes the product lasts, 0 permanent
  int32_t period_minutes = 0;
  bool need_open_item = false;
  // PC cafe recipes, which the server never offers
  bool premium = false;
  // A production_<skill> map object tag, trimmed. Empty: anywhere
  std::string_view req_map_object_tag;
  Range targets;
  Range ingredients;
  // Item id prefixes (100, 2040, 2711000) a decomposition or synthesis takes
  Range usable_item_codes;
};

// Client GATHERINGTOOLITEM (CItemInfo::RegisterGatheringToolItem 0x96A230)
struct GatheringToolItem {
  int32_t item_id = 0;
  std::string_view action;
  int32_t inc_speed = 0;
  int32_t inc_skill_level = 0;
  int32_t req_skill_level = 0;
  int32_t inc_num_prob = 0;
  int32_t inc_num = 0;
};

// Client CMakingSkillRecipe, plus the gathering tools CItemInfo registers
class MakingSkillRecipeInfo {
 public:
  [[nodiscard]] static MakingSkillRecipeInfo Load(
      const WzPackage& skill_wz, const WzPackage& character_wz);
  [[nodiscard]] static const MakingSkillRecipeInfo& Get();

  // CMakingSkillRecipe::GetRecipeInfo
  [[nodiscard]] const MakingSkillRecipe* Find(int32_t recipe_id) const {
    return util::FindSorted(recipes_, recipe_id, &MakingSkillRecipe::recipe_id);
  }
  [[nodiscard]] std::span<const MakingSkillRecipe> recipes() const {
    return recipes_;
  }
  [[nodiscard]] std::span<const MakingSkillTarget> targets(
      const MakingSkillRecipe& recipe) const {
    return Slice(targets_, recipe.targets);
  }
  [[nodiscard]] std::span<const MakingSkillIngredient> ingredients(
      const MakingSkillRecipe& recipe) const {
    return Slice(ingredients_, recipe.ingredients);
  }
  [[nodiscard]] std::span<const int32_t> usable_item_codes(
      const MakingSkillRecipe& recipe) const {
    return Slice(usable_item_codes_, recipe.usable_item_codes);
  }
  // An item id falls under a usable code when the code is its leading digits
  [[nodiscard]] bool AcceptsItem(const MakingSkillRecipe& recipe,
                                 int32_t item_id) const;
  // CMakingSkillRecipe::GetDecomposeRecipeByItem 0xA357E0
  [[nodiscard]] const MakingSkillRecipe* FindDecomposeRecipe(
      int32_t item_id) const;

  [[nodiscard]] const GatheringToolItem* FindGatheringTool(
      int32_t item_id) const {
    return util::FindSorted(gathering_tools_, item_id,
                            &GatheringToolItem::item_id);
  }

 private:
  std::vector<MakingSkillRecipe> recipes_;
  // Indices into recipes_, so an extraction scans only these
  std::vector<size_t> decompose_recipes_;
  std::vector<MakingSkillTarget> targets_;
  std::vector<MakingSkillIngredient> ingredients_;
  std::vector<int32_t> usable_item_codes_;
  std::vector<GatheringToolItem> gathering_tools_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_MAKING_SKILL_RECIPE_INFO_H_

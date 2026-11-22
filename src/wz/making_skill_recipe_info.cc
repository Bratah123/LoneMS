#include "wz/making_skill_recipe_info.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <string_view>

#include "game/constants/profession/profession_constants.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"

namespace lonems::wz {
namespace {

// CMakingSkillRecipe::Load 0xA3AA50 reads Recipe_<skill / 10000>.img
constexpr std::array<std::string_view, 5> kRecipeImages = {
    "Recipe_9200.img", "Recipe_9201.img", "Recipe_9202.img", "Recipe_9203.img",
    "Recipe_9204.img"};
// RegisterRecipeInfo 0xA39430: an ingredient count of -1 is an item prefix
constexpr int32_t kUsableItemCodeCount = -1;
constexpr int32_t kDefaultProbWeight = 1;
// is_gather_tool_item 0x471A60: id / 10000 is 150 (herb) or 151 (vein)
constexpr std::array<std::string_view, 2> kGatheringToolPrefixes = {"0150",
                                                                    "0151"};
// Item ids have seven digits
constexpr int32_t kItemIdDigits = 7;

int32_t DigitCount(int32_t value) {
  int32_t digits = 1;
  while (value >= 10) {
    value /= 10;
    ++digits;
  }
  return digits;
}

}  // namespace

MakingSkillRecipeInfo MakingSkillRecipeInfo::Load(
    const WzPackage& skill_wz, const WzPackage& character_wz) {
  MakingSkillRecipeInfo info;
  std::array<size_t, kRecipeImages.size()> per_image{};
  for (size_t image_index = 0; image_index < kRecipeImages.size();
       ++image_index) {
    const WzProperty image = skill_wz.root()[kRecipeImages[image_index]];
    if (!image) {
      throw std::runtime_error(std::format(
          "MakingSkillRecipeInfo: {} is missing", kRecipeImages[image_index]));
    }
    for (const WzProperty node : image) {
      const auto id = util::ParseInt32(node.name());
      const WzProperty ingredients = node["recipe"];
      if (!id || !ingredients) {
        continue;
      }
      MakingSkillRecipe& recipe = info.recipes_.emplace_back();
      recipe.recipe_id = *id;
      recipe.req_skill_id = kRecipeSuffixDivisor * (*id / kRecipeSuffixDivisor);
      recipe.req_skill_level = node.GetInt("reqSkillLevel", 0);
      recipe.req_skill_proficiency = node.GetInt("reqSkillProficiency", 0);
      recipe.req_meso = node.GetInt("reqMeso", 0);
      recipe.inc_skill_proficiency = node.GetInt("incSkillProficiency", 0);
      recipe.inc_skill_proficiency_on_failure =
          node.GetInt("incSkillProficiencyOnFailure", 0);
      recipe.inc_fatigability = node.GetInt("incFatigability", 0);
      recipe.inc_skill_master_proficiency =
          node.GetInt("incSkillMasterProficiency", 0);
      recipe.inc_skill_master_proficiency_on_failure =
          node.GetInt("incSkillMasterProficiencyOnFailure", 0);
      recipe.cool_time_sec = node.GetInt("coolTimeSec", 0);
      recipe.added_time_taken = node.GetInt("addedTimeTaken", 0);
      recipe.period_minutes = node.GetInt("period", 0);
      recipe.need_open_item = node.GetInt("needOpenItem", 0) != 0;
      recipe.premium = node.GetInt("premium", 0) != 0;
      recipe.req_map_object_tag =
          util::TrimAscii(node["reqMapObjectTag"].GetString());

      recipe.targets.offset = info.targets_.size();
      for (const WzProperty target : node["target"]) {
        const MakingSkillTarget entry{
            .item_id = target.GetInt("item", 0),
            .count = target.GetInt("count", 0),
            .prob_weight = target.GetInt("probWeight", kDefaultProbWeight)};
        if (entry.item_id > 0 || entry.count > 0) {
          info.targets_.push_back(entry);
        }
      }
      recipe.targets.count = info.targets_.size() - recipe.targets.offset;

      recipe.ingredients.offset = info.ingredients_.size();
      recipe.usable_item_codes.offset = info.usable_item_codes_.size();
      for (const WzProperty ingredient : ingredients) {
        const int32_t item_id = ingredient.GetInt("item", 0);
        const int32_t count = ingredient.GetInt("count", 0);
        if (count == kUsableItemCodeCount) {
          if (item_id > 0) {
            info.usable_item_codes_.push_back(item_id);
          }
        } else if (item_id > 0 || count > 0) {
          info.ingredients_.push_back({.item_id = item_id, .count = count});
        }
      }
      recipe.ingredients.count =
          info.ingredients_.size() - recipe.ingredients.offset;
      recipe.usable_item_codes.count =
          info.usable_item_codes_.size() - recipe.usable_item_codes.offset;
      ++per_image[image_index];
    }
  }
  std::ranges::sort(info.recipes_, {}, &MakingSkillRecipe::recipe_id);
  for (size_t index = 0; index < info.recipes_.size(); ++index) {
    if (IsDecompositionRecipe(info.recipes_[index].recipe_id)) {
      info.decompose_recipes_.push_back(index);
    }
  }
  info.decompose_recipes_.shrink_to_fit();

  for (const WzProperty image : character_wz.root()["Weapon"]) {
    const std::string_view name = image.name();
    if (std::ranges::none_of(kGatheringToolPrefixes,
                             [&](const std::string_view prefix) {
                               return name.starts_with(prefix);
                             })) {
      continue;
    }
    const auto id = util::ParseInt32(name.substr(0, name.find('.')));
    const WzProperty tool = image["info"]["gatherTool"];
    if (!id || !tool) {
      continue;
    }
    info.gathering_tools_.push_back(
        {.item_id = *id,
         .action = tool["action"].GetString(),
         .inc_speed = tool.GetInt(
             "incSpeed",
             game::constants::profession::kDefaultGatheringToolIncSpeed),
         .inc_skill_level = tool.GetInt("incSkillLevel", 0),
         .req_skill_level = std::max(tool.GetInt("reqSkillLevel", 0), 0),
         .inc_num_prob = tool.GetInt("incNumProb", 0),
         .inc_num = tool.GetInt("incNum", 0)});
  }
  std::ranges::sort(info.gathering_tools_, {}, &GatheringToolItem::item_id);

  util::LogInfo(
      "[Wz] MakingSkillRecipeInfo: {} recipes ({} / {} / {} / {} / {}), {} "
      "gathering tools.",
      info.recipes_.size(), per_image[0], per_image[1], per_image[2],
      per_image[3], per_image[4], info.gathering_tools_.size());
  return info;
}

const MakingSkillRecipeInfo& MakingSkillRecipeInfo::Get() {
  return GameData::Get().making_skill_recipe_info();
}

bool MakingSkillRecipeInfo::AcceptsItem(const MakingSkillRecipe& recipe,
                                        const int32_t item_id) const {
  if (item_id <= 0 || DigitCount(item_id) != kItemIdDigits) {
    return false;
  }
  return std::ranges::any_of(
      usable_item_codes(recipe), [&](const int32_t code) {
        int32_t divisor = 1;
        for (int32_t i = DigitCount(code); i < kItemIdDigits; ++i) {
          divisor *= 10;
        }
        return item_id / divisor == code;
      });
}

const MakingSkillRecipe* MakingSkillRecipeInfo::FindDecomposeRecipe(
    const int32_t item_id) const {
  for (const size_t index : decompose_recipes_) {
    if (AcceptsItem(recipes_[index], item_id)) {
      return &recipes_[index];
    }
  }
  return nullptr;
}

}  // namespace lonems::wz

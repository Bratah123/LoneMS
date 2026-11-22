#include "game/profession/profession.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/constants/profession/profession_constants.h"
#include "game/job/job.h"
#include "game/quest/quest_demand.h"
#include "util/time.h"
#include "wz/skill_info.h"
#include "wz/wz_loader.h"

namespace lonems::game::profession {

namespace c = constants::profession;

namespace {

// is_recipe_open_item 0x6DA070
constexpr int32_t kRecipeOpenItemCategory = 251;
// is_decomposer_install_item 0x6DA0A0
constexpr int32_t kDecomposerItemDivisor = 1'000;

// GetIncProficiency 0xA359B0 constants (0x1AE66D8 / 0x1AC7C30 / 0x1ACA670)
constexpr double kGatheringBaseProficiency = 40;
constexpr double kEquipCraftBaseProficiency = 100;
constexpr double kAlchemyBaseProficiency = 60;
// 0x1AF9260: each recipe level above the skill gives 5 percent more
constexpr double kProficiencyLevelFactor = 1.05;
// A success gives twice the failure's mastery
constexpr double kSuccessProficiencyFactor = 2;
// 0x1AEF9C8 and 0x1AF9270: max(r - 7, 0) * r^3 + 700 for needOpenItem
constexpr int32_t kMasterProficiencyLevelOffset = 7;
constexpr int32_t kOpenItemMasterProficiencyBonus = 700;

// GetPremiumProb 0xA35950: table 0x1AF9168 column 0, rows 6-17, minus 20
constexpr std::array<int32_t, 12> kPremiumProb = {0,  1,  3,  5,  7,  9,
                                                  11, 14, 17, 20, 20, 20};

// GetPeriodForMaxGauge 0xA35500: 3.6 s for gathering skills, 4 s otherwise
constexpr int32_t kGatheringGaugeMillis = 3600;
constexpr int32_t kCraftGaugeSeconds = 4;

}  // namespace

int32_t RecipeCodeToMakingSkillCode(const int32_t recipe_id) {
  return wz::kRecipeSuffixDivisor * (recipe_id / wz::kRecipeSuffixDivisor);
}

bool IsGatheringSkill(const int32_t skill_id) {
  return skill_id == c::kHerbalism || skill_id == c::kMining;
}

bool IsCraftingSkill(const int32_t skill_id) {
  return std::ranges::contains(c::kCraftingSkills, skill_id);
}

int32_t RequiredGatheringSkill(const int32_t crafting_skill_id) {
  switch (crafting_skill_id) {
    case c::kSmithing:
    case c::kAccessoryCrafting:
      return c::kMining;
    case c::kAlchemy:
      return c::kHerbalism;
    default:
      return 0;
  }
}

int32_t GetMaxMakingSkillLevel(const int32_t skill_id) {
  if (IsGatheringSkill(skill_id)) {
    return c::kExpertLevel;
  }
  return IsCraftingSkill(skill_id) ? c::kMeisterLevel : 0;
}

bool IsRecipeOpenItem(const int32_t item_id) {
  return item_id / wz::kItemCategoryDivisor == kRecipeOpenItemCategory;
}

int32_t GetGatherReactorType(const int32_t reactor_template_id) {
  const int32_t type = reactor_template_id / c::kGatherReactorTypeDivisor;
  return type == c::kHerbReactorType || type == c::kVeinReactorType ? type : 0;
}

int32_t GatherSkillOfReactorType(const int32_t reactor_type) {
  switch (reactor_type) {
    case c::kHerbReactorType:
      return c::kHerbalism;
    case c::kVeinReactorType:
      return c::kMining;
    default:
      return 0;
  }
}

int32_t GatherBaseToolOfReactorType(const int32_t reactor_type) {
  switch (reactor_type) {
    case c::kHerbReactorType:
      return c::kBaseHerbTool;
    case c::kVeinReactorType:
      return c::kBaseMineTool;
    default:
      return 0;
  }
}

bool IsGatherToolOfReactorType(const int32_t item_id,
                               const int32_t reactor_type) {
  const int32_t category = item_id / wz::kItemCategoryDivisor;
  return (reactor_type == c::kHerbReactorType &&
          category == c::kHerbToolCategory) ||
         (reactor_type == c::kVeinReactorType &&
          category == c::kMineToolCategory);
}

bool IsDecomposerInstallItem(const int32_t item_id) {
  return item_id / kDecomposerItemDivisor == c::kDecomposerItemPrefix;
}

std::string_view MakingSkillName(const int32_t skill_id) {
  switch (skill_id) {
    case c::kHerbalism:
      return "Herbalism";
    case c::kMining:
      return "Mining";
    case c::kSmithing:
      return "Smithing";
    case c::kAccessoryCrafting:
      return "Accessory Crafting";
    case c::kAlchemy:
      return "Alchemy";
    default:
      return {};
  }
}

int32_t MakingSkillRecord::Pack() const {
  return static_cast<int32_t>(
      (static_cast<uint32_t>(level) << c::kMakingSkillLevelShift) |
      (static_cast<uint32_t>(proficiency) & c::kMakingSkillProficiencyMask));
}

MakingSkillRecord MakingSkillRecord::Unpack(const int32_t value) {
  const auto bits = static_cast<uint32_t>(value);
  return {.level = static_cast<int32_t>(bits >> c::kMakingSkillLevelShift),
          .proficiency =
              static_cast<int32_t>(bits & c::kMakingSkillProficiencyMask)};
}

MakingSkillRecord GetMakingSkillRecord(
    const character::CharacterData& character, const int32_t skill_id) {
  const character::SkillRecord* record = character.GetSkillRecord(skill_id);
  if (record == nullptr || record->level <= 0) {
    return {};
  }
  return MakingSkillRecord::Unpack(record->level);
}

int32_t GetMaxProficiency(const int32_t skill_id, const int32_t level) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr) {
    return 0;
  }
  return std::clamp(skill->GetLevelData(level).x(), 0,
                    c::kMakingSkillProficiencyMask);
}

bool IsProficiencyFull(const int32_t skill_id,
                       const MakingSkillRecord& record) {
  const int32_t max_proficiency = GetMaxProficiency(skill_id, record.level);
  return max_proficiency > 0 && record.proficiency >= max_proficiency;
}

std::string_view ProfessionRefusalText(const ProfessionRefusal refusal) {
  switch (refusal) {
    case ProfessionRefusal::kNotMakingSkill:
      return "That is not a profession.";
    case ProfessionRefusal::kLevelTooLow:
      return "You must be at least level 35 to learn a profession.";
    case ProfessionRefusal::kJobTooLow:
      return "You must have made your 2nd job advancement.";
    case ProfessionRefusal::kAlreadyKnown:
      return "You already know this profession.";
    case ProfessionRefusal::kTooMany:
      return "You can only learn 3 professions.";
    case ProfessionRefusal::kTooManyCrafts:
      return "You can only learn one crafting profession.";
    case ProfessionRefusal::kNeedsGathering:
      return "You must learn the matching gathering profession first.";
    case ProfessionRefusal::kNotKnown:
      return "You do not know this profession.";
    case ProfessionRefusal::kNotFull:
      return "Your mastery is not full yet.";
    case ProfessionRefusal::kNeedsQuest:
      return "Complete Grant's test before you level up.";
    case ProfessionRefusal::kMaxLevel:
      return "This profession cannot be raised here any further.";
    case ProfessionRefusal::kHasDependent:
      return "Forget the crafting profession that needs it first.";
  }
  return {};
}

std::optional<ProfessionRefusal> CheckLearn(
    const character::CharacterData& character, const int32_t skill_id) {
  if (!job::IsMakingSkill(skill_id) || GetMaxMakingSkillLevel(skill_id) == 0) {
    return ProfessionRefusal::kNotMakingSkill;
  }
  const character::CharacterStat& stat = character.character_stat();
  if (stat.level < c::kLearnMinLevel) {
    return ProfessionRefusal::kLevelTooLow;
  }
  if (job::IsBeginnerJob(stat.job) ||
      job::GetJobLevel(stat.job) < c::kLearnMinJobLevel) {
    return ProfessionRefusal::kJobTooLow;
  }
  if (GetMakingSkillRecord(character, skill_id).level > 0) {
    return ProfessionRefusal::kAlreadyKnown;
  }
  int32_t known = 0;
  int32_t crafts = 0;
  for (const int32_t known_skill : c::kMakingSkills) {
    if (GetMakingSkillRecord(character, known_skill).level > 0) {
      ++known;
      crafts += IsCraftingSkill(known_skill) ? 1 : 0;
    }
  }
  if (known >= c::kMaxKnownProfessions) {
    return ProfessionRefusal::kTooMany;
  }
  if (IsCraftingSkill(skill_id)) {
    if (crafts >= c::kMaxKnownCraftingProfessions) {
      return ProfessionRefusal::kTooManyCrafts;
    }
    if (GetMakingSkillRecord(character, RequiredGatheringSkill(skill_id))
            .level <= 0) {
      return ProfessionRefusal::kNeedsGathering;
    }
  }
  return std::nullopt;
}

uint16_t MasterOfQuest(const int32_t skill_id, const int32_t level) {
  const auto family = static_cast<int32_t>(
      std::ranges::find(c::kMakingSkills, skill_id) - c::kMakingSkills.begin());
  if (std::cmp_greater_equal(family, c::kMakingSkills.size()) ||
      level < c::kMasterOfQuestFirstLevel || level >= c::kExpertLevel) {
    return 0;
  }
  return static_cast<uint16_t>(c::kMasterOfQuestBase +
                               (c::kMasterOfQuestsPerFamily * family) + level -
                               c::kMasterOfQuestFirstLevel);
}

std::optional<ProfessionRefusal> CheckLevelUp(
    const character::CharacterData& character, const int32_t skill_id) {
  if (!job::IsMakingSkill(skill_id) || GetMaxMakingSkillLevel(skill_id) == 0) {
    return ProfessionRefusal::kNotMakingSkill;
  }
  const MakingSkillRecord record = GetMakingSkillRecord(character, skill_id);
  if (record.level <= 0) {
    return ProfessionRefusal::kNotKnown;
  }
  if (record.level >= c::kExpertLevel) {
    return ProfessionRefusal::kMaxLevel;
  }
  if (!IsProficiencyFull(skill_id, record)) {
    return ProfessionRefusal::kNotFull;
  }
  if (const uint16_t quest = MasterOfQuest(skill_id, record.level);
      quest != 0 &&
      quest::GetQuestState(character, quest) != quest::QuestState::kComplete) {
    return ProfessionRefusal::kNeedsQuest;
  }
  return std::nullopt;
}

std::optional<ProfessionRefusal> CheckForget(
    const character::CharacterData& character, const int32_t skill_id) {
  if (!job::IsMakingSkill(skill_id) || GetMaxMakingSkillLevel(skill_id) == 0) {
    return ProfessionRefusal::kNotMakingSkill;
  }
  if (GetMakingSkillRecord(character, skill_id).level <= 0) {
    return ProfessionRefusal::kNotKnown;
  }
  if (IsGatheringSkill(skill_id)) {
    for (const int32_t craft : c::kCraftingSkills) {
      if (RequiredGatheringSkill(craft) == skill_id &&
          GetMakingSkillRecord(character, craft).level > 0) {
        return ProfessionRefusal::kHasDependent;
      }
    }
  }
  return std::nullopt;
}

int32_t GetIncProficiency(const wz::MakingSkillRecipe& recipe,
                          const int32_t skill_level, const bool success) {
  const bool decomposition = wz::IsDecompositionRecipe(recipe.recipe_id);
  if (skill_level >= c::kExpertLevel) {
    if (decomposition || wz::IsSynthesizeRecipe(recipe.recipe_id)) {
      return 0;
    }
    if (!success) {
      return std::max(recipe.inc_skill_master_proficiency_on_failure, 0);
    }
    if (recipe.inc_skill_master_proficiency > 0) {
      return recipe.inc_skill_master_proficiency;
    }
    const int64_t r = recipe.req_skill_level;
    int64_t value =
        std::max<int64_t>(r - kMasterProficiencyLevelOffset, 0) * r * r * r;
    if (recipe.need_open_item && recipe.req_skill_id != c::kAlchemy) {
      value += kOpenItemMasterProficiencyBonus;
    }
    return static_cast<int32_t>(std::min<int64_t>(value, INT32_MAX));
  }
  if (success && recipe.inc_skill_proficiency > 0) {
    return recipe.inc_skill_proficiency;
  }
  if (!success && recipe.inc_skill_proficiency_on_failure > 0) {
    return recipe.inc_skill_proficiency_on_failure;
  }
  if (decomposition) {
    return 0;
  }
  double base = 0;
  if (IsGatheringSkill(recipe.req_skill_id)) {
    base = kGatheringBaseProficiency;
  } else if (recipe.req_skill_id == c::kSmithing ||
             recipe.req_skill_id == c::kAccessoryCrafting) {
    base = kEquipCraftBaseProficiency;
  } else if (recipe.req_skill_id == c::kAlchemy) {
    base = kAlchemyBaseProficiency;
  }
  double value =
      base *
      std::pow(kProficiencyLevelFactor,
               static_cast<double>(recipe.req_skill_level - skill_level));
  if (success) {
    value *= kSuccessProficiencyFactor;
  }
  return static_cast<int32_t>(value);
}

int32_t GetPremiumProb(const int32_t skill_level) {
  if (skill_level < 1 || std::cmp_greater(skill_level, kPremiumProb.size())) {
    return 0;
  }
  return kPremiumProb[static_cast<size_t>(skill_level - 1)];
}

int32_t GetPeriodForMaxGauge(const wz::MakingSkillRecipe& recipe) {
  if (IsGatheringSkill(recipe.req_skill_id)) {
    return (util::kMillisPerSecond32 * recipe.added_time_taken) +
           kGatheringGaugeMillis;
  }
  return util::kMillisPerSecond32 *
         (recipe.added_time_taken + kCraftGaugeSeconds);
}

int32_t GetCraftTraitExp(const wz::MakingSkillRecipe& recipe) {
  const int32_t level =
      std::clamp(recipe.req_skill_level, 0, c::kCraftTraitExpLevelCap);
  return 1 << (level + c::kCraftTraitExpShift);
}

int32_t FatigueHour(const int64_t unix_millis) {
  return static_cast<int32_t>(unix_millis / util::kMillisPerHour);
}

FatigueRest ApplyFatigueRest(const uint8_t fatigue, const int32_t last_hour,
                             const int64_t now_unix_millis) {
  const int32_t now_hour = FatigueHour(now_unix_millis);
  FatigueRest rest{.fatigue = fatigue, .hour = now_hour, .rested = false};
  if (fatigue == 0 || last_hour <= 0 || now_hour <= last_hour) {
    if (last_hour > now_hour) {
      rest.hour = last_hour;
    }
    return rest;
  }
  int32_t lowered = 0;
  if (util::PacificCivilDate(last_hour * util::kMillisPerHour) !=
      util::PacificCivilDate(now_unix_millis)) {
    lowered = 0;
  } else {
    const int64_t hours = now_hour - last_hour;
    lowered = static_cast<int32_t>(
        std::max<int64_t>(fatigue - (hours * c::kFatigueRestPerHour), 0));
  }
  rest.fatigue = static_cast<uint8_t>(lowered);
  rest.rested = rest.fatigue < fatigue;
  return rest;
}

}  // namespace lonems::game::profession

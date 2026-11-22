#include "game/profession/making.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/profession/profession_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/profession/profession.h"
#include "game/skill/instance_table.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/wz_loader.h"

namespace lonems::game::profession {

namespace {

namespace pc = constants::profession;

struct MakingProgressAction {
  int32_t action = 0;
  int32_t skill_id = 0;
};
// recipe_code_to_action_code 0xC70BC0 with phase 0, the gauge's action
constexpr std::array<MakingProgressAction, 5> kMakingProgressActions = {{
    {.action = 826, .skill_id = pc::kHerbalism},
    {.action = 827, .skill_id = pc::kMining},
    {.action = 828, .skill_id = pc::kSmithing},
    {.action = 831, .skill_id = pc::kAccessoryCrafting},
    {.action = 834, .skill_id = pc::kAlchemy},
}};
// CUserLocal::OnStartMakingSkill 0x14BFF50 sends it for an extractor's gauge
constexpr int32_t kMakingExtractionAction = 2;

// IsAbleToBeUsedBy 0xA36B40: the scroll decompositions want two Etc slots
constexpr std::array<int32_t, 2> kMakingTwoEtcSlotRecipes = {92049003,
                                                             92049004};
constexpr int32_t kMakingDecomposeEtcSlots = 1;
constexpr int32_t kMakingScrollDecomposeEtcSlots = 2;

// GetSuccessProb 0xA38F60: +10 for an equip 21 levels below the crafter
constexpr int32_t kMakingLowEquipLevelGap = 20;
constexpr int32_t kMakingLowEquipProbBonus = 10;

// IsAbleToDecompose 0xA37C8A: equips up to 20 * level + 30, all from 6
constexpr int32_t kMakingDecomposeLevelPerSkill = 20;
constexpr int32_t kMakingDecomposeLevelBase = 30;
constexpr int32_t kMakingDecomposeAllLevelsSkill = 6;
constexpr int32_t kMakingDecomposeAllLevels = 250;
// IsAbleToDecompose 0xA37DA4: an equip id / 100 of 11123 is never taken
constexpr int32_t kMakingUndecomposableEquipGroup = 11123;
constexpr int32_t kMakingEquipGroupDivisor = 100;
// The code divisors a non-equip may match (id, /100, /1000, /10000)
constexpr std::array<int32_t, 4> kMakingItemCodeDivisors = {1, 100, 1'000,
                                                            10'000};
// IsAbleToDecomposeByDecomposer 0xA38342 refuses these two ids
constexpr std::array<int32_t, 2> kMakingUndecomposableItems = {1102681,
                                                               1052748};
// The cube and scroll extractors (Item.wz Install 0304.img)
constexpr int32_t kCubeDecomposerItem = 3049003;
constexpr int32_t kScrollDecomposerItem = 3049004;
// IsAbleToDecomposeByDecomposer 0xA38761: Master Craftsman Cubes, 271xxxx
constexpr int32_t kMakingCubeCategory = 271;

// is_unsyntesizable_item 0xA35570, also in is_unbreakable_subweapon 0x6D91B0
constexpr std::array<int32_t, 2> kMakingUnbreakableSubWeaponGroups = {1098,
                                                                      1099};
constexpr int32_t kMakingSubWeaponGroupDivisor = 1'000;
// is_magnum 0x560AC0, is_dragon_soul 0x560A40, is_soulring 0x560A80
constexpr int32_t kMakingSubWeaponBase = 1'350'000;
constexpr int32_t kMakingDragonSoulFirst = 2500;
constexpr int32_t kMakingMagnumEnd = 2800;
// is_controller 0x560EA0: id / 100 == 13530
constexpr int32_t kMakingControllerGroup = 13530;

// FindTaggedObjectByPosition 0x78DFD0: the tool within 50 px up or down
constexpr int32_t kMakingToolHalfHeight = 50;

[[nodiscard]] bool IsUnbreakableSubWeapon(const int32_t item_id) {
  const int32_t sub = item_id - kMakingSubWeaponBase;
  return std::ranges::contains(kMakingUnbreakableSubWeaponGroups,
                               item_id / kMakingSubWeaponGroupDivisor) ||
         (sub >= kMakingDragonSoulFirst && sub < kMakingMagnumEnd) ||
         item_id / kMakingEquipGroupDivisor == kMakingControllerGroup;
}

[[nodiscard]] bool IsUnsynthesizableItem(const int32_t item_id) {
  return std::ranges::contains(kMakingUnbreakableSubWeaponGroups,
                               item_id / kMakingSubWeaponGroupDivisor);
}

// GW_ItemSlotBase vtable +8 IsProtectedItem and, for equips, +276 IsVestige
[[nodiscard]] bool IsBoundForMaking(const item::ItemSlot& item) {
  if (const auto* equip = std::get_if<item::ItemSlotEquip>(&item)) {
    return equip->IsProtectedItem() || equip->IsVestige();
  }
  if (const auto* bundle = std::get_if<item::ItemSlotBundle>(&item)) {
    return (bundle->attribute & item::kProtectedAttribute) != 0;
  }
  return false;
}

[[nodiscard]] bool HasEquipCode(const std::span<const int32_t> codes,
                                const int32_t item_id) {
  return std::ranges::contains(codes, item_id / wz::kItemCategoryDivisor);
}

[[nodiscard]] bool HasItemCode(const std::span<const int32_t> codes,
                               const int32_t item_id) {
  return std::ranges::any_of(kMakingItemCodeDivisors, [&](const int32_t div) {
    return std::ranges::contains(codes, item_id / div);
  });
}

[[nodiscard]] int32_t MaxSelfDecomposeLevel(const int32_t skill_level) {
  return skill_level >= kMakingDecomposeAllLevelsSkill
             ? kMakingDecomposeAllLevels
             : (kMakingDecomposeLevelPerSkill * skill_level) +
                   kMakingDecomposeLevelBase;
}

// The equip rules IsAbleToDecompose and its decomposer twin share
[[nodiscard]] std::optional<std::string_view> CheckMakingEquipCode(
    const std::span<const int32_t> codes, const wz::EquipItem& equip) {
  if (!HasEquipCode(codes, equip.item_id) ||
      equip.item_id / kMakingEquipGroupDivisor ==
          kMakingUndecomposableEquipGroup ||
      equip.req_level <= 0) {
    return "equip not in the recipe";
  }
  return std::nullopt;
}

struct MakingItemFacts {
  const wz::ItemTemplate* source = nullptr;
  const wz::EquipItem* equip = nullptr;
};

[[nodiscard]] std::expected<MakingItemFacts, std::string_view>
CheckMakingItemCommon(const item::ItemSlot& item,
                      const int64_t now_unix_millis) {
  const item::ItemSlotBase& base = item::Base(item);
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(base.item_id);
  if (source == nullptr) {
    return std::unexpected("unknown item");
  }
  if (base.IsCashItem() || source->cash() != 0) {
    return std::unexpected("cash item");
  }
  if (base.IsExpired(now_unix_millis)) {
    return std::unexpected("expired item");
  }
  if (source->expire_on_logout() != 0 || source->quest() != 0 ||
      IsBoundForMaking(item)) {
    return std::unexpected("bound item");
  }
  return MakingItemFacts{.source = source,
                         .equip = wz::ItemInfo::Get().GetEquipItem(*source)};
}

}  // namespace

MakingClass GetMakingClass(const int32_t recipe_id) {
  if (wz::IsDecompositionRecipe(recipe_id)) {
    return MakingClass::kDecomposition;
  }
  return wz::IsSynthesizeRecipe(recipe_id) ? MakingClass::kSynthesis
                                           : MakingClass::kNormal;
}

std::optional<int32_t> MakingSkillOfProgressAction(const int32_t action) {
  if (action == kMakingExtractionAction) {
    return 0;
  }
  const auto* const found = std::ranges::find(kMakingProgressActions, action,
                                              &MakingProgressAction::action);
  if (found == kMakingProgressActions.end()) {
    return std::nullopt;
  }
  return found->skill_id;
}

std::optional<std::string_view> FindMakeRefusal(
    const character::CharacterData& character,
    const wz::MakingSkillRecipe& recipe, const int64_t now_unix_millis) {
  const MakingSkillRecord skill =
      GetMakingSkillRecord(character, recipe.req_skill_id);
  if (skill.level <= 0 || skill.proficiency < recipe.req_skill_proficiency) {
    return "skill not learned";
  }
  if (recipe.need_open_item) {
    const character::SkillRecord* record =
        character.GetSkillRecord(recipe.recipe_id);
    if (record == nullptr || record->level <= 0) {
      return "recipe not learned or used up";
    }
    if (record->date_expire > 0 && record->date_expire <= now_unix_millis) {
      return "recipe expired";
    }
  }
  if (recipe.req_skill_level >= pc::kMasterCraftsmanLevel &&
      skill.level < recipe.req_skill_level) {
    return "Master Craftsman or Meister recipe";
  }
  const wz::MakingSkillRecipeInfo& info = wz::MakingSkillRecipeInfo::Get();
  for (const wz::MakingSkillIngredient& ingredient : info.ingredients(recipe)) {
    if (inventory::GetSlotItemCount(character, ingredient.item_id) <
        ingredient.count) {
      return "not enough materials";
    }
  }
  const int32_t fatigue = character.character_stat().fatigue;
  if (fatigue >= pc::kMaxFatigue ||
      fatigue + recipe.inc_fatigability > pc::kMaxFatigue) {
    return "too fatigued";
  }
  const MakingClass making_class = GetMakingClass(recipe.recipe_id);
  const std::span<const wz::MakingSkillTarget> targets = info.targets(recipe);
  if (making_class == MakingClass::kNormal && !targets.empty()) {
    const wz::ItemTemplate* target =
        wz::ItemInfo::Get().GetItem(targets.front().item_id);
    if (target == nullptr) {
      return "unknown target";
    }
    if (item::IsOnlyItem(*target) &&
        inventory::GetItemCount(character, target->item_id()) > 0) {
      return "only item already held";
    }
  }
  if (recipe.cool_time_sec > 0 &&
      std::ranges::any_of(character.records().cool_time_overs,
                          [&](const character::CoolTimeOver& cool_time) {
                            return cool_time.key == recipe.recipe_id &&
                                   cool_time.ends_at > now_unix_millis;
                          })) {
    return "cooldown";
  }
  if (making_class == MakingClass::kDecomposition) {
    const int32_t needed =
        std::ranges::contains(kMakingTwoEtcSlotRecipes, recipe.recipe_id)
            ? kMakingScrollDecomposeEtcSlots
            : kMakingDecomposeEtcSlots;
    if (inventory::GetEmptySlotCount(
            character.inventory(inventory::InventoryType::kEtc)) < needed) {
      return "no Etc slot";
    }
  }
  if (character.character_stat().money < recipe.req_meso) {
    return "not enough mesos";
  }
  return std::nullopt;
}

int32_t GetSuccessProb(const character::CharacterData& character,
                       const wz::MakingSkillRecipe& recipe) {
  if (wz::IsSynthesizeRecipe(recipe.recipe_id)) {
    return util::kPercent32;
  }
  const int32_t level =
      GetMakingSkillRecord(character, recipe.req_skill_id).level;
  if (recipe.req_skill_level <= 0 || level <= 0 ||
      (recipe.req_skill_level >= pc::kMasterCraftsmanLevel &&
       level < recipe.req_skill_level)) {
    return 0;
  }
  std::array<char, 16> table{};
  const auto [end, error] = std::to_chars(
      table.data(), table.data() + table.size(), recipe.req_skill_id);
  if (error != std::errc{}) {
    return 0;
  }
  const skill::InstanceTableResult result =
      skill::GetInstanceTable(std::string_view(table.data(), end),
                              recipe.req_skill_level - 1, level - 1);
  if (!result.right_result) {
    return 0;
  }
  int32_t prob = result.value;
  const std::span<const wz::MakingSkillTarget> targets =
      wz::MakingSkillRecipeInfo::Get().targets(recipe);
  if (GetMakingClass(recipe.recipe_id) == MakingClass::kNormal &&
      !targets.empty()) {
    const wz::ItemTemplate* target =
        wz::ItemInfo::Get().GetItem(targets.front().item_id);
    const wz::EquipItem* equip =
        target != nullptr ? wz::ItemInfo::Get().GetEquipItem(*target) : nullptr;
    if (equip != nullptr &&
        character.character_stat().level - equip->req_level >
            kMakingLowEquipLevelGap) {
      prob += kMakingLowEquipProbBonus;
    }
  }
  return std::clamp(prob, 0, util::kPercent32);
}

const wz::MakingSkillTarget* RollTarget(const wz::MakingSkillRecipe& recipe,
                                        util::Rng& rng) {
  const std::span<const wz::MakingSkillTarget> targets =
      wz::MakingSkillRecipeInfo::Get().targets(recipe);
  if (targets.empty()) {
    return nullptr;
  }
  int64_t total = 0;
  for (const wz::MakingSkillTarget& target : targets) {
    total += std::max(target.prob_weight, 0);
  }
  if (total <= 0 || total > INT32_MAX) {
    return &targets.front();
  }
  int32_t roll = rng.NextInt(0, static_cast<int32_t>(total - 1));
  for (const wz::MakingSkillTarget& target : targets) {
    const int32_t weight = std::max(target.prob_weight, 0);
    if (roll < weight) {
      return &target;
    }
    roll -= weight;
  }
  return &targets.back();
}

int64_t GetClientItemSerial(const item::ItemSlot& item) {
  if (const auto* equip = std::get_if<item::ItemSlotEquip>(&item)) {
    return equip->base.IsCashItem() ? 0 : equip->sn;
  }
  if (const auto* bundle = std::get_if<item::ItemSlotBundle>(&item)) {
    return bundle->HasSerialNumber() ? bundle->sn : 0;
  }
  return 0;
}

std::optional<std::string_view> CheckDecompose(
    const character::CharacterData& character,
    const wz::MakingSkillRecipe& recipe, const item::ItemSlot& item,
    const int32_t decomposer_item_id, const int64_t now_unix_millis) {
  const wz::MakingSkillRecipeInfo& info = wz::MakingSkillRecipeInfo::Get();
  const int32_t item_id = item::Base(item).item_id;
  const wz::MakingSkillRecipe* item_recipe = info.FindDecomposeRecipe(item_id);
  if (!wz::IsDecompositionRecipe(recipe.recipe_id) || item_recipe == nullptr ||
      item_recipe->recipe_id != recipe.recipe_id ||
      IsUnbreakableSubWeapon(item_id)) {
    return "cannot be extracted";
  }
  const auto facts = CheckMakingItemCommon(item, now_unix_millis);
  if (!facts) {
    return facts.error();
  }
  const std::span<const int32_t> codes = info.usable_item_codes(recipe);
  if (decomposer_item_id == 0) {
    if (const auto refusal =
            FindMakeRefusal(character, recipe, now_unix_millis)) {
      return refusal;
    }
    if (facts->source->undecomposable() != 0) {
      return "undecomposable";
    }
    const int32_t level =
        GetMakingSkillRecord(character, recipe.req_skill_id).level;
    if (facts->equip != nullptr) {
      if (facts->equip->req_level > MaxSelfDecomposeLevel(level)) {
        return "equip level above the skill";
      }
      return CheckMakingEquipCode(codes, *facts->equip);
    }
    if (level < pc::kMasterCraftsmanLevel) {
      return "needs a Master Craftsman";
    }
    if (!HasItemCode(codes, item_id)) {
      return "item not in the recipe";
    }
    return std::nullopt;
  }
  const wz::ItemTemplate* decomposer =
      wz::ItemInfo::Get().GetItem(decomposer_item_id);
  if (decomposer == nullptr || !IsDecomposerInstallItem(decomposer_item_id)) {
    return "no extractor item";
  }
  if (inventory::GetEmptySlotCount(character.inventory(
          inventory::InventoryType::kEtc)) < kMakingDecomposeEtcSlots) {
    return "no Etc slot";
  }
  if (std::ranges::contains(kMakingUndecomposableItems, item_id)) {
    return "cannot be extracted";
  }
  if (facts->equip != nullptr) {
    if (decomposer_item_id == kCubeDecomposerItem ||
        decomposer_item_id == kScrollDecomposerItem) {
      return "wrong extractor";
    }
    if (const auto refusal = CheckMakingEquipCode(codes, *facts->equip)) {
      return refusal;
    }
    if (facts->equip->req_level > decomposer->spec_use_level()) {
      return "equip level above the extractor";
    }
    return std::nullopt;
  }
  const bool cube = item_id / wz::kItemCategoryDivisor == kMakingCubeCategory;
  if (decomposer_item_id == kCubeDecomposerItem) {
    return cube && std::ranges::contains(codes, item_id)
               ? std::nullopt
               : std::optional<std::string_view>("item not in the recipe");
  }
  if (decomposer_item_id == kScrollDecomposerItem) {
    return !cube && HasItemCode(codes, item_id)
               ? std::nullopt
               : std::optional<std::string_view>("item not in the recipe");
  }
  return "wrong extractor";
}

std::optional<std::string_view> CheckSynthesize(
    const character::CharacterData& character,
    const wz::MakingSkillRecipe& recipe, const item::ItemSlot& item,
    const int64_t now_unix_millis) {
  if (!wz::IsSynthesizeRecipe(recipe.recipe_id)) {
    return "not a synthesis";
  }
  if (const auto refusal =
          FindMakeRefusal(character, recipe, now_unix_millis)) {
    return refusal;
  }
  const int32_t item_id = item::Base(item).item_id;
  const auto facts = CheckMakingItemCommon(item, now_unix_millis);
  if (!facts) {
    return facts.error();
  }
  if (facts->equip == nullptr || IsUnsynthesizableItem(item_id)) {
    return "cannot be fused";
  }
  const int32_t level =
      GetMakingSkillRecord(character, recipe.req_skill_id).level;
  if (facts->equip->req_level > MaxSelfDecomposeLevel(level)) {
    return "equip level above the skill";
  }
  return CheckMakingEquipCode(
      wz::MakingSkillRecipeInfo::Get().usable_item_codes(recipe),
      *facts->equip);
}

std::optional<MakingYield> RollDecompose(const wz::MakingSkillRecipe& recipe,
                                         const int32_t item_id,
                                         util::Rng& rng) {
  if (recipe.recipe_id != wz::kEquipDecompositionRecipe) {
    const wz::MakingSkillTarget* target = RollTarget(recipe, rng);
    if (target == nullptr || target->item_id <= 0) {
      return std::nullopt;
    }
    return MakingYield{.item_id = target->item_id,
                       .count = std::max(target->count, 1)};
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  const wz::EquipItem* equip =
      source != nullptr ? wz::ItemInfo::Get().GetEquipItem(*source) : nullptr;
  if (equip == nullptr) {
    return std::nullopt;
  }
  if (rng.NextInt(0, util::kPercent32 - 1) <
      pc::kPhilosopherStoneChancePercent) {
    return MakingYield{.item_id = pc::kPhilosopherStone, .count = 1};
  }
  constexpr std::array<int32_t, 4> kCrystals = {
      pc::kBasicCrystal, pc::kIntermediateCrystal, pc::kAdvancedCrystal,
      pc::kSuperiorCrystal};
  size_t tier = 0;
  if (equip->req_level > pc::kAdvancedCrystalMaxLevel) {
    tier = 3;
  } else if (equip->req_level > pc::kIntermediateCrystalMaxLevel) {
    tier = 2;
  } else if (equip->req_level > pc::kBasicCrystalMaxLevel) {
    tier = 1;
  }
  if (tier + 1 < kCrystals.size() &&
      rng.NextInt(0, util::kPercent32 - 1) < pc::kHigherCrystalChancePercent) {
    ++tier;
  }
  const bool superior = tier + 1 == kCrystals.size();
  return MakingYield{
      .item_id = kCrystals[tier],
      .count = superior ? 1 : rng.NextInt(1, pc::kMaxCrystalYield)};
}

bool IsNearTaggedObject(const wz::FieldTemplate& field,
                        const std::string_view tag, const int32_t x,
                        const int32_t y) {
  if (tag.empty()) {
    return true;
  }
  return std::ranges::any_of(
      field.tagged_objects(), [&](const wz::TaggedObject& object) {
        return object.tag == tag &&
               std::abs(object.x - x) <=
                   pc::kMakingToolDistance + pc::kToolRangeSlack &&
               std::abs(object.y - y) <=
                   kMakingToolHalfHeight + pc::kToolRangeSlack;
      });
}

}  // namespace lonems::game::profession

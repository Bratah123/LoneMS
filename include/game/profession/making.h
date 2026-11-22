#ifndef LONEMS_GAME_PROFESSION_MAKING_H_
#define LONEMS_GAME_PROFESSION_MAKING_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "wz/making_skill_recipe_info.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::wz {
class FieldTemplate;
}  // namespace lonems::wz

namespace lonems::game::profession {

// CMakingProgressDlg m_nClass, derived from the recipe id
enum class MakingClass : uint8_t {
  kNormal = 0,
  kDecomposition = 1,
  kSynthesis = 2,
};
[[nodiscard]] MakingClass GetMakingClass(int32_t recipe_id);

// CP 387, CMakingProgressDlg::SendRequest 0x1071BE0 in all three forms
struct MakingSkillRequest {
  int32_t recipe_id = 0;
  // Decomposition: the extractor's owner, 0 for self extraction
  uint32_t decomposer_owner_id = 0;
  // Decomposition and synthesis: the item, and the first item's serial
  int32_t item_id = 0;
  int64_t item_serial = 0;
  // Decomposition: the item's tab and slot
  inventory::InventoryType tab = inventory::InventoryType::kEquip;
  int16_t position = 0;
  // Synthesis: the second equip's serial
  int64_t second_item_serial = 0;
};

// The CP 389 gauge a CP 387 must follow
struct MakingGauge {
  // The making skill recipe_code_to_action_code named, 0 for an extraction
  int32_t skill_id = 0;
  bool extraction = false;
  std::chrono::steady_clock::time_point started_at;
};

// recipe_code_to_action_code 0xC70BC0 reversed: 0 for the extraction action
[[nodiscard]] std::optional<int32_t> MakingSkillOfProgressAction(
    int32_t action);

// MAKING_SKILL_RECIPE::IsAbleToBeUsedBy 0xA36B40 plus the server's gates
[[nodiscard]] std::optional<std::string_view> FindMakeRefusal(
    const character::CharacterData& character,
    const wz::MakingSkillRecipe& recipe, int64_t now_unix_millis);
// MAKING_SKILL_RECIPE::GetSuccessProb 0xA38F60 from the CP 285 table
[[nodiscard]] int32_t GetSuccessProb(const character::CharacterData& character,
                                     const wz::MakingSkillRecipe& recipe);
// The target a success gives, picked by probWeight. Null without targets
[[nodiscard]] const wz::MakingSkillTarget* RollTarget(
    const wz::MakingSkillRecipe& recipe, util::Rng& rng);

// What the client sends back for an item, GW_ItemSlotBase vtable +60 GetSN
[[nodiscard]] int64_t GetClientItemSerial(const item::ItemSlot& item);

// IsAbleToDecompose 0xA37980, or IsAbleToDecomposeByDecomposer 0xA38200
[[nodiscard]] std::optional<std::string_view> CheckDecompose(
    const character::CharacterData& character,
    const wz::MakingSkillRecipe& recipe, const item::ItemSlot& item,
    int32_t decomposer_item_id, int64_t now_unix_millis);
// IsAbleToDecompose 0xA37980 for one equip of a synthesis
[[nodiscard]] std::optional<std::string_view> CheckSynthesize(
    const character::CharacterData& character,
    const wz::MakingSkillRecipe& recipe, const item::ItemSlot& item,
    int64_t now_unix_millis);

struct MakingYield {
  int32_t item_id = 0;
  int32_t count = 0;
};
// What a decomposition of item_id gives, nullopt for a recipe with no yield
[[nodiscard]] std::optional<MakingYield> RollDecompose(
    const wz::MakingSkillRecipe& recipe, int32_t item_id, util::Rng& rng);

// CField::FindTaggedObjectByPosition 0x78DFD0 around (x, y), with slack
[[nodiscard]] bool IsNearTaggedObject(const wz::FieldTemplate& field,
                                      std::string_view tag, int32_t x,
                                      int32_t y);

}  // namespace lonems::game::profession

#endif  // LONEMS_GAME_PROFESSION_MAKING_H_

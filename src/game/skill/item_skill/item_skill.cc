#include "game/skill/item_skill/item_skill.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/constants/item/nebulite_constants.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"

namespace lonems::game::skill {

namespace {

constexpr auto kDecentHasteSkills = std::to_array<SkillId>({
    SkillId::kNoviceDecentHaste,
    SkillId::kNoblesseDecentHaste,
    SkillId::kLegendDecentHaste,
    SkillId::kEvanJrDecentHaste,
    SkillId::kMercedesJrDecentHaste,
    SkillId::kPhantomJrDecentHaste,
    SkillId::kLuminousJrDecentHaste,
    SkillId::kHiddenJrDecentHaste,
    SkillId::kCitizenDecentHaste,
    SkillId::kDSlayerJrDecentHaste,
    SkillId::kResHybridJrDecentHaste,
    SkillId::kHayatoJrDecentHaste,
    SkillId::kKannaJrDecentHaste,
    SkillId::kMichael0DecentHaste,
    SkillId::kKaiserJrDecentHaste,
    SkillId::kABursterJrDecentHaste,
    SkillId::kZeroJrDecentHaste,
    SkillId::kBeastTamerJrDecentHaste,
});

struct PotentialDecentSkill {
  int32_t option_id;
  DecentSkill decent;
};

// ItemOption.img lines whose string is "Enables the <Decent ...> skill"
constexpr auto kPotentialDecentSkills = std::to_array<PotentialDecentSkill>({
    {.option_id = 31001, .decent = DecentSkill::kHaste},
    {.option_id = 31002, .decent = DecentSkill::kMysticDoor},
    {.option_id = 31003, .decent = DecentSkill::kSharpEyes},
    {.option_id = 31004, .decent = DecentSkill::kHyperBody},
    {.option_id = 41005, .decent = DecentSkill::kCombatOrders},
    {.option_id = 41006, .decent = DecentSkill::kAdvancedBlessing},
    {.option_id = 41007, .decent = DecentSkill::kSpeedInfusion},
});

struct NebuliteDecentSkill {
  int32_t item_id;
  DecentSkill decent;
};

// Install/0306.img sockets "Able to use the <Decent ...> skill"
constexpr auto kNebuliteDecentSkills = std::to_array<NebuliteDecentSkill>({
    {.item_id = 3063370, .decent = DecentSkill::kHaste},
    {.item_id = 3063380, .decent = DecentSkill::kMysticDoor},
    {.item_id = 3063390, .decent = DecentSkill::kSharpEyes},
    {.item_id = 3063400, .decent = DecentSkill::kHyperBody},
    {.item_id = 3064470, .decent = DecentSkill::kCombatOrders},
    {.item_id = 3064480, .decent = DecentSkill::kAdvancedBlessing},
    {.item_id = 3064490, .decent = DecentSkill::kSpeedInfusion},
});

}  // namespace

std::optional<DecentSkill> GetNebuliteDecentSkill(const int32_t socket) {
  const auto* const found = std::ranges::find(
      kNebuliteDecentSkills, constants::kNebuliteItemIdBase + socket,
      &NebuliteDecentSkill::item_id);
  if (found == kNebuliteDecentSkills.end()) {
    return std::nullopt;
  }
  return found->decent;
}

std::optional<DecentSkill> GetDecentSkill(const int32_t skill_id) {
  const int32_t novice = GetNoviceSkillFromRace(skill_id);
  const int32_t first = SkillIdValue(SkillId::kNoviceDecentHaste);
  if (novice < first ||
      novice >= first + static_cast<int32_t>(kDecentSkillCount)) {
    return std::nullopt;
  }
  return static_cast<DecentSkill>(novice - first);
}

int32_t GetDecentSkillOfJob(const int32_t job, const DecentSkill decent) {
  const int32_t haste = GetNoviceSkillRoot(job) * kSkillsPerRoot +
                        SkillIdValue(SkillId::kNoviceDecentHaste);
  if (!std::ranges::contains(kDecentHasteSkills, static_cast<SkillId>(haste))) {
    return 0;
  }
  return haste + std::to_underlying(decent);
}

std::optional<DecentSkill> GetPotentialDecentSkill(const int32_t option_id) {
  const auto* const found = std::ranges::find(kPotentialDecentSkills, option_id,
                                              &PotentialDecentSkill::option_id);
  if (found == kPotentialDecentSkills.end()) {
    return std::nullopt;
  }
  return found->decent;
}

std::span<const SkillId> DecentHasteSkills() { return kDecentHasteSkills; }

}  // namespace lonems::game::skill

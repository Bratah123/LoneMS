#ifndef LONEMS_GAME_ITEM_RESET_ITEM_H_
#define LONEMS_GAME_ITEM_RESET_ITEM_H_

#include <array>
#include <cstdint>
#include <expected>
#include <string_view>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"

namespace lonems::game::item {

// SendSkillResetItemUseRequest 0x1685640: Consume 2500 or cash type 78
[[nodiscard]] bool IsSkillResetItem(int32_t item_id);
// SendAbilityResetItemUseRequest 0x16859B0: Consume 2501 or cash type 110
[[nodiscard]] bool IsAbilityResetItem(int32_t item_id);
// SendAbilityChangeItemUseRequest 0x16A4850: 2502000 or cash type 23
[[nodiscard]] bool IsAbilityChangeItem(int32_t item_id);
// get_cashslot_item_type 0x55A1D0 type 24, 0x16B4700 case 24
[[nodiscard]] bool IsSkillChangeItem(int32_t item_id);

struct SkillResetPlan {
  character::CharacterStat stat;
  std::vector<character::SkillRecord> records;
  int32_t refunded = 0;
};

// Every skill SendSkillResetItemUseRequest counts goes to level 0
[[nodiscard]] std::expected<SkillResetPlan, std::string_view> PlanSkillReset(
    const character::CharacterData& character);

struct AbilityResetPlan {
  character::CharacterStat stat;
  uint64_t flags = 0;
  int32_t refunded = 0;
};

// STR, DEX, INT and LUK to 4, a Demon Avenger's Max HP to its minimum
[[nodiscard]] std::expected<AbilityResetPlan, std::string_view>
PlanAbilityReset(const character::CharacterStat& stat);

struct AbilityChangePlan {
  character::CharacterStat stat;
  uint64_t flags = 0;
};

// One AP from the from stat to the to stat, both cs flags
[[nodiscard]] std::expected<AbilityChangePlan, std::string_view>
PlanAbilityChange(const character::CharacterStat& stat, uint64_t to,
                  uint64_t from);

struct SkillChangePlan {
  std::array<character::SkillRecord, 2> records;
};

// One SP from from_skill to to_skill within the item's advancement
[[nodiscard]] std::expected<SkillChangePlan, std::string_view> PlanSkillChange(
    const character::CharacterData& character, int32_t item_id,
    int32_t to_skill, int32_t from_skill);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_RESET_ITEM_H_

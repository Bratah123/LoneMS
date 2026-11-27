#ifndef LONEMS_GAME_PROFESSION_GATHER_H_
#define LONEMS_GAME_PROFESSION_GATHER_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "wz/making_skill_recipe_info.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::field {
class MobPool;
}  // namespace lonems::game::field

namespace lonems::game::reward {
class RewardInfo;
struct RewardRollList;
}  // namespace lonems::game::reward

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::wz {
class FieldTemplate;
struct ReactorState;
class ReactorTemplate;
}  // namespace lonems::wz

namespace lonems::game::profession {

// The tool CItemInfo::GetGatheringToolItem 0xC1CE60 picks
struct GatheringTool {
  int32_t item_id = 0;
  const wz::GatheringToolItem* info = nullptr;
  // The Equip tab slot of a held tool, 0 for the base tool fallback
  int16_t position = 0;
};

// The first usable held tool for the skill level, else the base tool
[[nodiscard]] std::optional<GatheringTool> FindGatheringTool(
    const character::CharacterData& character, int32_t reactor_type,
    int32_t skill_level, int64_t now_unix_millis);

// The user's side of a gather claim, from LP 635 11 to CP 708
struct GatherSession {
  uint32_t reactor_object_id = 0;
  int32_t reactor_template_id = 0;
  int32_t tool_item_id = 0;
  // The tool's Equip slot for the durability, 0 for the base tool
  int16_t tool_position = 0;
};

// FindGatherReactor 0xC1F500 needs a type 8 event in the reactor's state
[[nodiscard]] std::optional<size_t> FindGatherEventIndex(
    const wz::ReactorState& state);
// The swings that walk every type 8 event, which a complete gather needs
[[nodiscard]] int32_t CountGatherStates(const wz::ReactorTemplate& reactor);
// FindGatherReactor 0xC1F500 nHitCount: the CP 672 the client sends
[[nodiscard]] int32_t GetGatherHitCount(const wz::ReactorTemplate& reactor);

// CReactorPool::FindGatherReactor 0xC1F500 nTotalTime for the tool and mount
[[nodiscard]] std::chrono::milliseconds GetGatherSwingTime(int32_t inc_speed,
                                                           bool mounted);

// The reactor's table by GatherDropR and the tool, quests the gatherer's
void RollGatherDrops(const reward::RewardInfo& rewards,
                     int32_t reactor_template_id, int32_t gather_drop_r,
                     const wz::GatheringToolItem* tool,
                     const character::CharacterData& gatherer, util::Rng& rng,
                     reward::RewardRollList& out);

// Whether a field spawns the rare gather reactors, and its lowest mob level
struct RareGatherField {
  bool enabled = false;
  int32_t mob_level = 0;
};
// Not an instance or town, gens of non-boss mobs from kRareGatherMinMobLevel
[[nodiscard]] RareGatherField CheckRareGatherField(
    const wz::FieldTemplate& field_template, const field::MobPool& mobs,
    bool instance);
// A kRareGatherReactors template by weight, 0 when the level allows none
[[nodiscard]] int32_t RollRareGatherReactor(int32_t mob_level, util::Rng& rng);

}  // namespace lonems::game::profession

#endif  // LONEMS_GAME_PROFESSION_GATHER_H_

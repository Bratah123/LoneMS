#include "game/profession/gather.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <variant>

#include "game/character/character_data.h"
#include "game/constants/profession/profession_constants.h"
#include "game/field/pool/mob_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/profession/profession.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/making_skill_recipe_info.h"
#include "wz/mob_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::profession {

// CItemInfo::GetGatheringToolItem 0xC1CE60
std::optional<GatheringTool> FindGatheringTool(
    const character::CharacterData& character, const int32_t reactor_type,
    const int32_t skill_level, const int64_t now_unix_millis) {
  if (GatherSkillOfReactorType(reactor_type) == 0) {
    return std::nullopt;
  }
  const wz::MakingSkillRecipeInfo& recipes = wz::MakingSkillRecipeInfo::Get();
  const inventory::Inventory& equips =
      character.inventory(inventory::InventoryType::kEquip);
  const inventory::InventoryItem* held =
      equips.FindIf([&](const inventory::InventoryItem& slot) {
        const auto* equip = std::get_if<item::ItemSlotEquip>(&slot.item);
        if (equip == nullptr ||
            !IsGatherToolOfReactorType(equip->base.item_id, reactor_type) ||
            equip->item.durability == 0 ||
            equip->base.IsExpired(now_unix_millis)) {
          return false;
        }
        const wz::GatheringToolItem* tool =
            recipes.FindGatheringTool(equip->base.item_id);
        return tool != nullptr && skill_level >= tool->req_skill_level;
      });
  const int32_t item_id = held != nullptr
                              ? item::Base(held->item).item_id
                              : GatherBaseToolOfReactorType(reactor_type);
  const wz::GatheringToolItem* tool = recipes.FindGatheringTool(item_id);
  if (tool == nullptr) {
    return std::nullopt;
  }
  return GatheringTool{
      .item_id = item_id,
      .info = tool,
      .position = held != nullptr ? held->position : int16_t{0}};
}

std::optional<size_t> FindGatherEventIndex(const wz::ReactorState& state) {
  for (size_t index = 0; index < state.events.size(); ++index) {
    if (state.events[index].type == constants::profession::kGatherEventType) {
      return index;
    }
  }
  return std::nullopt;
}

int32_t CountGatherStates(const wz::ReactorTemplate& reactor) {
  int32_t count = 0;
  for (const wz::ReactorState& state : reactor.states()) {
    if (FindGatherEventIndex(state)) {
      ++count;
    }
  }
  return count;
}

int32_t GetGatherHitCount(const wz::ReactorTemplate& reactor) {
  const auto states = static_cast<int32_t>(reactor.states().size());
  return states > 0 ? states - 1 : 0;
}

std::chrono::milliseconds GetGatherSwingTime(const int32_t inc_speed,
                                             const bool mounted) {
  namespace c = constants::profession;
  const int32_t rate =
      inc_speed > 0 ? inc_speed : c::kDefaultGatheringToolIncSpeed;
  const int32_t speed =
      std::clamp(c::kActionSpeedRateBase / rate - c::kActionSpeedOffset,
                 c::kMinActionSpeed, c::kMaxActionSpeed);
  const int32_t total_delay =
      mounted ? c::kGatherVehicleActionTotalDelay : c::kGatherActionTotalDelay;
  return std::chrono::milliseconds((speed + c::kActionSpeedOffset) *
                                   total_delay / c::kActionSpeedDivisor);
}

RareGatherField CheckRareGatherField(const wz::FieldTemplate& field_template,
                                     const field::MobPool& mobs,
                                     const bool instance) {
  if (instance || field_template.town() != 0) {
    return {};
  }
  int32_t lowest = std::numeric_limits<int32_t>::max();
  for (const field::MobGen& gen : mobs.gens()) {
    const wz::MobTemplate* mob =
        gen.life != nullptr ? wz::MobInfo::Get().GetMobTemplate(gen.life->id)
                            : nullptr;
    if (mob == nullptr) {
      continue;
    }
    if (mob->boss() != 0) {
      return {};
    }
    lowest = std::min(lowest, mob->level());
  }
  if (lowest == std::numeric_limits<int32_t>::max() ||
      lowest < constants::profession::kRareGatherMinMobLevel) {
    return {};
  }
  return {.enabled = true, .mob_level = lowest};
}

int32_t RollRareGatherReactor(const int32_t mob_level, util::Rng& rng) {
  const auto allowed =
      [mob_level](const constants::profession::RareGatherReactor& rare) {
        return mob_level >= rare.min_mob_level;
      };
  int32_t total = 0;
  for (const auto& reactor : constants::profession::kRareGatherReactors) {
    total += allowed(reactor) ? reactor.weight : 0;
  }
  if (total <= 0) {
    return 0;
  }
  int32_t roll = rng.NextInt(0, total - 1);
  for (const auto& reactor : constants::profession::kRareGatherReactors) {
    if (!allowed(reactor)) {
      continue;
    }
    if (roll < reactor.weight) {
      return reactor.template_id;
    }
    roll -= reactor.weight;
  }
  return 0;
}

}  // namespace lonems::game::profession

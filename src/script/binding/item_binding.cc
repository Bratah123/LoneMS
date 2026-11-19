#include <lua.h>
#include <lualib.h>

#include <cstdint>
#include <optional>
#include <span>
#include <variant>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/skill/skill.h"
#include "script/binding/binding.h"
#include "script/binding/item.h"
#include "script/binding/user.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/string_info.h"

namespace lonems::script {

namespace {

using game::inventory::InventoryItem;
using game::inventory::InventoryType;

std::optional<game::character::SkillRecord> PlanBookSkill(
    const game::character::CharacterData& character, const int32_t skill_id,
    const int32_t master_level, const int32_t required_level) {
  return game::skill::PlanSkillLearnItem(character,
                                         {.skill_ids = std::span(&skill_id, 1),
                                          .master_level = master_level,
                                          .req_skill_level = required_level});
}

const InventoryItem& Resolve(const Item& self, const ScriptArgs& args) {
  const std::optional<InventoryType> type = ItemInventoryType(self.item_id);
  const InventoryItem* slot = type ? ConversationUser(args.state())
                                         .character_data()
                                         .inventory(*type)
                                         .Find(self.position)
                                   : nullptr;
  if (slot == nullptr || game::item::Base(slot->item).item_id != self.item_id) {
    luaL_error(args.state(), "item %d is no longer at position %d",
               self.item_id, static_cast<int>(self.position));
  }
  return *slot;
}

}  // namespace

std::optional<InventoryType> ItemInventoryType(const int32_t item_id) {
  return game::item::GetInventoryType(item_id);
}

LONEMS_SCRIPT_PROPERTY(Item, id, "number") { return args.Return(self.item_id); }

LONEMS_SCRIPT_PROPERTY(Item, position, "number") {
  return args.Return(self.position);
}

LONEMS_SCRIPT_METHOD(
    Item, masterySkills,
    "(self, masterLevel: number, requiredLevel: number) -> {number}") {
  const auto& character = ConversationUser(args.state()).character_data();
  const int32_t master_level = args.CheckInt(1);
  const int32_t required_level = args.CheckInt(2);
  lua_State* state = args.state();
  lua_newtable(state);
  int next = 1;
  for (const auto& record : character.skill_records()) {
    if (record.level >= required_level && record.master_level < master_level &&
        PlanBookSkill(character, record.skill_id, master_level,
                      required_level)) {
      lua_pushinteger(state, record.skill_id);
      lua_rawseti(state, -2, next++);
    }
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(Item, useMasteryBook,
                     "(self, skill: number, masterLevel: number, "
                     "requiredLevel: number) -> boolean") {
  auto& user = ConversationUser(args.state());
  const auto raised = PlanBookSkill(user.character_data(), args.CheckInt(1),
                                    args.CheckInt(2), args.CheckInt(3));
  const auto inventory = ItemInventoryType(self.item_id);
  if (!raised || !inventory || user.dead()) {
    return args.Return(false);
  }
  const auto cost =
      game::inventory::PlanUse(user.character_data(), *inventory, self.position,
                               self.item_id, 1, util::NowUnixMillis());
  if (!cost ||
      !user.TeachSkill(raised->skill_id, raised->level, raised->master_level)) {
    return args.Return(false);
  }
  user.ApplyInventoryChange(*cost, false);
  return args.Return(true);
}

LONEMS_SCRIPT_PROPERTY(Item, name, "string") {
  return args.Return(wz::StringInfo::Get().GetItemName(self.item_id));
}

LONEMS_SCRIPT_PROPERTY(Item, count, "number") {
  const InventoryItem& slot = Resolve(self, args);
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot.item);
  return args.Return(bundle != nullptr ? static_cast<int32_t>(bundle->number)
                                       : 1);
}

}  // namespace lonems::script

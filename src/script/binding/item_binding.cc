#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/lottery_item.h"
#include "game/skill/skill.h"
#include "script/binding/binding.h"
#include "script/binding/item.h"
#include "script/binding/user.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_use.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"
#include "wz/string_info.h"

namespace lonems::script {

namespace {

using game::inventory::InventoryItem;
using game::inventory::InventoryType;

bool NeedsWarriorMasteryBook(const int32_t skill_id) {
  static const auto skills = [] {
    constexpr std::array kWarriorMasteryBooks = {2290096, 2290749, 2290777};
    std::vector<int32_t> result;
    for (const int32_t book : kWarriorMasteryBooks) {
      if (const auto* item = wz::ItemInfo::Get().GetItem(book)) {
        for (const auto skill : item->info()["skill"]) {
          result.push_back(skill.GetInt());
        }
      }
    }
    std::ranges::sort(result);
    return result;
  }();
  return std::ranges::binary_search(skills, skill_id);
}

// A generic book stops at the skill's max level, so a 15 or 25 max is reachable
std::optional<game::character::SkillRecord> PlanBookSkill(
    const game::character::CharacterData& character, const int32_t skill_id,
    const int32_t master_level, const int32_t required_level) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr || NeedsWarriorMasteryBook(skill_id)) {
    return std::nullopt;
  }
  return game::skill::PlanSkillLearnItem(
      character, {.skill_ids = std::span(&skill_id, 1),
                  .master_level = std::min(master_level, skill->max_level()),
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

// A missing key is fallback when there is one, else a script error
int32_t LotteryEntryInt(lua_State* state, const int table, const char* key,
                        const int32_t low, const int32_t high,
                        const std::optional<int32_t> fallback) {
  lua_getfield(state, table, key);
  const int type = lua_type(state, -1);
  const auto value = static_cast<int64_t>(lua_tointeger(state, -1));
  lua_pop(state, 1);
  if (type == LUA_TNIL && fallback.has_value()) {
    return *fallback;
  }
  if (type != LUA_TNUMBER || value < low || value > high) {
    luaL_error(state, "lottery entry %s is missing or out of range", key);
  }
  return static_cast<int32_t>(value);
}

void ReadLotteryLevels(lua_State* state, const int table,
                       game::item::LotteryEntry& entry) {
  lua_getfield(state, table, "levels");
  const int levels = lua_gettop(state);
  if (lua_isnil(state, levels)) {
    lua_pop(state, 1);
    return;
  }
  luaL_checktype(state, levels, LUA_TTABLE);
  const auto count = static_cast<size_t>(lua_objlen(state, levels));
  if (count == 0 || count > game::item::kMaxLotteryLevels) {
    luaL_error(state, "lottery levels must list 1 to %d weights",
               static_cast<int>(game::item::kMaxLotteryLevels));
  }
  for (size_t index = 0; index < count; ++index) {
    lua_rawgeti(state, levels, static_cast<int>(index + 1));
    const auto weight = static_cast<int64_t>(lua_tointeger(state, -1));
    if (lua_type(state, -1) != LUA_TNUMBER || weight < 0 ||
        weight > game::item::kMaxLotteryWeight) {
      luaL_error(state, "lottery level weights are 0 to %d",
                 game::item::kMaxLotteryWeight);
    }
    lua_pop(state, 1);
    entry.level_weights.at(index) = static_cast<int32_t>(weight);
  }
  entry.level_count = count;
  lua_pop(state, 1);
}

game::item::LotteryEntry ReadLotteryEntry(lua_State* state, const int table) {
  luaL_checktype(state, table, LUA_TTABLE);
  game::item::LotteryEntry entry;
  entry.item_id = LotteryEntryInt(
      state, table, "item", 1,
      std::numeric_limits<int32_t>::max() - game::item::kMaxLotteryRange,
      std::nullopt);
  entry.last_item_id = LotteryEntryInt(
      state, table, "last", entry.item_id,
      entry.item_id + game::item::kMaxLotteryRange - 1, entry.item_id);
  entry.weight = LotteryEntryInt(state, table, "weight", 1,
                                 game::item::kMaxLotteryWeight, std::nullopt);
  ReadLotteryLevels(state, table, entry);
  entry.count = LotteryEntryInt(state, table, "count", 1,
                                std::numeric_limits<int32_t>::max(), 1);
  for (int32_t id = entry.item_id; id <= entry.last_item_id; ++id) {
    const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(id);
    if (item == nullptr) {
      luaL_error(state, "lottery item %d is not in Item.wz", id);
    }
    if (entry.count > game::item::GetSlotMax(*item)) {
      luaL_error(state, "lottery count %d is above item %d's slotMax",
                 entry.count, id);
    }
    const wz::GrowthOption* growth = wz::ItemInfo::Get().GetGrowthOption(id);
    if (entry.level_count > 0 && (growth == nullptr || !growth->fix_level ||
                                  growth->levels.size() < entry.level_count)) {
      luaL_error(state, "lottery item %d has no %d fixed levels", id,
                 static_cast<int>(entry.level_count));
    }
  }
  return entry;
}

}  // namespace

std::optional<InventoryType> ItemInventoryType(const int32_t item_id) {
  return game::item::GetInventoryType(item_id);
}

LONEMS_SCRIPT_PROPERTY(Item, id, "number") { return args.Return(self.item_id); }

LONEMS_SCRIPT_FUNCTION(itemSlotMax, "(itemId: number) -> number") {
  const auto* item = wz::ItemInfo::Get().GetItem(args.CheckInt(1));
  return args.Return(item != nullptr ? game::item::GetSlotMax(*item) : 0);
}

LONEMS_SCRIPT_FUNCTION(itemBuffMinutes, "(itemId: number) -> number") {
  const auto* item = wz::ItemInfo::Get().GetItem(args.CheckInt(1));
  return args.Return(
      item != nullptr ? item->spec_time() / util::kMillisPerMinute : 0);
}

LONEMS_SCRIPT_METHOD(User, applyItemEffect,
                     "(self, itemId: number, meso: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .item_use()
                         .BuyItemBuff(args.CheckInt(1), args.CheckInt(2),
                                      std::chrono::steady_clock::now()));
}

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
  if (!cost || !user.skills().TeachSkill(raised->skill_id, raised->level,
                                         raised->master_level)) {
    return args.Return(false);
  }
  user.inventory().ApplyInventoryChange(*cost, false);
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Item, openLottery,
                     "(self, entries: { { item: number, last: number?, "
                     "count: number?, weight: number, levels: { number }? } }) "
                     "-> boolean") {
  lua_State* state = args.state();
  const int table = args.stack_index(1);
  luaL_checktype(state, table, LUA_TTABLE);
  const auto count = static_cast<size_t>(lua_objlen(state, table));
  if (count == 0 || count > game::item::kMaxLotteryEntries) {
    luaL_error(state, "expected 1 to %d lottery entries",
               static_cast<int>(game::item::kMaxLotteryEntries));
  }
  std::vector<game::item::LotteryEntry> entries;
  entries.reserve(count);
  for (size_t index = 0; index < count; ++index) {
    lua_rawgeti(state, table, static_cast<int>(index + 1));
    entries.push_back(ReadLotteryEntry(state, lua_gettop(state)));
    lua_pop(state, 1);
  }
  return args.Return(game::item::OpenLotteryWindow(ConversationUser(state),
                                                   self.position, self.item_id,
                                                   std::move(entries)));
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

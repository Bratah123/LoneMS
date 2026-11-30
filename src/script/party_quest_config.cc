#include "script/party_quest_config.h"

#include <lua.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/instance/party_quest_constants.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/party_quest/pq_entry.h"

namespace lonems::script {

namespace {

using game::field::PartyQuestDefinition;
using game::field::PartyQuestStage;

// Puts the stack back to its height when a reader returns
class PartyQuestStackRestore {
 public:
  explicit PartyQuestStackRestore(lua_State* thread)
      : thread_(thread), top_(lua_gettop(thread)) {}
  ~PartyQuestStackRestore() { lua_settop(thread_, top_); }
  PartyQuestStackRestore(const PartyQuestStackRestore&) = delete;
  PartyQuestStackRestore& operator=(const PartyQuestStackRestore&) = delete;
  PartyQuestStackRestore(PartyQuestStackRestore&&) = delete;
  PartyQuestStackRestore& operator=(PartyQuestStackRestore&&) = delete;

 private:
  lua_State* thread_;
  int top_;
};

std::optional<int64_t> PartyQuestInt(lua_State* thread, const int table,
                                     const char* key) {
  lua_getfield(thread, table, key);
  std::optional<int64_t> value;
  if (lua_isnumber(thread, -1) != 0) {
    value = static_cast<int64_t>(lua_tonumber(thread, -1));
  }
  lua_pop(thread, 1);
  return value;
}

bool PartyQuestBool(lua_State* thread, const int table, const char* key,
                    const bool fallback) {
  lua_getfield(thread, table, key);
  const bool value =
      lua_isnil(thread, -1) ? fallback : lua_toboolean(thread, -1) != 0;
  lua_pop(thread, 1);
  return value;
}

std::optional<std::string> PartyQuestString(lua_State* thread, const int table,
                                            const char* key) {
  lua_getfield(thread, table, key);
  std::optional<std::string> value;
  if (lua_type(thread, -1) == LUA_TSTRING) {
    size_t length = 0;
    const char* text = lua_tolstring(thread, -1, &length);
    if (length <= game::constants::kMaxPartyQuestNameLength) {
      value = std::string(text, length);
    }
  }
  lua_pop(thread, 1);
  return value;
}

// A list of ids under key, at most cap of them. nullopt when malformed
std::optional<std::vector<int32_t>> PartyQuestIds(lua_State* thread,
                                                  const int table,
                                                  const char* key,
                                                  const size_t cap) {
  const PartyQuestStackRestore restore(thread);
  lua_getfield(thread, table, key);
  std::vector<int32_t> ids;
  if (lua_isnil(thread, -1)) {
    return ids;
  }
  if (lua_istable(thread, -1) == 0) {
    return std::nullopt;
  }
  const int count = lua_objlen(thread, -1);
  if (count < 0 || std::cmp_greater(count, cap)) {
    return std::nullopt;
  }
  for (int index = 1; index <= count; ++index) {
    lua_rawgeti(thread, -1, index);
    if (lua_isnumber(thread, -1) == 0) {
      return std::nullopt;
    }
    ids.push_back(static_cast<int32_t>(lua_tointeger(thread, -1)));
    lua_pop(thread, 1);
  }
  return ids;
}

std::optional<std::string> ReadStageClear(lua_State* thread, const int stage,
                                          PartyQuestStage& out) {
  const PartyQuestStackRestore restore(thread);
  lua_getfield(thread, stage, "clear");
  if (lua_isnil(thread, -1)) {
    out.clear = game::field::StageClearKind::kScript;
    return std::nullopt;
  }
  if (lua_istable(thread, -1) == 0) {
    return "clear must be a table";
  }
  const int clear = lua_gettop(thread);
  const std::optional<std::string> kind =
      PartyQuestString(thread, clear, "kind");
  if (kind == "kill") {
    out.clear = game::field::StageClearKind::kKill;
  } else if (kind == "script") {
    out.clear = game::field::StageClearKind::kScript;
  } else if (kind == "reactor") {
    out.clear = game::field::StageClearKind::kReactor;
    out.reactor_goal.template_id = static_cast<int32_t>(
        PartyQuestInt(thread, clear, "template").value_or(0));
    out.reactor_goal.state =
        static_cast<int32_t>(PartyQuestInt(thread, clear, "state")
                                 .value_or(game::field::kReactorGoalDestroyed));
    out.reactor_goal.count =
        static_cast<int32_t>(PartyQuestInt(thread, clear, "count").value_or(1));
  } else if (kind == "killCount") {
    out.clear = game::field::StageClearKind::kKillCount;
    lua_getfield(thread, clear, "mobs");
    if (lua_istable(thread, -1) == 0) {
      return "a killCount clear needs mobs = { [template] = count }";
    }
    const int mobs = lua_gettop(thread);
    lua_pushnil(thread);
    while (lua_next(thread, mobs) != 0) {
      if (lua_isnumber(thread, -2) == 0 || lua_isnumber(thread, -1) == 0 ||
          out.kill_goals.size() == game::constants::kMaxPartyQuestStageGoals) {
        return "killCount mobs must map at most 8 templates to counts";
      }
      out.kill_goals.push_back(
          {.template_id = static_cast<int32_t>(lua_tointeger(thread, -2)),
           .count = static_cast<int32_t>(lua_tointeger(thread, -1))});
      lua_pop(thread, 1);
    }
  } else if (kind == "killTotal") {
    out.clear = game::field::StageClearKind::kKillTotal;
    const std::optional<int64_t> count = PartyQuestInt(thread, clear, "count");
    std::optional<std::vector<int32_t>> mobs = PartyQuestIds(
        thread, clear, "mobs", game::constants::kMaxPartyQuestStageGoals);
    if (!count || *count <= 0 || !std::in_range<int32_t>(*count) || !mobs ||
        mobs->empty()) {
      return "a killTotal clear needs count and mobs = { template, ... }, at "
             "most 8";
    }
    out.kill_total = static_cast<int32_t>(*count);
    for (const int32_t mob : *mobs) {
      out.kill_goals.push_back({.template_id = mob, .count = 0});
    }
  } else {
    return "clear.kind must be kill, killCount, killTotal, reactor or script";
  }
  return std::nullopt;
}

std::optional<std::string> ReadStageExit(lua_State* thread, const int exit,
                                         PartyQuestStage& out) {
  const std::optional<std::string> portal =
      PartyQuestString(thread, exit, "portal");
  const std::optional<int64_t> to = PartyQuestInt(thread, exit, "to");
  if (!portal || !to) {
    return "an exit needs portal and to";
  }
  out.exits.push_back(
      {.portal = *portal,
       .to = static_cast<int32_t>(*to),
       .leaves = PartyQuestBool(thread, exit, "leaves", false)});
  return std::nullopt;
}

std::optional<std::string> ReadStageExits(lua_State* thread, const int stage,
                                          PartyQuestStage& out) {
  const PartyQuestStackRestore restore(thread);
  lua_getfield(thread, stage, "exit");
  if (lua_istable(thread, -1) != 0) {
    return ReadStageExit(thread, lua_gettop(thread), out);
  }
  lua_pop(thread, 1);
  lua_getfield(thread, stage, "exits");
  if (lua_isnil(thread, -1)) {
    return std::nullopt;
  }
  if (lua_istable(thread, -1) == 0) {
    return "exits must be a list of { portal, to }";
  }
  const int count = lua_objlen(thread, -1);
  if (count < 0 ||
      std::cmp_greater(count, game::constants::kMaxPartyQuestStageExits)) {
    return "a stage has at most 4 exits";
  }
  for (int index = 1; index <= count; ++index) {
    lua_rawgeti(thread, -1, index);
    if (lua_istable(thread, -1) == 0) {
      return "exits must be a list of { portal, to }";
    }
    if (std::optional<std::string> error =
            ReadStageExit(thread, lua_gettop(thread), out)) {
      return error;
    }
    lua_pop(thread, 1);
  }
  return std::nullopt;
}

std::optional<std::string> ReadStageReveals(lua_State* thread, const int stage,
                                            PartyQuestStage& out) {
  const PartyQuestStackRestore restore(thread);
  lua_getfield(thread, stage, "revealReactors");
  if (lua_isnil(thread, -1)) {
    return std::nullopt;
  }
  if (lua_istable(thread, -1) == 0) {
    return "revealReactors must be a list of { name, state }";
  }
  const int count = lua_objlen(thread, -1);
  if (count < 0 ||
      std::cmp_greater(count, game::constants::kMaxPartyQuestReveals)) {
    return "revealReactors lists at most 16 reactors";
  }
  for (int index = 1; index <= count; ++index) {
    lua_rawgeti(thread, -1, index);
    const int reveal = lua_gettop(thread);
    const std::optional<std::string> name =
        lua_istable(thread, reveal) != 0
            ? PartyQuestString(thread, reveal, "name")
            : std::nullopt;
    if (!name) {
      return "revealReactors must be a list of { name, state }";
    }
    out.reveals.push_back(
        {.name = *name,
         .state = static_cast<int32_t>(
             PartyQuestInt(thread, reveal, "state").value_or(1))});
    lua_pop(thread, 1);
  }
  return std::nullopt;
}

std::optional<std::string> ReadStageGates(lua_State* thread, const int stage,
                                          PartyQuestStage& out) {
  const PartyQuestStackRestore restore(thread);
  lua_getfield(thread, stage, "gateObjs");
  if (lua_isnil(thread, -1)) {
    return std::nullopt;
  }
  if (lua_istable(thread, -1) == 0) {
    return "gateObjs must be a list of obj names";
  }
  const int count = lua_objlen(thread, -1);
  if (count < 0 ||
      std::cmp_greater(count, game::constants::kMaxPartyQuestReveals)) {
    return "gateObjs lists at most 16 names";
  }
  for (int index = 1; index <= count; ++index) {
    lua_rawgeti(thread, -1, index);
    size_t length = 0;
    const char* text = lua_type(thread, -1) == LUA_TSTRING
                           ? lua_tolstring(thread, -1, &length)
                           : nullptr;
    if (text == nullptr || length == 0 ||
        length > game::constants::kMaxPartyQuestNameLength) {
      return "gateObjs must be a list of obj names";
    }
    out.gate_objs.emplace_back(text, length);
    lua_pop(thread, 1);
  }
  return std::nullopt;
}

std::optional<std::string> ReadStage(lua_State* thread, const int stage,
                                     PartyQuestStage& out) {
  const std::optional<int64_t> field = PartyQuestInt(thread, stage, "field");
  if (!field) {
    return "a stage needs field";
  }
  out.field_id = static_cast<int32_t>(*field);
  if (const std::optional<int64_t> limit =
          PartyQuestInt(thread, stage, "timeLimit")) {
    if (*limit <= 0) {
      return "a stage timeLimit must be above 0 seconds";
    }
    out.time_limit = std::chrono::seconds(*limit);
  }
  out.exp =
      static_cast<int32_t>(PartyQuestInt(thread, stage, "exp").value_or(0));
  out.exp_percent = static_cast<int32_t>(
      PartyQuestInt(thread, stage, "expPercent").value_or(0));
  out.reward = PartyQuestBool(thread, stage, "reward", false);
  out.stay_after_clear = PartyQuestBool(thread, stage, "stayAfterClear", false);
  out.practice = PartyQuestBool(thread, stage, "practice", false);
  out.silent_clear = PartyQuestBool(thread, stage, "silentClear", false);
  out.show_clock = PartyQuestBool(thread, stage, "showClock", true);
  for (const auto& [key, path] : {std::pair{"clearScreen", &out.clear_screen},
                                  std::pair{"clearSound", &out.clear_sound}}) {
    lua_getfield(thread, stage, key);
    const bool present = !lua_isnil(thread, -1);
    size_t length = 0;
    const char* text = lua_type(thread, -1) == LUA_TSTRING
                           ? lua_tolstring(thread, -1, &length)
                           : nullptr;
    if (text != nullptr) {
      path->assign(text, length);
    }
    lua_pop(thread, 1);
    if (present && (text == nullptr || length == 0 ||
                    length > game::constants::kMaxPartyQuestEffectPathLength)) {
      return std::format("{} must be a Map.wz or Sound.wz path", key);
    }
  }
  if (const std::optional<int64_t> damage =
          PartyQuestInt(thread, stage, "damage")) {
    if (*damage <= 0) {
      return "a stage damage goal must be above 0";
    }
    out.damage_goal = *damage;
  }
  if (std::optional<std::string> error = ReadStageClear(thread, stage, out)) {
    return error;
  }
  if (std::optional<std::string> error = ReadStageExits(thread, stage, out)) {
    return error;
  }
  if (std::optional<std::string> error = ReadStageReveals(thread, stage, out)) {
    return error;
  }
  return ReadStageGates(thread, stage, out);
}

std::optional<std::string> ReadClearRewardItems(
    lua_State* thread, const int reward,
    game::field::PartyQuestClearReward& out) {
  const PartyQuestStackRestore restore(thread);
  lua_getfield(thread, reward, "items");
  if (lua_isnil(thread, -1)) {
    return std::nullopt;
  }
  constexpr std::string_view kShape =
      "clearReward.items must be a { [itemId] = count } table";
  if (lua_istable(thread, -1) == 0) {
    return std::string(kShape);
  }
  const int items = lua_gettop(thread);
  const auto int32_at = [thread](const int index) -> std::optional<int32_t> {
    if (lua_type(thread, index) != LUA_TNUMBER) {
      return std::nullopt;
    }
    const double value = lua_tonumber(thread, index);
    if (std::isnan(value) || value < 1 ||
        value > std::numeric_limits<int32_t>::max()) {
      return std::nullopt;
    }
    return static_cast<int32_t>(value);
  };
  lua_pushnil(thread);
  while (lua_next(thread, items) != 0) {
    const std::optional<int32_t> item_id = int32_at(-2);
    const std::optional<int32_t> count = int32_at(-1);
    if (!item_id || !count) {
      return std::string(kShape);
    }
    if (out.items.size() == game::constants::kMaxPartyQuestRewardItems) {
      return std::format("clearReward.items lists more than {} items",
                         game::constants::kMaxPartyQuestRewardItems);
    }
    out.items.push_back({.item_id = *item_id, .count = *count});
    lua_pop(thread, 1);
  }
  return std::nullopt;
}

std::optional<std::string> ReadClearReward(
    lua_State* thread, const int quest,
    game::field::PartyQuestClearReward& out) {
  const PartyQuestStackRestore restore(thread);
  lua_getfield(thread, quest, "clearReward");
  if (lua_isnil(thread, -1)) {
    return std::nullopt;
  }
  if (lua_istable(thread, -1) == 0) {
    return "partyQuest.clearReward must be a table";
  }
  const int reward = lua_gettop(thread);
  constexpr std::array<std::string_view, 3> kAmountKeys = {"meso", "nxCredit",
                                                           "maplePoint"};
  lua_pushnil(thread);
  while (lua_next(thread, reward) != 0) {
    size_t length = 0;
    const char* text = lua_type(thread, -2) == LUA_TSTRING
                           ? lua_tolstring(thread, -2, &length)
                           : nullptr;
    const std::string_view key =
        text != nullptr ? std::string_view(text, length) : std::string_view();
    if (key != "items" && !std::ranges::contains(kAmountKeys, key)) {
      return "clearReward keys are meso, nxCredit, maplePoint and items";
    }
    if (key != "items" && lua_type(thread, -1) != LUA_TNUMBER) {
      return std::format("clearReward.{} must be a number", key);
    }
    lua_pop(thread, 1);
  }
  const int64_t meso = PartyQuestInt(thread, reward, "meso").value_or(0);
  const int64_t nx_credit =
      PartyQuestInt(thread, reward, "nxCredit").value_or(0);
  const int64_t maple_point =
      PartyQuestInt(thread, reward, "maplePoint").value_or(0);
  const auto grant = [](const int64_t value) {
    return value >= 0 && std::in_range<int32_t>(value);
  };
  if (!grant(meso) || !grant(nx_credit) || !grant(maple_point)) {
    return std::format("clearReward.meso, nxCredit and maplePoint must be 0-{}",
                       std::numeric_limits<int32_t>::max());
  }
  out.meso = static_cast<int32_t>(meso);
  out.nx_credit = static_cast<int32_t>(nx_credit);
  out.maple_point = static_cast<int32_t>(maple_point);
  return ReadClearRewardItems(thread, reward, out);
}

std::optional<std::string> ReadStages(lua_State* thread, const int table,
                                      PartyQuestDefinition& definition) {
  const PartyQuestStackRestore restore(thread);
  lua_getfield(thread, table, "stages");
  if (lua_istable(thread, -1) == 0) {
    return "a party quest needs a stages list";
  }
  const int count = lua_objlen(thread, -1);
  if (count <= 0 ||
      std::cmp_greater(count, game::constants::kMaxPartyQuestStages)) {
    return "stages must list 1 to 16 stages";
  }
  for (int index = 1; index <= count; ++index) {
    lua_rawgeti(thread, -1, index);
    if (lua_istable(thread, -1) == 0) {
      return std::format("stage {} is not a table", index);
    }
    PartyQuestStage stage;
    if (std::optional<std::string> error =
            ReadStage(thread, lua_gettop(thread), stage)) {
      return std::format("stage {}: {}", index, *error);
    }
    definition.stages.push_back(std::move(stage));
    lua_pop(thread, 1);
  }
  return std::nullopt;
}

std::optional<std::string> ReadPartyQuestTable(
    lua_State* thread, const int quest, PartyQuestDefinition& definition) {
  const std::optional<int64_t> pquest = PartyQuestInt(thread, quest, "pquest");
  if (pquest && (*pquest <= 0 || !std::in_range<int32_t>(*pquest))) {
    return "partyQuest.pquest must be a PQuest.img id";
  }
  definition.pquest = static_cast<int32_t>(pquest.value_or(0));
  std::optional<std::vector<int32_t>> entry_fields = PartyQuestIds(
      thread, quest, "entryFields", game::constants::kMaxPartyQuestEntryFields);
  std::optional<std::vector<int32_t>> items = PartyQuestIds(
      thread, quest, "items", game::constants::kMaxPartyQuestStripItems);
  auto shared_pickups =
      PartyQuestIds(thread, quest, "sharedPickups",
                    game::constants::kMaxPartyQuestSharedPickups);
  if (!entry_fields || !items || !shared_pickups) {
    return "entryFields, items and sharedPickups must be short lists of ids";
  }
  definition.entry_fields = std::move(*entry_fields);
  definition.items = std::move(*items);
  definition.shared_pickups = std::move(*shared_pickups);
  definition.leader_only = PartyQuestBool(thread, quest, "leaderOnly", true);
  definition.whole_party = PartyQuestBool(thread, quest, "wholeParty", false);
  definition.solo = PartyQuestBool(thread, quest, "solo", false);
  definition.prepared_entry =
      PartyQuestBool(thread, quest, "preparedEntry", false);
  definition.show_clock = PartyQuestBool(thread, quest, "showClock", true);
  definition.rejoin = PartyQuestBool(thread, quest, "rejoin", false);
  definition.close_below_min =
      PartyQuestBool(thread, quest, "closeBelowMin", true);
  definition.pull_party = PartyQuestBool(thread, quest, "pullParty", false);
  definition.return_to_entry_field =
      PartyQuestBool(thread, quest, "returnToEntryField", false);
  if (const std::optional<int64_t> limit =
          PartyQuestInt(thread, quest, "timeLimit")) {
    if (*limit < 0) {
      return "partyQuest.timeLimit must be 0 (no run clock) or seconds";
    }
    definition.time_limit = std::chrono::seconds(*limit);
  }
  const std::optional<int64_t> level_min =
      PartyQuestInt(thread, quest, "levelMin");
  const std::optional<int64_t> level_max =
      PartyQuestInt(thread, quest, "levelMax");
  if ((level_min &&
       (*level_min < 1 || *level_min > game::constants::kMaxPartyQuestLevel)) ||
      (level_max &&
       (*level_max < 0 || *level_max > game::constants::kMaxPartyQuestLevel)) ||
      (level_min && level_max && *level_max != 0 && *level_max < *level_min)) {
    return "partyQuest.levelMin and levelMax must be levels, min <= max";
  }
  if (level_min) {
    definition.script_level_min = static_cast<int32_t>(*level_min);
  }
  if (level_max) {
    definition.script_level_max = static_cast<int32_t>(*level_max);
  }
  const std::optional<int64_t> member_min =
      PartyQuestInt(thread, quest, "memberMin");
  const std::optional<int64_t> member_max =
      PartyQuestInt(thread, quest, "memberMax");
  const auto party_size = [](const std::optional<int64_t> value) {
    return !value ||
           (*value >= 1 &&
            std::cmp_less_equal(*value, world::party::kMaxPartyMembers));
  };
  if (!party_size(member_min) || !party_size(member_max) ||
      (member_min && member_max && *member_max < *member_min)) {
    return "partyQuest.memberMin and memberMax must be 1-6, min <= max";
  }
  if (member_min) {
    definition.script_member_min = static_cast<int32_t>(*member_min);
  }
  if (member_max) {
    definition.script_member_max = static_cast<int32_t>(*member_max);
  }
  definition.required_quest = static_cast<uint16_t>(
      PartyQuestInt(thread, quest, "requiredQuest").value_or(0));
  definition.clear_record = static_cast<uint16_t>(
      PartyQuestInt(thread, quest, "clearRecord").value_or(0));
  const int64_t party_points =
      PartyQuestInt(thread, quest, "partyPoints").value_or(0);
  if (party_points < 0 ||
      party_points > game::constants::kMaxPartyQuestPointGrant) {
    return std::format("partyQuest.partyPoints must be 0-{}",
                       game::constants::kMaxPartyQuestPointGrant);
  }
  definition.party_points = static_cast<int32_t>(party_points);
  const int64_t consume_cool_time =
      PartyQuestInt(thread, quest, "consumeItemCoolTime").value_or(0);
  if (consume_cool_time < 0 ||
      consume_cool_time > game::constants::kMaxPartyQuestConsumeItemCoolTime) {
    return std::format("partyQuest.consumeItemCoolTime must be 0-{}",
                       game::constants::kMaxPartyQuestConsumeItemCoolTime);
  }
  definition.consume_item_cool_time = static_cast<int32_t>(consume_cool_time);
  if (std::optional<std::string> error =
          ReadClearReward(thread, quest, definition.clear_reward)) {
    return error;
  }
  const std::optional<std::string> leader_leave =
      PartyQuestString(thread, quest, "leaderLeave");
  if (leader_leave == "fail") {
    definition.leader_leave = game::field::PartyQuestLeaderLeave::kFail;
  } else if (leader_leave && *leader_leave != "continue") {
    return "leaderLeave must be continue or fail";
  }
  const std::optional<std::string> scaling =
      PartyQuestString(thread, quest, "mobScaling");
  if (scaling == "party") {
    definition.mob_scaling = game::field::PartyQuestMobScaling::kPartyBuffed;
  } else if (scaling == "partyRows") {
    definition.mob_scaling = game::field::PartyQuestMobScaling::kPartyRows;
  } else if (scaling) {
    return "mobScaling must be party, partyRows or nil";
  }
  lua_getfield(thread, quest, "pqEntry");
  const int pq_entry_type = lua_type(thread, -1);
  if (pq_entry_type != LUA_TNIL) {
    if (pq_entry_type != LUA_TSTRING) {
      lua_pop(thread, 1);
      return "partyQuest.pqEntry must be a group key string";
    }
    size_t length = 0;
    const char* text = lua_tolstring(thread, -1, &length);
    if (text == nullptr || length == 0 ||
        length > game::constants::kMaxPqEntryGroupKeyLength) {
      lua_pop(thread, 1);
      return "partyQuest.pqEntry is not a valid group key";
    }
    definition.pq_entry =
        game::field::PqEntryInfo::Get().Find(std::string_view(text, length));
    lua_pop(thread, 1);
    if (definition.pq_entry == nullptr) {
      return "partyQuest.pqEntry names no group in "
             "data/timed_entries/pq_entry.toml";
    }
  } else {
    lua_pop(thread, 1);
  }
  lua_getfield(thread, quest, "daily");
  if (lua_istable(thread, -1) != 0) {
    const int daily = lua_gettop(thread);
    const int64_t limit = PartyQuestInt(thread, daily, "limit").value_or(0);
    const int64_t daily_quest =
        PartyQuestInt(thread, daily, "quest").value_or(0);
    if (limit < 0 || !std::in_range<int32_t>(limit) ||
        !std::in_range<uint16_t>(daily_quest) ||
        (daily_quest != 0 && limit == 0)) {
      return "daily needs a valid limit and quest id";
    }
    definition.record_daily_limit = static_cast<int32_t>(limit);
    definition.record_daily_quest = static_cast<uint16_t>(daily_quest);
    if (std::optional<std::string> key =
            PartyQuestString(thread, daily, "key")) {
      if (key->empty() || daily_quest != 0) {
        return "daily.key must be a record name, and not with daily.quest";
      }
      definition.daily_key = std::move(*key);
    }
  }
  lua_pop(thread, 1);
  return std::nullopt;
}

}  // namespace

std::optional<std::string> ReadPartyQuestConfig(
    lua_State* thread, const int table,
    const game::field::FieldInstanceConfig& config,
    PartyQuestDefinition& definition) {
  const PartyQuestStackRestore restore(thread);
  if (!config.return_field) {
    return "a party quest needs returnField";
  }
  definition.name = config.name;
  definition.fields = config.field_ids;
  definition.return_field = *config.return_field;
  lua_getfield(thread, table, "partyQuest");
  if (lua_istable(thread, -1) == 0) {
    return "partyQuest must be a table";
  }
  if (std::optional<std::string> error =
          ReadPartyQuestTable(thread, lua_gettop(thread), definition)) {
    return error;
  }
  if (std::optional<std::string> error =
          ReadStages(thread, table, definition)) {
    return error;
  }
  return game::field::CompletePartyQuestDefinition(definition);
}

}  // namespace lonems::script

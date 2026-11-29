#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/constants/instance/dojang_constants.h"
#include "game/constants/script/script_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory_change.h"
#include "game/quest/quest_demand.h"
#include "game/reward_box/reward_box.h"
#include "script/binding/binding.h"
#include "script/binding/quest.h"
#include "script/binding/user.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/p_quest_info.h"
#include "wz/quest_info.h"

namespace lonems::script {

namespace {

using game::character::CharacterData;

const CharacterData& Character(const ScriptArgs& args) {
  return ConversationUser(args.state()).character_data();
}

}  // namespace

QuestState GetQuestState(const CharacterData& character,
                         const uint16_t quest_id) {
  if (std::ranges::contains(character.quest_complete(), quest_id,
                            &game::character::QuestComplete::quest_id)) {
    return QuestState::kCompleted;
  }
  if (std::ranges::contains(character.quest_records(), quest_id,
                            &game::character::QuestRecord::quest_id)) {
    return QuestState::kStarted;
  }
  return QuestState::kNotStarted;
}

LONEMS_SCRIPT_PROPERTY(Quest, id, "number") {
  return args.Return(static_cast<int32_t>(self.quest_id));
}

LONEMS_SCRIPT_PROPERTY(Quest, name, "string") {
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(self.quest_id);
  return args.Return(quest != nullptr ? quest->name() : std::string_view{});
}

LONEMS_SCRIPT_PROPERTY(Quest, state, "number") {
  return args.Return(static_cast<int32_t>(
      std::to_underlying(GetQuestState(Character(args), self.quest_id))));
}

LONEMS_SCRIPT_PROPERTY(Quest, record, "string") {
  const auto records = Character(args).quest_records();
  const auto found = std::ranges::find(records, self.quest_id,
                                       &game::character::QuestRecord::quest_id);
  return args.Return(found != records.end() ? std::string_view(found->value)
                                            : std::string_view{});
}

LONEMS_SCRIPT_METHOD(Quest, getEx, "(self, key: string) -> string") {
  return args.Return(
      Character(args).GetQuestEx(self.quest_id, args.CheckString(1)));
}

namespace {

const wz::QuestTemplate& CheckQuest(const Quest& self, lua_State* state) {
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(self.quest_id);
  if (quest == nullptr) {
    luaL_error(state, "quest %d is not in Quest.wz",
               static_cast<int>(self.quest_id));
  }
  return *quest;
}

// A script acts for the quest's demand NPC unless it names one
int32_t RequestNpc(const ScriptArgs& args, const wz::QuestTemplate& quest,
                   const bool start, const int index) {
  const wz::QuestDemand& demand =
      start ? quest.start_demand() : quest.complete_demand();
  return args.OptInt(index, demand.npc());
}

bool RunAct(const Quest& self, const ScriptArgs& args, const bool start,
            const bool force) {
  const wz::QuestTemplate& quest = CheckQuest(self, args.state());
  const user::QuestRequest request{
      .npc_template_id = RequestNpc(args, quest, start, 1),
      .selection = args.OptInt(2, -1),
      .force = force};
  user::User& player = ConversationUser(args.state());
  const int64_t now = util::NowUnixMillis();
  const user::QuestActOutcome outcome =
      start ? player.quests().StartQuest(quest, request, now)
            : player.quests().CompleteQuest(quest, request, now);
  if (outcome.transfer_field > 0) {
    util::LogWarn("[Script] quest {} transferField {} is left to the script",
                  self.quest_id, outcome.transfer_field);
  }
  return outcome.result == user::QuestActResult::kDone;
}

game::quest::QuestDemandContext DemandContext(const ScriptArgs& args,
                                              const wz::QuestTemplate& quest,
                                              const bool start) {
  const user::User& player = ConversationUser(args.state());
  return {
      .character = player.character_data(),
      .npc_template_id = RequestNpc(args, quest, start, 1),
      .field_id = player.field() != nullptr ? player.field()->field_id() : 0,
      .now = util::NowUnixMillis(),
      .temporary_stats = &player.buffs().temporary_stats()};
}

}  // namespace

LONEMS_SCRIPT_METHOD(Quest, start,
                     "(self, npc: number?, selection: number?) -> boolean") {
  return args.Return(RunAct(self, args, true, false));
}

LONEMS_SCRIPT_METHOD(Quest, complete,
                     "(self, npc: number?, selection: number?) -> boolean") {
  return args.Return(RunAct(self, args, false, false));
}

LONEMS_SCRIPT_METHOD(
    Quest, claimDojangGift,
    "(self, itemId: number, count: number, periodDays: number?) -> boolean") {
  const int32_t item_id = args.CheckInt(1);
  const int32_t count = args.CheckInt(2);
  const int32_t days = args.OptInt(3, 0);
  const int64_t now = util::NowUnixMillis();
  constexpr int64_t kLastItemExpiry =
      util::FileTimeToUnixMillis(std::numeric_limits<int64_t>::max());
  if (count <= 0 || !std::in_range<int16_t>(count) || days < 0 ||
      days > (kLastItemExpiry - now) / util::kMillisPerDay) {
    return args.Return(false);
  }
  auto& player = ConversationUser(args.state());
  const auto& quest = CheckQuest(self, args.state());
  const auto& demand = quest.start_demand();
  const auto& character = player.character_data();
  if (!game::quest::CheckStartDemand(
          quest,
          {.character = character,
           .npc_template_id = demand.npc(),
           .field_id =
               player.field() == nullptr ? 0 : player.field()->field_id(),
           .now = now,
           .temporary_stats = &player.buffs().temporary_stats()})) {
    return args.Return(false);
  }
  if (demand.info_number() == game::constants::kDojangPlaceQuest) {
    const auto place = util::ParseInt32(
        character.GetQuest(game::constants::kDojangPlaceQuest));
    const auto week = util::ParseInt32(
        character.GetQuestEx(game::constants::kDojangEntryRecord,
                             game::constants::kDojangRankWeekKey));
    if (!place || *place <= 0 || !week || days != 0) {
      return args.Return(false);
    }
    game::reward_box::RewardBoxGrant grant;
    grant.title = "Mu Lung Dojo";
    grant.description = "Weekly Ranked Mode reward";
    const game::reward_box::DojangRankingGift gift{
        .quest_id = self.quest_id,
        .week = *week,
        .place = static_cast<uint32_t>(*place)};
    return args.Return(!player.inventory().GiveRewardBox(
        game::reward_box::MakeGameItemReward(item_id, count, grant, now),
        gift));
  }
  if (demand.info_number() != game::constants::kDojangHardGradeRecord ||
      demand.info_ex.size() != 1) {
    return args.Return(false);
  }
  game::inventory::PlanBuilder builder(character);
  builder.Add(item_id, count, days == 0 ? 0 : now + days * util::kMillisPerDay);
  auto change = builder.Finish(player.inventory().available_item_sns());
  if (!change) {
    return args.Return(false);
  }
  const user::QuestRequest request{.npc_template_id = demand.npc()};
  if (player.quests().StartQuest(quest, request, now).result !=
          user::QuestActResult::kDone ||
      player.quests().CompleteQuest(quest, request, now).result !=
          user::QuestActResult::kDone) {
    return args.Return(false);
  }
  player.inventory().ApplyInventoryChange(*change, false);
  player.quests().SetQuestEx(game::constants::kDojangHardGradeRecord,
                             demand.info_ex.front().ex_variable, "");
  return args.Return(true);
}

// Skips the demand, but never restarts a completed quest outside its repeat
LONEMS_SCRIPT_METHOD(Quest, forceStart,
                     "(self, npc: number?, selection: number?) -> boolean") {
  if (!game::quest::CanStartAgain(CheckQuest(self, args.state()),
                                  Character(args), util::NowUnixMillis())) {
    return args.Return(false);
  }
  return args.Return(RunAct(self, args, true, true));
}

// A record-only id (an Npc.wz condition with no Quest.wz entry) runs no act
LONEMS_SCRIPT_METHOD(Quest, forceComplete,
                     "(self, npc: number?, selection: number?) -> boolean") {
  if (wz::QuestInfo::Get().GetQuest(self.quest_id) == nullptr) {
    ConversationUser(args.state())
        .quests()
        .CompleteQuestWithoutAct(self.quest_id);
    return args.Return(true);
  }
  return args.Return(RunAct(self, args, false, true));
}

// Sends no act result, so a skipped startNavi quest starts no navigation
LONEMS_SCRIPT_METHOD(Quest, completeWithoutAct, "(self) -> boolean") {
  if (GetQuestState(Character(args), self.quest_id) == QuestState::kCompleted) {
    return args.Return(false);
  }
  user::User& player = ConversationUser(args.state());
  player.quests().CompleteQuestWithoutAct(self.quest_id);
  player.quests().ShowQuestCompleteEffect();
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(Quest, forfeit, "(self) -> boolean") {
  return args.Return(ConversationUser(args.state())
                         .quests()
                         .ResignQuest(CheckQuest(self, args.state())));
}

LONEMS_SCRIPT_METHOD(Quest, canStart, "(self, npc: number?) -> boolean") {
  const wz::QuestTemplate& quest = CheckQuest(self, args.state());
  return args.Return(
      game::quest::CheckStartDemand(quest, DemandContext(args, quest, true)));
}

LONEMS_SCRIPT_METHOD(Quest, canComplete, "(self, npc: number?) -> boolean") {
  const wz::QuestTemplate& quest = CheckQuest(self, args.state());
  return args.Return(game::quest::CheckCompleteDemand(
      quest, DemandContext(args, quest, false)));
}

LONEMS_SCRIPT_METHOD(Quest, setRecord, "(self, value: string) -> ()") {
  const std::string_view value = args.CheckString(1);
  if (value.size() > game::constants::kMaxQuestRecordLength) {
    luaL_argerror(args.state(), args.stack_index(1), "record too long");
  }
  ConversationUser(args.state()).quests().SetQuestRecord(self.quest_id, value);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Quest, setEx, "(self, key: string, value: string) -> ()") {
  ConversationUser(args.state())
      .quests()
      .SetQuestEx(self.quest_id, args.CheckString(1), args.CheckString(2));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(Quest, reset, "(self) -> boolean") {
  user::User& user = ConversationUser(args.state());
  const bool had_state = GetQuestState(user.character_data(), self.quest_id) !=
                         QuestState::kNotStarted;
  user.quests().ResetQuestWithoutAct(self.quest_id);
  return args.Return(had_state);
}

LONEMS_SCRIPT_METHOD(Quest, removeEx, "(self, key: string?) -> boolean") {
  const std::optional<std::string_view> key = args.OptString(1);
  if (key && (key->empty() ||
              key->size() > game::constants::kMaxQuestExKeyLength ||
              key->find_first_of("=;") != std::string_view::npos)) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "a key is 1 to 32 bytes without = or ;");
  }
  return args.Return(ConversationUser(args.state())
                         .quests()
                         .RemoveQuestEx(self.quest_id, key));
}

LONEMS_SCRIPT_FUNCTION(partyQuestByButton,
                       "(buttonCode: number) -> { questId: number, levelMin: "
                       "number, levelMax: number }?") {
  lua_State* state = args.state();
  const wz::PQInfo* info =
      wz::PQuestInfo::Get().GetPartyQuestInfoByButton(args.CheckInt(1));
  if (info == nullptr) {
    lua_pushnil(state);
    return 1;
  }
  lua_createtable(state, 0, 3);
  lua_pushnumber(state, info->quest_id);
  lua_setfield(state, -2, "questId");
  lua_pushnumber(state, info->level_min);
  lua_setfield(state, -2, "levelMin");
  lua_pushnumber(state, info->level_max);
  lua_setfield(state, -2, "levelMax");
  return 1;
}

}  // namespace lonems::script

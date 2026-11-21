#include <lua.h>
#include <lualib.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/instance/the_seed_constants.h"
#include "game/field/field.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/the_seed/the_seed.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "user/user.h"

namespace lonems::script {

namespace {

// user.seed: the Tower of Oz run and records of one character
struct TheSeed {
  static constexpr std::string_view kScriptClass = "TheSeed";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kTheSeed;

  uint32_t character_id = 0;
};

user::User& ResolveSeedUser(const TheSeed& self, const ScriptArgs& args) {
  return ResolveUser(User{.character_id = self.character_id}, args.state());
}

int ReturnSeedRefusal(const ScriptArgs& args,
                      const std::optional<std::string>& refusal) {
  if (!refusal) {
    lua_pushnil(args.state());
    return 1;
  }
  return args.Return(std::string_view(*refusal));
}

int32_t CheckSeedFloor(const ScriptArgs& args, const int index) {
  const int32_t floor = args.CheckInt(index);
  if (floor < 1 || floor > game::constants::kTheSeedTopFloor) {
    luaL_argerror(args.state(), index + 1, "floor must be 1-50");
  }
  return floor;
}

}  // namespace

LONEMS_SCRIPT_PROPERTY(User, seed, "TheSeed") {
  return args.ReturnObject(TheSeed{.character_id = self.character_id});
}

LONEMS_SCRIPT_METHOD(TheSeed, active, "(self) -> boolean") {
  const game::field::TheSeedPhase phase =
      game::field::GetTheSeedPhase(ResolveSeedUser(self, args));
  return args.Return(phase != game::field::TheSeedPhase::kNone &&
                     phase != game::field::TheSeedPhase::kSettling);
}

LONEMS_SCRIPT_METHOD(TheSeed, phase, "(self) -> string") {
  return args.Return(game::field::TheSeedPhaseName(
      game::field::GetTheSeedPhase(ResolveSeedUser(self, args))));
}

// The floor the run is on, 0 without a run
LONEMS_SCRIPT_METHOD(TheSeed, floor, "(self) -> number") {
  const game::character::TheSeedRecord* record = game::field::FindTheSeedRecord(
      ResolveSeedUser(self, args).character_data());
  return args.Return(record != nullptr ? int32_t{record->floor} : 0);
}

LONEMS_SCRIPT_METHOD(TheSeed, remainMs, "(self) -> number") {
  return args.Return(game::field::TheSeedRemainMs(
      ResolveSeedUser(self, args), std::chrono::steady_clock::now()));
}

LONEMS_SCRIPT_METHOD(TheSeed, elapsedMs, "(self) -> number") {
  return args.Return(game::field::TheSeedElapsedMs(
      ResolveSeedUser(self, args), std::chrono::steady_clock::now()));
}

// A penalty (below 0) or a gift, capped at the run's maximum, with LP 1147
LONEMS_SCRIPT_METHOD(TheSeed, addTime, "(self, ms: number) -> ()") {
  game::field::AddTheSeedTime(ResolveSeedUser(self, args), args.CheckInt64(1),
                              std::chrono::steady_clock::now());
  return ScriptArgs::Return();
}

// Ended, and whether the instance queued the lobby warp the caller else makes
LONEMS_SCRIPT_METHOD(TheSeed, finish,
                     "(self, reason: string) -> (boolean, boolean)") {
  user::User& user = ResolveSeedUser(self, args);
  const std::optional<game::field::TheSeedEndReason> reason =
      game::field::ParseTheSeedEndReason(args.CheckString(1));
  if (!reason) {
    luaL_argerror(args.state(), 2, "unknown end reason");
  }
  const game::field::TheSeedPhase phase = game::field::GetTheSeedPhase(user);
  lua_State* state = args.state();
  if (phase == game::field::TheSeedPhase::kNone ||
      phase == game::field::TheSeedPhase::kSettling) {
    lua_pushboolean(state, 0);
    lua_pushboolean(state, 0);
    return 2;
  }
  const bool warped = game::field::EndTheSeedRun(
      user, *reason, std::chrono::steady_clock::now(), true);
  lua_pushboolean(state, 1);
  lua_pushboolean(state, warped ? 1 : 0);
  return 2;
}

// The lobby's settlement: the box, LP 322, the record dropped
LONEMS_SCRIPT_METHOD(TheSeed, settle, "(self) -> ()") {
  game::field::SettleTheSeedRun(ResolveSeedUser(self, args));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(TheSeed, showTimer, "(self) -> ()") {
  game::field::SendTheSeedTimer(ResolveSeedUser(self, args),
                                std::chrono::steady_clock::now());
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(TheSeed, points, "(self) -> number") {
  return args.Return(
      game::field::TheSeedPoints(ResolveSeedUser(self, args).character_data()));
}

// Returns the new balance, capped at 0..9999999
LONEMS_SCRIPT_METHOD(TheSeed, addPoints, "(self, points: number) -> number") {
  const int64_t points = args.CheckInt64(1);
  if (points < 0) {
    luaL_argerror(args.state(), 2, "points must not be negative");
  }
  return args.Return(
      game::field::AddTheSeedPoints(ResolveSeedUser(self, args), points));
}

// False and nothing taken when the balance is short
LONEMS_SCRIPT_METHOD(TheSeed, takePoints, "(self, points: number) -> boolean") {
  const int64_t points = args.CheckInt64(1);
  if (points < 0) {
    luaL_argerror(args.state(), 2, "points must not be negative");
  }
  user::User& user = ResolveSeedUser(self, args);
  if (game::field::TheSeedPoints(user.character_data()) < points) {
    return args.Return(false);
  }
  game::field::AddTheSeedPoints(user, -points);
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(TheSeed, bestFloor, "(self) -> number") {
  return args.Return(game::field::TheSeedBestFloor(
      ResolveSeedUser(self, args).character_data()));
}

LONEMS_SCRIPT_METHOD(TheSeed, bestTime, "(self) -> number") {
  return args.Return(game::field::TheSeedBestTime(
      ResolveSeedUser(self, args).character_data()));
}

// slot1..slot5: a stone index, 0 open, -1 locked
LONEMS_SCRIPT_METHOD(TheSeed, slots, "(self) -> { number }") {
  const std::array<int32_t, game::constants::kTheSeedSlotCount> slots =
      game::field::TheSeedSlots(ResolveSeedUser(self, args).character_data());
  lua_State* state = args.state();
  lua_createtable(state, static_cast<int>(slots.size()), 0);
  for (size_t index = 0; index < slots.size(); ++index) {
    lua_pushnumber(state, static_cast<double>(slots[index]));
    lua_rawseti(state, -2, static_cast<int>(index + 1));
  }
  return 1;
}

LONEMS_SCRIPT_METHOD(TheSeed, initSlots, "(self) -> ()") {
  game::field::InitTheSeedSlots(ResolveSeedUser(self, args));
  return ScriptArgs::Return();
}

// The refusal line, nil when the pill was taken and set
LONEMS_SCRIPT_METHOD(TheSeed, equipPill, "(self, itemId: number) -> string?") {
  return ReturnSeedRefusal(
      args, game::field::EquipTheSeedPill(ResolveSeedUser(self, args),
                                          args.CheckInt(1)));
}

// Empties a slot holding a pill. The pill is not given back
LONEMS_SCRIPT_METHOD(TheSeed, clearSlot, "(self, slot: number) -> boolean") {
  const int32_t slot = args.CheckInt(1);
  if (slot < 1 || std::cmp_greater(slot, game::constants::kTheSeedSlotCount)) {
    luaL_argerror(args.state(), 2, "slot must be 1-5");
  }
  user::User& user = ResolveSeedUser(self, args);
  if (game::field::GetTheSeedPhase(user) != game::field::TheSeedPhase::kNone) {
    return args.Return(false);
  }
  const std::array<int32_t, game::constants::kTheSeedSlotCount> slots =
      game::field::TheSeedSlots(user.character_data());
  if (slots[static_cast<size_t>(slot - 1)] <=
      game::constants::kTheSeedSlotOpen) {
    return args.Return(false);
  }
  game::field::SetTheSeedSlot(user, slot, game::constants::kTheSeedSlotOpen);
  game::field::SendTheSeedTimer(user, std::chrono::steady_clock::now());
  return args.Return(true);
}

// The refusal line, nil when the next slot was bought
LONEMS_SCRIPT_METHOD(TheSeed, unlockSlot, "(self) -> string?") {
  return ReturnSeedRefusal(
      args, game::field::UnlockTheSeedSlot(ResolveSeedUser(self, args)));
}

LONEMS_SCRIPT_METHOD(TheSeed, budgetLeft, "(self) -> number") {
  return args.Return(game::field::TheSeedBudgetLeft(
      ResolveSeedUser(self, args).character_data(),
      std::chrono::system_clock::now()));
}

// The 43F row of a floor this run entered
LONEMS_SCRIPT_METHOD(
    TheSeed, log,
    "(self, floor: number) -> { seconds: number, kills: number, deaths: "
    "number, pills: number }") {
  const std::array<int32_t, 4> row = game::field::TheSeedLogRow(
      ResolveSeedUser(self, args).character_data(), CheckSeedFloor(args, 1));
  constexpr std::array<const char*, 4> kSeedLogNames = {"seconds", "kills",
                                                        "deaths", "pills"};
  lua_State* state = args.state();
  lua_createtable(state, 0, static_cast<int>(row.size()));
  for (size_t index = 0; index < row.size(); ++index) {
    lua_pushnumber(state, static_cast<double>(row[index]));
    lua_setfield(state, -2, kSeedLogNames[index]);
  }
  return 1;
}

// The Ring Box a settled run left in the record, 0 for none
LONEMS_SCRIPT_METHOD(TheSeed, heldBox, "(self) -> number") {
  const user::User& user = ResolveSeedUser(self, args);
  const game::character::TheSeedRecord* record =
      game::field::FindTheSeedRecord(user.character_data());
  return args.Return(record != nullptr && game::field::GetTheSeedPhase(user) ==
                                              game::field::TheSeedPhase::kNone
                         ? record->box_item_id
                         : 0);
}

// The refusal line, nil when the box was handed over
LONEMS_SCRIPT_METHOD(TheSeed, claimBox, "(self) -> string?") {
  return ReturnSeedRefusal(
      args, game::field::ClaimTheSeedBox(ResolveSeedUser(self, args)));
}

// Lobby or rest floor entry: the refusal line, else nil
LONEMS_SCRIPT_METHOD(TheSeed, checkEntry,
                     "(self, fromRest: boolean?) -> string?") {
  return ReturnSeedRefusal(
      args, game::field::CheckTheSeedEntry(ResolveSeedUser(self, args),
                                           args.OptBool(1, false)));
}

// Quest 42008: the stageOut gate shown or hidden
LONEMS_SCRIPT_METHOD(TheSeed, gate, "(self, open: boolean) -> ()") {
  game::field::ShowTheSeedGate(ResolveSeedUser(self, args),
                               args.OptBool(1, false));
  return ScriptArgs::Return();
}

// Ends the script into a solo practice that takes a ticket, else the refusal
LONEMS_SCRIPT_METHOD(TheSeed, startPractice,
                     "(self, floor: number) -> string?") {
  const int32_t floor = CheckSeedFloor(args, 1);
  const user::User& user = ResolveSeedUser(self, args);
  if (const std::optional<std::string> refusal =
          game::field::CheckTheSeedPractice(user, floor, false)) {
    return ReturnSeedRefusal(args, refusal);
  }
  const std::string_view event =
      game::field::TheSeedEventOf(game::field::TheSeedStretchOf(floor));
  const std::shared_ptr<const game::field::PartyQuestDefinition> definition =
      user.field()->script_engine().FindPartyQuest(event);
  const std::optional<int32_t> stage =
      definition != nullptr ? game::field::TheSeedStageOf(*definition, floor)
                            : std::nullopt;
  if (!stage) {
    return args.Return(
        std::string_view("That floor is closed for practice for now."));
  }
  EventStartAction start;
  start.name = std::string(event);
  start.stage = *stage + 1;
  start.practice = true;
  start.entry_item_id = game::constants::kTheSeedPracticeTicket;
  return ScriptEngine::From(args.state()).End(args.state(), std::move(start));
}

LONEMS_SCRIPT_FUNCTION(theSeedFloorPoints, "(floor: number) -> number") {
  const game::constants::TheSeedFloorReward* reward =
      game::constants::FindTheSeedFloorReward(CheckSeedFloor(args, 1));
  return args.Return(reward != nullptr ? reward->points : 0);
}

LONEMS_SCRIPT_FUNCTION(theSeedFloorExp, "(floor: number) -> number") {
  const game::constants::TheSeedFloorReward* reward =
      game::constants::FindTheSeedFloorReward(CheckSeedFloor(args, 1));
  return args.Return(reward != nullptr ? reward->exp : int64_t{0});
}

LONEMS_SCRIPT_FUNCTION(theSeedPillMs, "(itemId: number) -> number") {
  const game::constants::TheSeedPill* pill =
      game::constants::FindTheSeedPillByItem(args.CheckInt(1));
  return args.Return(pill != nullptr ? pill->ms : int64_t{0});
}

}  // namespace lonems::script

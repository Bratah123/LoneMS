#include <lua.h>
#include <lualib.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "command/command.h"
#include "game/character/timed_record.h"
#include "game/constants/instance/party_quest_constants.h"
#include "game/constants/script/script_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/quest/story_reset.h"
#include "game/skill/skill.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "script/event_script.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::script {

namespace {

game::field::FieldInstance* StoryUserInstance(const user::User& user) {
  const game::field::Field* field = user.field();
  return field != nullptr ? field->instance() : nullptr;
}

std::string CheckStorySignalText(const ScriptArgs& args, const int index,
                                 const size_t cap) {
  const std::string_view text = args.CheckString(index);
  if (text.empty() || text.size() > cap) {
    luaL_argerror(args.state(), args.stack_index(index), "empty or too long");
  }
  return std::string(text);
}

std::optional<int32_t> MountedVehicleOf(const wz::SkillEntry& skill) {
  constexpr int32_t kRidingSkillLevel = 1;
  const std::optional<game::skill::BuffPlan> plan = game::skill::PlanGenericBuff(
      skill, kRidingSkillLevel, game::stat::TemporaryStatClock::now());
  if (!plan) {
    return std::nullopt;
  }
  const auto entries = plan->entries();
  const auto ride = std::ranges::find(
      entries, game::stat::CharacterTemporaryStat::kRideVehicle,
      &game::stat::TemporaryStatEntry::stat);
  if (ride == entries.end() || ride->value == 0) {
    return std::nullopt;
  }
  return ride->value;
}

int32_t RiddenVehicleOf(const user::User& user) {
  return user.buffs().temporary_stats().GetValue(
      game::stat::CharacterTemporaryStat::kRideVehicle);
}

const wz::SkillEntry& CheckStorySkill(const ScriptArgs& args, const int index) {
  const wz::SkillEntry* skill =
      wz::SkillInfo::Get().GetSkill(args.CheckInt(index));
  if (skill == nullptr) {
    luaL_argerror(args.state(), args.stack_index(index), "not a skill");
  }
  return *skill;
}

std::string_view CheckStoryResetKey(const ScriptArgs& args, const int index) {
  const std::string_view key = args.CheckString(index);
  if (game::quest::StoryResetTable::Get().Find(key) == nullptr) {
    luaL_argerror(args.state(), args.stack_index(index),
                  "not a story reset key");
  }
  return key;
}

}

LONEMS_SCRIPT_PROPERTY(User, isTester, "boolean") {
  return args.Return(
      command::GetCommandGrade(ResolveUser(self, args.state()).account()) >=
      command::CommandGrade::kTester);
}

LONEMS_SCRIPT_PROPERTY(User, instanceState, "{ [string]: any }?") {
  const game::field::FieldInstance* instance =
      StoryUserInstance(ResolveUser(self, args.state()));
  const auto* owner =
      instance != nullptr
          ? dynamic_cast<const EventScriptOwner*>(instance->owner())
          : nullptr;
  if (owner == nullptr) {
    lua_pushnil(args.state());
    return 1;
  }
  lua_getref(args.state(), owner->state_ref());
  return 1;
}

LONEMS_SCRIPT_METHOD(User, signalInstance,
                     "(self, name: string, a: any?, b: any?, c: any?, d: "
                     "any?) -> boolean") {
  user::User& user = ResolveUser(self, args.state());
  game::field::PartyQuestSignal signal;
  signal.name = CheckStorySignalText(args, 1,
                                     game::constants::kMaxPartyQuestSignalName);
  signal.character_id = user.character_id();
  for (int index = 2; !args.IsNone(index); ++index) {
    if (signal.arg_count == signal.args.size()) {
      luaL_argerror(args.state(), args.stack_index(index),
                    "at most 4 signal values");
    }
    game::field::PartyQuestSignalArg& arg = signal.args[signal.arg_count++];
    if (args.IsString(index)) {
      arg = CheckStorySignalText(args, index,
                                 game::constants::kMaxPartyQuestSignalText);
    } else {
      arg = args.CheckInt64(index);
    }
  }
  game::field::FieldInstance* instance = StoryUserInstance(user);
  return args.Return(instance != nullptr &&
                     instance->QueueSignal(std::move(signal)));
}

LONEMS_SCRIPT_METHOD(User, setMazeArea,
                     "(self, area: string, x: number, y: number) -> boolean") {
  const std::string_view area = args.CheckString(1);
  const int32_t x = args.CheckInt(2);
  const int32_t y = args.CheckInt(3);
  if (area.empty() || area.size() > game::constants::kMaxMazeAreaLength) {
    luaL_argerror(args.state(), args.stack_index(1), "1 to 16 bytes");
  }
  if (x < 0 || x > game::constants::kMaxMazeCoordinate) {
    luaL_argerror(args.state(), args.stack_index(2), "x is 0 to 99");
  }
  if (y < 0 || y > game::constants::kMaxMazeCoordinate) {
    luaL_argerror(args.state(), args.stack_index(3), "y is 0 to 99");
  }
  user::User& user = ResolveUser(self, args.state());
  if (user.field() == nullptr) {
    return args.Return(false);
  }
  user.socket().SendPacket(
      net::packets::wvs_context::SetMazeArea(area, x, y));
  return args.Return(true);
}

LONEMS_SCRIPT_METHOD(User, balloonMessage,
                     "(self, text: string, seconds: number, options: { width: "
                     "number?, x: number?, y: number? }?) -> ()") {
  const std::string_view text = args.CheckString(1);
  const int32_t seconds = args.CheckInt(2);
  if (text.size() < game::constants::kMinBalloonTextLength ||
      text.size() > game::constants::kMaxBalloonTextLength) {
    luaL_argerror(args.state(), args.stack_index(1), "1 to 255 bytes");
  }
  if (seconds < game::constants::kMinBalloonSeconds ||
      seconds > game::constants::kMaxBalloonSeconds) {
    luaL_argerror(args.state(), args.stack_index(2), "1 to 30 seconds");
  }
  if (!args.IsNone(3) && !args.IsTable(3)) {
    luaL_argerror(args.state(), args.stack_index(3), "options is a table");
  }
  const int32_t width = args.OptTableInt(3, "width")
                            .value_or(game::constants::kDefaultBalloonWidth);
  if (width < 1 || width > game::constants::kMaxBalloonWidth) {
    luaL_argerror(args.state(), args.stack_index(3), "width is 1 to 1024");
  }
  const std::optional<int32_t> x = args.OptTableInt(3, "x");
  const std::optional<int32_t> y = args.OptTableInt(3, "y");
  if (x.has_value() != y.has_value()) {
    luaL_argerror(args.state(), args.stack_index(3), "x and y go together");
  }
  net::packets::user::BalloonMessage balloon{
      .text = text,
      .width = static_cast<uint16_t>(width),
      .seconds = static_cast<uint16_t>(seconds),
      .position = std::nullopt};
  if (x && y) {
    balloon.position = std::pair(*x, *y);
  }
  ResolveUser(self, args.state())
      .socket()
      .SendPacket(net::packets::user::UserBalloonMsg(balloon));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, stageClear, "(self, exp: number) -> ()") {
  const int32_t exp = args.CheckInt(1);
  if (exp < 0) {
    luaL_argerror(args.state(), args.stack_index(1), "exp is 0 or more");
  }
  ResolveUser(self, args.state())
      .socket()
      .SendPacket(net::packets::field::FieldEffectStageClear(exp));
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, rideVehicle, "(self, skillId: number) -> boolean") {
  const wz::SkillEntry& skill = CheckStorySkill(args, 1);
  user::User& user = ResolveUser(self, args.state());
  const std::optional<int32_t> vehicle = MountedVehicleOf(skill);
  if (StoryUserInstance(user) == nullptr || !vehicle) {
    return args.Return(false);
  }
  user.buffs().ApplyRidingField(skill.skill_id());
  if (RiddenVehicleOf(user) != *vehicle) {
    user.buffs().ResetTemporaryStatByStat(
        game::stat::CharacterTemporaryStat::kRideVehicle);
    user.buffs().MountRidingField();
  }
  return args.Return(RiddenVehicleOf(user) == *vehicle);
}

LONEMS_SCRIPT_METHOD(User, dismountVehicle, "(self) -> ()") {
  ResolveUser(self, args.state()).buffs().ClearRidingField();
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, createFollower,
                     "(self, skillId: number) -> boolean") {
  const wz::SkillEntry& skill = CheckStorySkill(args, 1);
  if (!game::summoned::IsSummonedSkill(skill.skill_id())) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "the skill has no Skill.wz summon node");
  }
  return args.Return(
      ResolveUser(self, args.state()).summoned().AddFollower(skill));
}

LONEMS_SCRIPT_METHOD(User, removeFollowers, "(self) -> ()") {
  ResolveUser(self, args.state()).summoned().RemoveFollowers();
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, addHonorExp, "(self, amount: number) -> boolean") {
  const int32_t amount = args.CheckInt(1);
  if (amount < 1 || amount > game::constants::kMaxHonorExpGrant) {
    luaL_argerror(args.state(), args.stack_index(1), "1 to 100000");
  }
  return args.Return(
      ResolveUser(self, args.state()).inner_ability().IncHonorExp(amount));
}

LONEMS_SCRIPT_METHOD(User, teachSkillFor,
                     "(self, skill: number, level: number, days: number) -> "
                     "boolean") {
  const int32_t skill_id = args.CheckInt(1);
  const int32_t level = args.CheckInt(2);
  const int32_t days = args.CheckInt(3);
  if (days < 1 || days > game::constants::kMaxTaughtSkillDays) {
    luaL_argerror(args.state(), args.stack_index(3), "1 to 365 days");
  }
  const int64_t date_expire =
      util::NowUnixMillis() + (int64_t{days} * util::kMillisPerDay);
  return args.Return(ResolveUser(self, args.state())
                         .skills()
                         .TeachSkillUntil(skill_id, level, date_expire));
}

LONEMS_SCRIPT_METHOD(User, resetStory, "(self, key: string) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .quests()
                         .ResetStory(CheckStoryResetKey(args, 1),
                                     std::chrono::system_clock::now(), false));
}

LONEMS_SCRIPT_METHOD(User, storyResetLeft, "(self, key: string) -> number") {
  return args.Return(
      ResolveUser(self, args.state())
          .quests()
          .StoryResetsLeft(CheckStoryResetKey(args, 1),
                           std::chrono::system_clock::now()));
}

LONEMS_SCRIPT_METHOD(User, clearTimedRecords, "(self, prefix: string) -> ()") {
  const std::string_view prefix = args.CheckString(1);
  if (prefix.size() < game::constants::kMinTimedRecordPrefixLength ||
      !game::character::IsValidTimedRecordKey(prefix)) {
    luaL_argerror(args.state(), args.stack_index(1),
                  "6 to 48 characters of a-z, 0-9, _ and .");
  }
  ResolveUser(self, args.state()).quests().ClearTimedRecords(prefix);
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, setEmotion,
                     "(self, emotion: number, durationMs: number) -> ()") {
  const int32_t emotion = args.CheckInt(1);
  const int32_t duration_ms = args.CheckInt(2);
  if (emotion < 0 || emotion > game::constants::kMaxScriptEmotion) {
    luaL_argerror(args.state(), args.stack_index(1), "emotion is 0 to 63");
  }
  if (duration_ms < 0 || duration_ms > game::constants::kMaxScriptEmotionMs) {
    luaL_argerror(args.state(), args.stack_index(2), "0 to 60000 ms");
  }
  ResolveUser(self, args.state())
      .socket()
      .SendPacket(net::packets::user::UserEmotionLocal(emotion, duration_ms));
  return ScriptArgs::Return();
}

}

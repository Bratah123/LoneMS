#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "command/command.h"
#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/timed_record.h"
#include "game/constants/instance/black_heaven_constants.h"
#include "game/constants/script/script_constants.h"
#include "game/quest/quest_demand.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/quest_info.h"

namespace lonems::command {

namespace {

namespace constants = game::constants;

constexpr std::string_view kBlackHeavenStoryKey = "black_heaven";
constexpr std::string_view kBlackHeavenCheckpointKey = "cp";
constexpr std::string_view kBlackHeavenActClearPrefix =
    "story.black_heaven.act";
constexpr std::string_view kBlackHeavenFailPrefix = "story.black_heaven.fail.";
constexpr size_t kMaxStoryChapterKeyLength = 32;
constexpr int32_t kStoryCommandSpeaker = 9010000;
constexpr std::string_view kQuestExEmptyValue = "\"\"";
constexpr size_t kMaxQuestExValueLength = 64;
constexpr int32_t kBlackHeavenActCount = constants::kBlockbusterActCount;

std::string_view StoryQuestStateName(const game::quest::QuestState state) {
  switch (state) {
    case game::quest::QuestState::kNone:
      return "not started";
    case game::quest::QuestState::kPerform:
      return "in progress";
    case game::quest::QuestState::kComplete:
      return "completed";
  }
  return "unknown";
}

game::quest::QuestState StoryQuestState(const user::User& user,
                                        const uint16_t quest_id) {
  return game::quest::GetQuestState(user.character_data(), quest_id);
}

void CompleteStoryQuest(user::User& user, const uint16_t quest_id) {
  if (StoryQuestState(user, quest_id) != game::quest::QuestState::kComplete) {
    user.quests().CompleteQuestWithoutAct(quest_id);
  }
}

bool ForceStartStoryQuest(user::User& user, const uint16_t quest_id) {
  const game::quest::QuestState state = StoryQuestState(user, quest_id);
  if (state == game::quest::QuestState::kPerform) {
    return true;
  }
  if (state == game::quest::QuestState::kComplete) {
    user.quests().ResetQuestWithoutAct(quest_id);
  }
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(quest_id);
  if (quest == nullptr) {
    user.quests().SetQuestRecord(quest_id, {});
    return true;
  }
  const user::QuestRequest request{
      .npc_template_id = constants::kBlockbusterActNpc,
      .selection = -1,
      .force = true};
  return user.quests()
             .StartQuest(*quest, request, util::NowUnixMillis())
             .result == user::QuestActResult::kDone;
}

bool IsStoryChapterKey(const std::string_view key) {
  return !key.empty() && key.size() <= kMaxStoryChapterKeyLength &&
         std::ranges::all_of(key, [](const char letter) {
           return (letter >= 'a' && letter <= 'z') ||
                  (letter >= 'A' && letter <= 'Z') ||
                  (letter >= '0' && letter <= '9') || letter == '_';
         });
}

bool IsQuestExCommandText(const std::string_view text, const size_t cap) {
  return !text.empty() && text.size() <= cap &&
         text.find_first_of("=;") == std::string_view::npos;
}

void RunBlackHeavenAct(const CommandContext& context,
                       const std::span<const std::string_view> args) {
  const std::optional<int32_t> act =
      args.size() >= 2 && args.size() <= 3 ? ParseNumber<int32_t>(args[1])
                                           : std::nullopt;
  if (!act || *act < 1 || *act > kBlackHeavenActCount ||
      (args.size() == 3 && !IsStoryChapterKey(args[2]))) {
    context.Reply("Usage: {}bh act <1-{}> [chapter key]", kCommandPrefix,
                  kBlackHeavenActCount);
    return;
  }
  user::User& user = context.user();
  CompleteStoryQuest(user, constants::kBlackHeavenStoryStartQuest);
  for (int32_t earlier = 1; earlier < *act; ++earlier) {
    CompleteStoryQuest(user, static_cast<uint16_t>(
                                 constants::kBlockbusterActQuestBase +
                                 earlier - 1));
  }
  if (StoryQuestState(user, constants::kBlackHeavenStoryQuest) ==
      game::quest::QuestState::kNone) {
    static_cast<void>(
        ForceStartStoryQuest(user, constants::kBlackHeavenStoryQuest));
  }
  const auto act_quest =
      static_cast<uint16_t>(constants::kBlockbusterActQuestBase + *act - 1);
  if (!ForceStartStoryQuest(user, act_quest)) {
    context.Reply("Act {} (quest {}) could not be started.", *act, act_quest);
    return;
  }
  if (args.size() == 3) {
    user.quests().SetQuestEx(act_quest, kBlackHeavenCheckpointKey, args[2]);
  } else {
    static_cast<void>(
        user.quests().RemoveQuestEx(act_quest, kBlackHeavenCheckpointKey));
  }
  util::LogWarn("[Command] {} {} forces Black Heaven act {}{}",
                user.character_data().character_stat().character_name,
                user.character_id(), *act,
                args.size() == 3 ? std::format(" at chapter {}", args[2])
                                 : std::string());
  if (!server::StartQuestScript(context.server(), user,
                                constants::kBlockbusterActNpc, act_quest,
                                server::QuestScriptPhase::kStart)) {
    context.Reply("Act {} started, but quest {} has no start script.", *act,
                  act_quest);
    return;
  }
  context.Reply("Act {} started.", *act);
}

void ShowBlackHeavenInfo(const CommandContext& context) {
  const user::User& user = context.user();
  const auto now = std::chrono::system_clock::now();
  const game::character::CharacterRecords& records =
      user.character_data().records();
  for (int32_t act = 1; act <= kBlackHeavenActCount; ++act) {
    const auto quest_id =
        static_cast<uint16_t>(constants::kBlockbusterActQuestBase + act - 1);
    const std::string_view checkpoint =
        user.character_data().GetQuestEx(quest_id, kBlackHeavenCheckpointKey);
    const int64_t clears = game::character::GetTimedRecord(
        records, std::format("{}{}", kBlackHeavenActClearPrefix, act),
        game::character::TimedRecordPeriod::kLifetime, now);
    context.Reply("Act {} ({}): {}, cp {}, {} clears.", act, quest_id,
                  StoryQuestStateName(StoryQuestState(user, quest_id)),
                  checkpoint.empty() ? std::string_view("-") : checkpoint,
                  clears);
  }
  for (const game::character::TimedRecord& record : records.timed_records) {
    if (record.record_key.view().starts_with(kBlackHeavenFailPrefix) &&
        game::character::IsLiveTimedRecord(record, now)) {
      context.Reply("{} = {}.", record.record_key.view(), record.value);
    }
  }
  context.Reply("Story resets left this period: {}.",
                user.quests().StoryResetsLeft(kBlackHeavenStoryKey, now));
}

std::optional<std::pair<uint16_t, server::QuestScriptPhase>>
ParseQuestScriptName(const std::string_view name) {
  constexpr std::string_view kQuestScriptPrefix = "q";
  constexpr char kStartSuffix = 's';
  constexpr char kEndSuffix = 'e';
  if (!name.starts_with(kQuestScriptPrefix) ||
      name.size() <= kQuestScriptPrefix.size() + 1) {
    return std::nullopt;
  }
  const char suffix = name.back();
  if (suffix != kStartSuffix && suffix != kEndSuffix) {
    return std::nullopt;
  }
  const std::optional<uint16_t> quest_id = ParseNumber<uint16_t>(
      name.substr(kQuestScriptPrefix.size(),
                  name.size() - kQuestScriptPrefix.size() - 1));
  if (!quest_id || *quest_id == 0) {
    return std::nullopt;
  }
  return std::pair(*quest_id, suffix == kStartSuffix
                                  ? server::QuestScriptPhase::kStart
                                  : server::QuestScriptPhase::kEnd);
}

bool RunQuestScriptByName(const CommandContext& context,
                          const std::string_view name) {
  const auto parsed = ParseQuestScriptName(name);
  if (!parsed) {
    return false;
  }
  const auto [quest_id, phase] = *parsed;
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(quest_id);
  int32_t demand_npc = 0;
  if (quest != nullptr) {
    demand_npc = phase == server::QuestScriptPhase::kStart
                     ? quest->start_demand().npc()
                     : quest->complete_demand().npc();
  }
  return server::StartQuestScript(
      context.server(), context.user(),
      demand_npc != 0 ? demand_npc : kStoryCommandSpeaker, quest_id, phase);
}

}

LONEMS_COMMAND("bh", kTester, "<act <1-6> [chapter] | reset | info>",
               "Black Heaven story: jump to an act, reset it, or show it.") {
  const std::span<const std::string_view> args = context.args();
  if (!args.empty() && args[0] == "act") {
    RunBlackHeavenAct(context, args);
    return;
  }
  if (args.size() == 1 && args[0] == "reset") {
    const bool reset = context.user().quests().ResetStory(
        kBlackHeavenStoryKey, std::chrono::system_clock::now(), true);
    context.Reply(reset ? "Black Heaven reset."
                        : "Black Heaven not reset: acts 1-6 must all be "
                          "completed, or the timed record list is full.");
    return;
  }
  if (args.size() == 1 && args[0] == "info") {
    ShowBlackHeavenInfo(context);
    return;
  }
  context.Reply("Usage: {}bh <act <1-6> [chapter] | reset | info>",
                kCommandPrefix);
}

LONEMS_COMMAND("script", kTester,
               "<npc <name> [speaker id] | quest <q<id>s|q<id>e> | field "
               "<name>>",
               "Runs a named script on you.") {
  const std::span<const std::string_view> args = context.args();
  const bool npc = args.size() >= 2 && args.size() <= 3 && args[0] == "npc";
  const bool quest = args.size() == 2 && args[0] == "quest";
  const bool field = args.size() == 2 && args[0] == "field";
  const std::optional<int32_t> speaker =
      npc && args.size() == 3 ? ParseNumber<int32_t>(args[2])
                              : std::optional(kStoryCommandSpeaker);
  if (!(npc || quest || field) || !speaker ||
      args[1].size() > constants::kMaxScriptPathLength) {
    context.Reply(
        "Usage: {}script <npc <name> [speaker id] | quest <q<id>s|q<id>e> | "
        "field <name>>",
        kCommandPrefix);
    return;
  }
  bool started = false;
  if (npc) {
    started =
        server::RunNamedNpcScript(context.server(), context.user(), args[1],
                                  *speaker);
  } else if (quest) {
    started = RunQuestScriptByName(context, args[1]);
  } else {
    started = server::RunNamedFieldScript(context.server(), context.user(),
                                          args[1]);
  }
  if (started) {
    context.Reply("Script {} {} started.", args[0], args[1]);
    return;
  }
  context.Reply(
      "Script {} {} did not start (no such script, a bad name or a "
      "conversation is open).",
      args[0], args[1]);
}

LONEMS_COMMAND("questex", kTester, "<quest id> [key [value | \"\"]]",
               "Shows a QuestEx record, or sets or removes one key.") {
  const std::span<const std::string_view> args = context.args();
  const std::optional<uint16_t> quest_id =
      !args.empty() && args.size() <= 3 ? ParseNumber<uint16_t>(args[0])
                                        : std::nullopt;
  if (!quest_id || *quest_id == 0 ||
      (args.size() >= 2 &&
       !IsQuestExCommandText(args[1], constants::kMaxQuestExKeyLength)) ||
      (args.size() == 3 && args[2] != kQuestExEmptyValue &&
       !IsQuestExCommandText(args[2], kMaxQuestExValueLength))) {
    context.Reply("Usage: {}questex <quest id> [key [value | \"\"]]",
                  kCommandPrefix);
    return;
  }
  user::User& user = context.user();
  if (args.size() == 1) {
    const std::string_view value =
        user.character_data().GetQuestExValue(*quest_id);
    context.Reply("QuestEx {}: {}", *quest_id,
                  value.empty() ? std::string_view("(none)") : value);
    return;
  }
  if (args.size() == 2) {
    context.Reply("QuestEx {} {} = {}", *quest_id, args[1],
                  user.character_data().GetQuestEx(*quest_id, args[1]));
    return;
  }
  if (args[2] == kQuestExEmptyValue) {
    if (user.quests().RemoveQuestEx(*quest_id, args[1])) {
      context.Reply("QuestEx {} {} removed.", *quest_id, args[1]);
    } else {
      context.Reply("QuestEx {} has no key {}.", *quest_id, args[1]);
    }
    return;
  }
  user.quests().SetQuestEx(*quest_id, args[1], args[2]);
  context.Reply("QuestEx {} {} = {}.", *quest_id, args[1], args[2]);
}

}

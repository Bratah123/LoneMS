#include "game/quest/quest_demand.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/constants/job/a_burster_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/temporary_stat.h"
#include "util/ascii.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/quest_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::quest {

namespace {

using character::CharacterData;

constexpr std::array<uint16_t, 6> kEncounterCompletionRecords = {
    24072, 24084, 25569, 25587, 25649, 25661};
constexpr std::string_view kEncounterCompleted = "1";
constexpr std::array<uint16_t, 2> kAllInfoExCompletionQuests = {25500, 25566};

struct CompletionField {
  uint16_t quest_id = 0;
  int32_t field_id = 0;
};
// Quests whose empty complete demand ends only in one field
constexpr std::array<CompletionField, 2> kCompletionFields = {{
    {.quest_id = 1800, .field_id = 310010000},
    {.quest_id = 23610, .field_id = 230050000},
}};

// CQuestMan::CheckStartDemand 0xBFA120: done on weekday w, back in 8 - w days
constexpr int64_t kWeeklyRepeatReopenBase = 8;
// CQuestMan::CheckStartDemand 0xBFA120: done on Sunday (w = 0), back in 1 day
constexpr int64_t kWeeklyRepeatSundayDelay = 1;
// Check.img start / end dates are YYYYMMDDHHMM, some stop at the hour
constexpr size_t kDateMinuteDigits = 12;
constexpr size_t kDateHourDigits = 10;
constexpr int64_t kDateHourScale = 100;
constexpr int64_t kDateFieldScale = 100;

constexpr auto kStartDemandKeys = std::to_array<std::string_view>({
    "npc",           "lvmin",
    "lvmax",         "interval",
    "dayByDay",      "weeklyRepeat",
    "pop",           "gender",
    "start",         "end",
    "job",           "fieldEnter",
    "quest",         "item",
    "order",         "normalAutoStart",
    "infoNumber",    "completeNpcAutoGuide",
    "interval_t",    "dayByDay_t",
    "dayN_t",        "start_t",
    "end_t",         "startscript",
    "subJobFlags",   "infoex",
    "QuestOrOption", "QuestRecordAndOption",
    "ItemOrOption",  "notInTeleportItemLimitedField",
    "skill",         "buff",
    "exceptbuff",    "dressChanged",
});

constexpr auto kCompleteDemandKeys = std::to_array<std::string_view>({
    "npc",           "lvmin",
    "lvmax",         "interval",
    "dayByDay",      "weeklyRepeat",
    "pop",           "gender",
    "start",         "end",
    "job",           "fieldEnter",
    "quest",         "item",
    "order",         "normalAutoStart",
    "infoNumber",    "completeNpcAutoGuide",
    "interval_t",    "dayByDay_t",
    "dayN_t",        "start_t",
    "end_t",         "mob",
    "endmeso",       "endscript",
    "subJobFlags",   "infoex",
    "QuestOrOption", "QuestRecordAndOption",
    "ItemOrOption",  "buff",
    "exceptbuff",    "dressChanged",
    "npcSpeech",
});

// FIELDOPT_TELEPORTITEMLIMIT, the CField+860 bit the key names
constexpr int32_t kFieldOptTeleportItemLimit = 0x40;
// get_job_category: job % 1000 / 100 is 9 for the GM jobs
constexpr int32_t kGmJobCategory = 9;
// SubJobFlags is a bit per sub job (1 explorer, 2 dual blade)
constexpr int16_t kSubJobFlagBits = 32;
// CQuestMan::CheckStartDemand 0xBFA120 infoex cond: 0 equal, 1 and 2 numeric
enum class InfoExCondition : int32_t {
  kEqual = 0,
  kAtLeast = 1,
  kAtMost = 2,
};
// RegisterDemand 0xC0C2E1: only exactly StringPool 7803 allows a higher level
constexpr std::string_view kSkillLevelOrHigher = "or higher";
// is_making_skill: the profession skills, 92xx0000
constexpr int32_t kMakingSkillCategory = 92;
constexpr int32_t kSkillCategoryDivisor = 1'000'000;
constexpr char kBuffItemSeparator = ';';

bool OnlyKeys(const wz::WzProperty node,
              const std::span<const std::string_view> allowed) {
  size_t unknown_keys = 0;
  for (const wz::WzProperty child : node) {
    unknown_keys += std::ranges::contains(allowed, child.name()) ? 0 : 1;
  }
  return unknown_keys == 0;
}

std::chrono::sys_days DayOf(const int64_t unix_millis) {
  return std::chrono::floor<std::chrono::days>(
      std::chrono::sys_time<std::chrono::milliseconds>(
          std::chrono::milliseconds(unix_millis)));
}

int64_t DayNumber(const int64_t unix_millis) {
  return DayOf(unix_millis).time_since_epoch().count();
}

// The YYYYMMDDHHMM number Check.img start / end dates are written in (UTC)
int64_t DateNumber(const int64_t unix_millis) {
  const std::chrono::sys_days day = DayOf(unix_millis);
  const std::chrono::year_month_day date(day);
  const std::chrono::hh_mm_ss time(
      std::chrono::milliseconds(unix_millis) -
      std::chrono::duration_cast<std::chrono::milliseconds>(
          day.time_since_epoch()));
  int64_t number = static_cast<int32_t>(date.year());
  number = (number * kDateFieldScale) + static_cast<uint32_t>(date.month());
  number = (number * kDateFieldScale) + static_cast<uint32_t>(date.day());
  number = (number * kDateFieldScale) + time.hours().count();
  return (number * kDateFieldScale) + time.minutes().count();
}

bool ParseDateNumber(const std::string_view text, int64_t& out) {
  int64_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc() || end != text.data() + text.size()) {
    return false;
  }
  if (text.size() == kDateMinuteDigits) {
    out = value;
    return true;
  }
  if (text.size() == kDateHourDigits) {
    out = value * kDateHourScale;
    return true;
  }
  return false;
}

bool InDateWindow(const wz::QuestDemand& demand, const int64_t now) {
  const int64_t today = DateNumber(now);
  int64_t bound = 0;
  if (!demand.start().empty() &&
      (!ParseDateNumber(demand.start(), bound) || bound > today)) {
    return false;
  }
  if (!demand.end().empty() &&
      (!ParseDateNumber(demand.end(), bound) || bound < today)) {
    return false;
  }
  return true;
}

bool CanRepeat(const wz::QuestDemand& demand,
               const character::QuestComplete& done, const int64_t now) {
  if (demand.property["interval"].valid()) {
    return done.completed_at + (static_cast<int64_t>(demand.interval()) *
                                util::kMillisPerMinute) <=
           now;
  }
  const int64_t done_day = DayNumber(done.completed_at);
  if (demand.day_by_day() != 0) {
    return DayNumber(now) > done_day;
  }
  if (demand.weekly_repeat() != 0) {
    const int64_t done_weekday =
        std::chrono::weekday(DayOf(done.completed_at)).c_encoding();
    const int64_t delay = done_weekday == 0
                              ? kWeeklyRepeatSundayDelay
                              : kWeeklyRepeatReopenBase - done_weekday;
    return DayNumber(now) >= done_day + delay;
  }
  return false;
}

bool ParseInt64(const std::string_view text, int64_t& out) {
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), out);
  return error == std::errc() && end == text.data() + text.size();
}

// 0xBFA120 infoex: compares the infoNumber record (or one QuestEx key)
bool InfoExPasses(const wz::QuestInfoExDemand& required,
                  const std::string_view record) {
  if (record.empty()) {
    return false;
  }
  switch (static_cast<InfoExCondition>(required.cond)) {
    case InfoExCondition::kAtLeast:
    case InfoExCondition::kAtMost: {
      int64_t need = 0;
      int64_t have = 0;
      if (!ParseInt64(required.value, need) || !ParseInt64(record, have)) {
        return false;
      }
      return static_cast<InfoExCondition>(required.cond) ==
                     InfoExCondition::kAtLeast
                 ? need <= have
                 : need >= have;
    }
    case InfoExCondition::kEqual:
      break;
  }
  return util::EqualsIgnoreCase(required.value, record);
}

bool CheckInfoEx(const wz::QuestDemand& demand,
                 const QuestDemandContext& context, const uint16_t quest_id,
                 const bool require_all = false) {
  if (demand.info_ex.empty()) {
    return true;
  }
  const int32_t info_number = demand.info_number();
  const uint16_t record_quest =
      info_number > 0 && std::cmp_less_equal(
                             info_number, std::numeric_limits<uint16_t>::max())
          ? static_cast<uint16_t>(info_number)
          : quest_id;
  const auto passes = [&](const wz::QuestInfoExDemand& required) {
    const std::string_view record =
        required.ex_variable.empty()
            ? context.character.GetQuest(record_quest)
            : context.character.GetQuestEx(record_quest, required.ex_variable);
    return InfoExPasses(required, record);
  };
  return require_all || demand.quest_record_and_option() != 0
             ? std::ranges::all_of(demand.info_ex, passes)
             : std::ranges::any_of(demand.info_ex, passes);
}

bool IsMakingSkill(const int32_t skill_id) {
  return skill_id / kSkillCategoryDivisor == kMakingSkillCategory &&
         skill_id % skill::kSkillsPerRoot == 0;
}

// CSkillInfo::IsSkillVisible 0xCD6350 without its fixed id exclusions
bool IsSkillVisible(const CharacterData& character, const int32_t skill_id) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  const auto& stat = character.character_stat();
  if (entry == nullptr ||
      !skill::IsSkillVisible(stat.job, stat.sub_job, skill_id)) {
    return false;
  }
  return !entry->invisible() || character.GetSkillRecord(skill_id) != nullptr ||
         skill::GetEquipmentSkillLevel(character, skill_id) > 0;
}

// CQuestMan::CheckStartDemand 0xBFA120: acquire 0 needs the skill not visible
bool SkillDemandPasses(const wz::QuestSkillDemand& required,
                       const CharacterData& character) {
  const bool making = IsMakingSkill(required.id);
  if (required.acquire == 0) {
    return making ? skill::GetSkillLevel(character, required.id).level <= 0
                  : !IsSkillVisible(character, required.id);
  }
  if (!making && !IsSkillVisible(character, required.id)) {
    return false;
  }
  if (required.level <= 0) {
    return true;
  }
  const int32_t level = skill::GetSkillLevel(character, required.id).level;
  return required.level_condition == kSkillLevelOrHigher
             ? level >= required.level
             : level == required.level;
}

// SecondaryStat::IsSetted 0x414DE0 on the reason an item buff sets
bool HasItemBuff(const QuestDemandContext& context, const int32_t item_id) {
  return context.temporary_stats != nullptr &&
         std::ranges::contains(context.temporary_stats->entries(), -item_id,
                               &stat::TemporaryStatEntry::reason);
}

// buff needs every listed item buff set, exceptbuff needs none of them
bool BuffDemandPasses(const std::string_view items,
                      const QuestDemandContext& context, const bool set) {
  for (const auto token : std::views::split(items, kBuffItemSeparator)) {
    const std::string_view text(token.begin(), token.end());
    int32_t item_id = 0;
    if (std::from_chars(text.data(), text.data() + text.size(), item_id).ec !=
            std::errc() ||
        item_id == 0) {
      continue;
    }
    if (HasItemBuff(context, item_id) != set) {
      return false;
    }
  }
  return true;
}

bool CheckCommonDemand(const wz::QuestDemand& demand,
                       const QuestDemandContext& context,
                       const uint16_t quest_id, const bool skip_npc) {
  const CharacterData& character = context.character;
  const auto& stat = character.character_stat();
  if (!skip_npc && demand.npc() != 0 &&
      demand.npc() != context.npc_template_id &&
      !std::ranges::contains(demand.npc_speech, context.npc_template_id,
                             &wz::QuestNpcSpeech::npc)) {
    return false;
  }
  if (demand.lvmin() != 0 && stat.level < demand.lvmin()) {
    return false;
  }
  if (demand.lvmax() != 0 && stat.level > demand.lvmax()) {
    return false;
  }
  if (stat.pop < demand.pop()) {
    return false;
  }
  if (const wz::WzProperty gender = demand.property["gender"];
      gender.valid() &&
      gender.GetInt() != std::to_underlying(character::Gender::kNone) &&
      gender.GetInt() != stat.gender) {
    return false;
  }
  if (!demand.jobs.empty() &&
      stat.job % job::kJobRaceDivisor / job::kJobBranchDivisor !=
          kGmJobCategory &&
      std::ranges::find(demand.jobs, static_cast<int32_t>(stat.job)) ==
          demand.jobs.end()) {
    return false;
  }
  if (demand.property["subJobFlags"].valid() &&
      (stat.sub_job < 0 || stat.sub_job >= kSubJobFlagBits ||
       ((1U << static_cast<uint32_t>(stat.sub_job)) &
        static_cast<uint32_t>(demand.sub_job_flags())) == 0)) {
    return false;
  }
  if (!demand.field_enter.empty() &&
      std::ranges::find(demand.field_enter, context.field_id) ==
          demand.field_enter.end()) {
    return false;
  }
  if (demand.property["notInTeleportItemLimitedField"].GetInt() != 0) {
    const wz::FieldTemplate* field =
        wz::FieldInfo::Get().GetField(context.field_id);
    if (field == nullptr ||
        (field->field_limit() & kFieldOptTeleportItemLimit) != 0) {
      return false;
    }
  }
  if (!InDateWindow(demand, context.now)) {
    return false;
  }
  const auto quest_passes = [&character](const wz::QuestRecord& required) {
    return required.id > 0 &&
           std::cmp_less_equal(required.id,
                               std::numeric_limits<uint16_t>::max()) &&
           std::cmp_equal(std::to_underlying(GetQuestState(
                              character, static_cast<uint16_t>(required.id))),
                          required.state);
  };
  if (!demand.quests.empty() &&
      !(demand.quest_or_option() != 0
            ? std::ranges::any_of(demand.quests, quest_passes)
            : std::ranges::all_of(demand.quests, quest_passes))) {
    return false;
  }
  const auto item_passes = [&character](const wz::QuestItemDemand& required) {
    const int32_t have = inventory::GetItemCount(character, required.id);
    if (required.count > 0) {
      return have >= required.count;
    }
    if (required.count < 0) {
      return have + required.count <= 0;
    }
    return have == 0;
  };
  if (!demand.items.empty() &&
      !(demand.item_or_option() != 0
            ? std::ranges::any_of(demand.items, item_passes)
            : std::ranges::all_of(demand.items, item_passes))) {
    return false;
  }
  if (!BuffDemandPasses(demand.buff(), context, true) ||
      !BuffDemandPasses(demand.exceptbuff(), context, false)) {
    return false;
  }
  return CheckInfoEx(demand, context, quest_id);
}

int32_t MobCount(const std::string_view value, const size_t index) {
  const size_t offset = index * kMobCountDigits;
  if (offset + kMobCountDigits > value.size()) {
    return 0;
  }
  int32_t count = 0;
  const char* first = value.data() + offset;
  const auto [end, error] =
      std::from_chars(first, first + kMobCountDigits, count);
  return error == std::errc() && end == first + kMobCountDigits ? count : 0;
}

}  // namespace

QuestState GetQuestState(const CharacterData& character,
                         const uint16_t quest_id) {
  if (std::ranges::find(character.quest_records(), quest_id,
                        &character::QuestRecord::quest_id) !=
      character.quest_records().end()) {
    return QuestState::kPerform;
  }
  if (std::ranges::find(character.quest_complete(), quest_id,
                        &character::QuestComplete::quest_id) !=
      character.quest_complete().end()) {
    return QuestState::kComplete;
  }
  return QuestState::kNone;
}

bool CanStartAgain(const wz::QuestTemplate& quest,
                   const CharacterData& character, const int64_t now) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const auto& completes = character.quest_complete();
  const auto done = std::ranges::find(completes, quest_id,
                                      &character::QuestComplete::quest_id);
  return done == completes.end() || CanRepeat(quest.start_demand(), *done, now);
}

bool CheckStartDemand(const wz::QuestTemplate& quest,
                      const QuestDemandContext& context) {
  const wz::QuestDemand& demand = quest.start_demand();
  if (!OnlyKeys(demand.property, kStartDemandKeys) ||
      quest.time_limit2() != 0) {
    return false;
  }
  // 0xBFA1AF: QuestInfo blocked fills CQuestMan+0xAC, and those never start
  if (quest.blocked() != 0) {
    return false;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (GetQuestState(context.character, quest_id) == QuestState::kPerform ||
      !CanStartAgain(quest, context.character, context.now)) {
    return false;
  }
  if (!std::ranges::all_of(demand.skills, [&](const auto& required) {
        return SkillDemandPasses(required, context.character);
      })) {
    return false;
  }
  return CheckCommonDemand(
      demand, context, quest_id,
      IsAutoStartQuest(quest) && context.npc_template_id == 0);
}

bool IsAutoStartQuest(const wz::QuestTemplate& quest) {
  return quest.auto_start() != 0 ||
         quest.start_demand().normal_auto_start() != 0 ||
         quest.auto_accept() != 0;
}

// Auto complete mode 2 0x167D310 sends Eskalade, who lives in the Soul Ring
bool IsJobQuestNpc(const int32_t job, const int32_t npc_template_id) {
  return npc_template_id == constants::kEskaladeNpc &&
         job::IsAngelicBursterJob(job);
}

bool CheckCompleteDemand(const wz::QuestTemplate& quest,
                         const QuestDemandContext& context) {
  const wz::QuestDemand& demand = quest.complete_demand();
  if (!OnlyKeys(demand.property, kCompleteDemandKeys)) {
    return false;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const auto& records = context.character.quest_records();
  const auto record =
      std::ranges::find(records, quest_id, &character::QuestRecord::quest_id);
  if (record == records.end() ||
      context.character.character_stat().money < demand.endmeso()) {
    return false;
  }
  if (std::ranges::contains(kEncounterCompletionRecords, quest_id) &&
      record->value != kEncounterCompleted) {
    return false;
  }
  if (const auto* bound = std::ranges::find(kCompletionFields, quest_id,
                                            &CompletionField::quest_id);
      bound != kCompletionFields.end() && bound->field_id != context.field_id) {
    return false;
  }
  if (std::ranges::contains(kAllInfoExCompletionQuests, quest_id) &&
      !CheckInfoEx(demand, context, quest_id, true)) {
    return false;
  }
  for (size_t index = 0; index < demand.mobs.size(); ++index) {
    if (MobCount(record->value, index) < demand.mobs[index].count) {
      return false;
    }
  }
  if (!demand.npc_speech.empty()) {
    const std::string_view talked =
        context.character.GetQuestEx(quest_id, kNpcSpeechQuestExKey);
    if (!std::ranges::all_of(demand.npc_speech,
                             [talked](const wz::QuestNpcSpeech& entry) {
                               return IsTalkedNpcSpeech(talked, entry);
                             })) {
      return false;
    }
  }
  return CheckCommonDemand(
      demand, context, quest_id,
      quest.auto_complete() != 0 && context.npc_template_id == 0);
}

bool IsTalkedNpcSpeech(const std::string_view talked,
                       const wz::QuestNpcSpeech& entry) {
  const int64_t wanted =
      (static_cast<int64_t>(entry.npc) * kNpcSpeechOrderBase) + entry.order;
  for (const auto token : std::views::split(talked, kNpcSpeechSeparator)) {
    const std::string_view text(token.begin(), token.end());
    int64_t value = 0;
    if (ParseInt64(text, value) && value == wanted) {
      return true;
    }
  }
  return false;
}

bool CanTalkNpcSpeech(const wz::QuestDemand& demand,
                      const CharacterData& character,
                      const std::string_view talked, const size_t index) {
  if (index >= demand.npc_speech.size()) {
    return false;
  }
  const wz::QuestNpcSpeech& entry = demand.npc_speech[index];
  if (IsTalkedNpcSpeech(talked, entry)) {
    return false;
  }
  for (const wz::QuestNpcSpeech& earlier : demand.npc_speech.first(index)) {
    if (!IsTalkedNpcSpeech(talked, earlier)) {
      return false;
    }
  }
  return std::ranges::all_of(
      demand.items, [&](const wz::QuestItemDemand& required) {
        return required.order >= entry.order || required.count <= 0 ||
               inventory::GetItemCount(character, required.id) >=
                   required.count;
      });
}

bool IsDemandSupported(const wz::QuestTemplate& quest, const bool start) {
  return start
             ? OnlyKeys(quest.start_demand().property, kStartDemandKeys)
             : OnlyKeys(quest.complete_demand().property, kCompleteDemandKeys);
}

std::span<const std::string_view> SupportedDemandKeys(const bool start) {
  return start ? std::span<const std::string_view>(kStartDemandKeys)
               : std::span<const std::string_view>(kCompleteDemandKeys);
}

}  // namespace lonems::game::quest

#include "game/quest/quest_demand.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "util/ascii.h"
#include "wz/field_info.h"
#include "wz/quest_info.h"

namespace lonems::game::quest {

namespace {

using character::CharacterData;

constexpr int64_t kMillisPerMinute = 60'000;
// sub_BFA120 weeklyRepeat: done on weekday w, it reopens 8 - w days later
constexpr int64_t kWeeklyRepeatReopenBase = 8;
// sub_BFA120 weeklyRepeat: done on a Sunday (w = 0), it reopens a day later
constexpr int64_t kWeeklyRepeatSundayDelay = 1;
// Check.img start / end dates are YYYYMMDDHHMM, some stop at the hour
constexpr size_t kDateMinuteDigits = 12;
constexpr size_t kDateHourDigits = 10;
constexpr int64_t kDateHourScale = 100;
constexpr int64_t kDateFieldScale = 100;
// QuestRecord value: each mob demand's kill count is 3 digits in list order
constexpr size_t kMobCountDigits = 3;

// FIELDOPT_TELEPORTITEMLIMIT, the CField+860 bit the key names
constexpr int32_t kFieldOptTeleportItemLimit = 0x40;
// get_job_category: job % 1000 / 100 is 9 for the GM jobs
constexpr int32_t kGmJobCategory = 9;
constexpr int32_t kJobRaceDivisor = 1000;
constexpr int32_t kJobBranchDivisor = 100;
// SubJobFlags is a bit per sub job (1 explorer, 2 dual blade)
constexpr int16_t kSubJobFlagBits = 32;
// CQuestMan::CheckStartDemand 0xBFA120 infoex cond: 0 equal, 1 and 2 numeric
enum class InfoExCondition : int32_t {
  kEqual = 0,
  kAtLeast = 1,
  kAtMost = 2,
};

template <typename Record>
const Record* FindSortedRecord(const std::span<const Record> records,
                               const uint16_t quest_id) {
  const auto it =
      std::ranges::lower_bound(records, quest_id, {}, &Record::quest_id);
  return it != records.end() && it->quest_id == quest_id ? &*it : nullptr;
}

template <typename Value>
std::string_view RecordValueView(const Value& value) {
  if constexpr (requires { value.view(); }) {
    return value.view();
  } else {
    return value;
  }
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
  if (demand.has_interval) {
    return done.completed_at +
               (static_cast<int64_t>(demand.interval()) * kMillisPerMinute) <=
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
                 const QuestDemandContext& context, const uint16_t quest_id) {
  const std::span<const wz::QuestInfoExDemand> info_ex = demand.info_ex();
  if (info_ex.empty()) {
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
  return demand.quest_record_and_option() != 0
             ? std::ranges::all_of(info_ex, passes)
             : std::ranges::any_of(info_ex, passes);
}

bool CheckCommonDemand(const wz::QuestDemand& demand,
                       const QuestDemandContext& context,
                       const uint16_t quest_id, const bool skip_npc) {
  const CharacterData& character = context.character;
  const auto& stat = character.character_stat();
  if (!skip_npc && demand.npc() != 0 &&
      demand.npc() != context.npc_template_id) {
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
  if (demand.has_gender) {
    const int32_t gender = demand.gender();
    if (gender != static_cast<int32_t>(character::Gender::kNone) &&
        std::cmp_not_equal(gender, stat.gender)) {
      return false;
    }
  }
  const std::span<const int32_t> jobs = demand.jobs();
  if (!jobs.empty() &&
      stat.job % kJobRaceDivisor / kJobBranchDivisor != kGmJobCategory &&
      std::ranges::find(jobs, static_cast<int32_t>(stat.job)) == jobs.end()) {
    return false;
  }
  if (demand.has_sub_job_flags &&
      (stat.sub_job < 0 || stat.sub_job >= kSubJobFlagBits ||
       ((1U << static_cast<uint32_t>(stat.sub_job)) &
        static_cast<uint32_t>(demand.sub_job_flags())) == 0)) {
    return false;
  }
  const std::span<const int32_t> field_enter = demand.field_enter();
  if (!field_enter.empty() &&
      std::ranges::find(field_enter, context.field_id) == field_enter.end()) {
    return false;
  }
  if (demand.not_in_teleport_item_limited_field() != 0) {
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
           static_cast<int32_t>(
               GetQuestState(character, static_cast<uint16_t>(required.id))) ==
               required.state;
  };
  const std::span<const wz::QuestRecord> quests = demand.quests();
  if (!quests.empty() &&
      !(demand.quest_or_option() != 0
            ? std::ranges::any_of(quests, quest_passes)
            : std::ranges::all_of(quests, quest_passes))) {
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
  const std::span<const wz::QuestItemDemand> items = demand.items();
  if (!items.empty() &&
      !(demand.item_or_option() != 0
            ? std::ranges::any_of(items, item_passes)
            : std::ranges::all_of(items, item_passes))) {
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
  if (FindSortedRecord(character.quest_records(), quest_id) != nullptr) {
    return QuestState::kPerform;
  }
  if (FindSortedRecord(character.quest_complete(), quest_id) != nullptr) {
    return QuestState::kComplete;
  }
  return QuestState::kNone;
}

bool CanStartAgain(const wz::QuestTemplate& quest,
                   const CharacterData& character, const int64_t now) {
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const character::QuestComplete* done =
      FindSortedRecord(character.quest_complete(), quest_id);
  return done == nullptr || CanRepeat(quest.start_demand(), *done, now);
}

bool CheckStartDemand(const wz::QuestTemplate& quest,
                      const QuestDemandContext& context) {
  const wz::QuestDemand& demand = quest.start_demand();
  if (!demand.supported || quest.time_limit() != 0 ||
      quest.time_limit2() != 0) {
    return false;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  if (GetQuestState(context.character, quest_id) == QuestState::kPerform ||
      !CanStartAgain(quest, context.character, context.now)) {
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

bool CheckCompleteDemand(const wz::QuestTemplate& quest,
                         const QuestDemandContext& context) {
  const wz::QuestDemand& demand = quest.complete_demand();
  if (!demand.supported) {
    return false;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const character::QuestRecord* record =
      FindSortedRecord(context.character.quest_records(), quest_id);
  if (record == nullptr ||
      context.character.character_stat().money < demand.endmeso()) {
    return false;
  }
  const std::string_view record_value = RecordValueView(record->value);
  const std::span<const wz::QuestMobDemand> mobs = demand.mobs();
  for (size_t index = 0; index < mobs.size(); ++index) {
    if (MobCount(record_value, index) < mobs[index].count) {
      return false;
    }
  }
  return CheckCommonDemand(
      demand, context, quest_id,
      quest.auto_complete() != 0 && context.npc_template_id == 0);
}

bool IsDemandSupported(const wz::QuestTemplate& quest, const bool start) {
  return start ? quest.start_demand().supported
               : quest.complete_demand().supported;
}

std::span<const std::string_view> SupportedDemandKeys(const bool start) {
  return start ? std::span<const std::string_view>(wz::kSupportedStartDemandKeys)
               : std::span<const std::string_view>(
                     wz::kSupportedCompleteDemandKeys);
}

}  // namespace lonems::game::quest

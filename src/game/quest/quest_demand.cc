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
#include "game/character/inventory.h"
#include "game/item/item_slot.h"
#include "wz/quest_info.h"
#include "wz/wz_package.h"

namespace lonems::game::quest {

namespace {

using character::CharacterData;

constexpr int64_t kMillisPerMinute = 60'000;
// sub_BFA120 weeklyRepeat: done on weekday w, it reopens 8 - w days later.
constexpr int64_t kWeeklyRepeatReopenBase = 8;
// sub_BFA120 weeklyRepeat: done on a Sunday (w = 0), it reopens a day later.
constexpr int64_t kWeeklyRepeatSundayDelay = 1;
// Check.img start / end dates are YYYYMMDDHHMM, some stop at the hour.
constexpr size_t kDateMinuteDigits = 12;
constexpr size_t kDateHourDigits = 10;
constexpr int64_t kDateHourScale = 100;
constexpr int64_t kDateFieldScale = 100;
// QuestRecord value: each mob demand's kill count is 3 digits in list order.
constexpr size_t kMobCountDigits = 3;
// Item id / 1000000 is the inventory tab (1 equip to 5 cash).
constexpr int32_t kItemIdTabDivisor = 1'000'000;

constexpr auto kStartDemandKeys = std::to_array<std::string_view>({
    "npc",        "lvmin",
    "lvmax",      "interval",
    "dayByDay",   "weeklyRepeat",
    "pop",        "gender",
    "start",      "end",
    "job",        "fieldEnter",
    "quest",      "item",
    "order",      "normalAutoStart",
    "infoNumber", "completeNpcAutoGuide",
    "interval_t", "dayByDay_t",
    "dayN_t",     "start_t",
    "end_t",      "startscript",
});

constexpr auto kCompleteDemandKeys = std::to_array<std::string_view>({
    "npc",        "lvmin",
    "lvmax",      "interval",
    "dayByDay",   "weeklyRepeat",
    "pop",        "gender",
    "start",      "end",
    "job",        "fieldEnter",
    "quest",      "item",
    "order",      "normalAutoStart",
    "infoNumber", "completeNpcAutoGuide",
    "interval_t", "dayByDay_t",
    "dayN_t",     "start_t",
    "end_t",      "mob",
    "endmeso",    "endscript",
});

constexpr auto kApplicableActKeys =
    std::to_array<std::string_view>({"npc", "nextQuest", "npcAct", "order"});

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

// The YYYYMMDDHHMM number Check.img start / end dates are written in (UTC).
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

int32_t CountItem(const CharacterData& character, const int32_t item_id) {
  const int32_t tab = item_id / kItemIdTabDivisor;
  if (tab < static_cast<int32_t>(character::InventoryType::kEquip) ||
      tab > static_cast<int32_t>(character::InventoryType::kCash)) {
    return 0;
  }
  int32_t count = 0;
  character.inventory(static_cast<character::InventoryType>(tab))
      .ForEachItem([&](const character::InventoryItem& slot) {
        if (slot.position < 1 || item::Base(slot.item).item_id != item_id) {
          return;
        }
        const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot.item);
        count += bundle != nullptr ? bundle->number : 1;
      });
  return count;
}

bool CanRepeat(const wz::QuestDemand& demand,
               const character::QuestComplete& done, const int64_t now) {
  if (demand.property["interval"].valid()) {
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

bool CheckCommonDemand(const wz::QuestDemand& demand,
                       const QuestDemandContext& context) {
  const CharacterData& character = context.character;
  const auto& stat = character.character_stat();
  if (demand.npc() != 0 && demand.npc() != context.npc_template_id) {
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
      gender.GetInt() != static_cast<int32_t>(character::Gender::kNone) &&
      gender.GetInt() != stat.gender) {
    return false;
  }
  if (!demand.jobs.empty() &&
      std::ranges::find(demand.jobs, static_cast<int32_t>(stat.job)) ==
          demand.jobs.end()) {
    return false;
  }
  if (!demand.field_enter.empty() &&
      std::ranges::find(demand.field_enter, context.field_id) ==
          demand.field_enter.end()) {
    return false;
  }
  if (!InDateWindow(demand, context.now)) {
    return false;
  }
  for (const wz::QuestRecord& required : demand.quests) {
    if (required.id <= 0 ||
        std::cmp_greater(required.id, std::numeric_limits<uint16_t>::max()) ||
        static_cast<int32_t>(GetQuestState(
            character, static_cast<uint16_t>(required.id))) != required.state) {
      return false;
    }
  }
  return std::ranges::all_of(
      demand.items, [&character](const wz::QuestItemDemand& required) {
        const int32_t have = CountItem(character, required.id);
        return required.count > 0 ? have >= required.count : have == 0;
      });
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

bool CheckStartDemand(const wz::QuestTemplate& quest,
                      const QuestDemandContext& context) {
  const wz::QuestDemand& demand = quest.start_demand();
  if (!OnlyKeys(demand.property, kStartDemandKeys) || quest.time_limit() != 0 ||
      quest.time_limit2() != 0) {
    return false;
  }
  const auto quest_id = static_cast<uint16_t>(quest.quest_id());
  const auto& completes = context.character.quest_complete();
  const auto done = std::ranges::find(completes, quest_id,
                                      &character::QuestComplete::quest_id);
  if (GetQuestState(context.character, quest_id) == QuestState::kPerform ||
      (done != completes.end() && !CanRepeat(demand, *done, context.now))) {
    return false;
  }
  return CheckCommonDemand(demand, context);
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
  for (size_t index = 0; index < demand.mobs.size(); ++index) {
    if (MobCount(record->value, index) < demand.mobs[index].count) {
      return false;
    }
  }
  return CheckCommonDemand(demand, context);
}

bool IsActApplicable(const wz::QuestAct& act) {
  return OnlyKeys(act.property, kApplicableActKeys);
}

}  // namespace lonems::game::quest

#include "wz/waiting_lines_boss_info.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

constexpr std::string_view kWaitingTypeEvent = "event";
constexpr std::string_view kWaitingTypeBoss = "boss";

struct Range {
  size_t offset = 0;
  size_t count = 0;
};

struct PendingExcept {
  int32_t job_category = 0;
  Range quests;
};

struct PendingGrade {
  WaitingLinesBossGradeInfo grade;
  Range demand;
  Range excepts;
};

struct PendingBoss {
  int32_t boss_index = 0;
  std::string name;
  Range grades;
};

std::optional<int32_t> ParseId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

std::optional<WaitingQueueType> ParseWaitingType(const std::string_view text) {
  if (text == kWaitingTypeBoss) {
    return WaitingQueueType::kBoss;
  }
  if (text == kWaitingTypeEvent) {
    return WaitingQueueType::kEvent;
  }
  return std::nullopt;
}

Range ReadQuests(const WzProperty demand,
                 std::vector<WaitingLinesQuestIdState>& quests) {
  Range range{.offset = quests.size(), .count = 0};
  for (const WzProperty quest : demand) {
    const std::optional<int32_t> quest_id = ParseId(quest.name());
    if (!quest_id || *quest_id <= 0 ||
        std::cmp_greater(*quest_id, std::numeric_limits<uint16_t>::max())) {
      continue;
    }
    quests.push_back({.quest_id = static_cast<uint16_t>(*quest_id),
                      .state = std::string(quest.GetString())});
    ++range.count;
  }
  return range;
}

template <typename T>
std::span<const T> SpanOf(const std::vector<T>& values, const Range range) {
  return std::span<const T>(values).subspan(range.offset, range.count);
}

}  // namespace

std::span<const WaitingLinesQuestIdState>
WaitingLinesBossGradeInfo::DemandQuestsFor(const int32_t job) const {
  const int32_t job_category = job / 100;
  for (const WaitingLinesExceptJobQuest& except : except_job_quests) {
    if (except.job_category == job_category) {
      return except.quests;
    }
  }
  return demand_quests;
}

WaitingLinesBossInfo WaitingLinesBossInfo::Load(const WzPackage& etc_wz) {
  WaitingLinesBossInfo info;
  std::vector<PendingBoss> bosses;
  std::vector<PendingGrade> grades;
  std::vector<PendingExcept> excepts;
  for (const WzProperty boss : etc_wz.root()["BossParty.img"]) {
    const std::optional<int32_t> boss_index = ParseId(boss.name());
    if (!boss_index) {
      continue;
    }
    PendingBoss pending{.boss_index = *boss_index,
                        .name = std::string(boss["info"].GetString()),
                        .grades = {.offset = grades.size(), .count = 0}};
    for (const WzProperty grade : boss) {
      if (!ParseId(grade.name())) {
        continue;
      }
      const WzProperty demand = grade["QuestDamand"];
      PendingGrade entry{
          .grade = {.boss_index = *boss_index,
                    .difficulty = grade.GetInt("difficulty", 0),
                    .level_min = grade.GetInt("levelMin", 0),
                    .level_max =
                        grade.GetInt("levelMax", kWaitingLinesDefaultLevelMax),
                    .waiting_queue_id = static_cast<uint32_t>(
                        grade.GetInt("waitingQueueID", 0)),
                    .waiting_queue_type =
                        ParseWaitingType(grade["waitingType"].GetString()),
                    .req_item = grade.GetInt("reqItem", 0),
                    .demand_quests = {},
                    .except_job_quests = {}},
          .demand = ReadQuests(demand, info.quests_),
          .excepts = {.offset = excepts.size(), .count = 0}};
      for (const WzProperty except : demand["Except"]) {
        const std::optional<int32_t> job_category = ParseId(except.name());
        if (!job_category) {
          continue;
        }
        excepts.push_back({.job_category = *job_category,
                           .quests = ReadQuests(except, info.quests_)});
        ++entry.excepts.count;
      }
      grades.push_back(entry);
      ++pending.grades.count;
    }
    bosses.push_back(std::move(pending));
  }
  info.quests_.shrink_to_fit();
  info.excepts_.reserve(excepts.size());
  for (const PendingExcept& except : excepts) {
    info.excepts_.push_back({.job_category = except.job_category,
                             .quests = SpanOf(info.quests_, except.quests)});
  }
  info.grades_.reserve(grades.size());
  for (PendingGrade& grade : grades) {
    grade.grade.demand_quests = SpanOf(info.quests_, grade.demand);
    grade.grade.except_job_quests = SpanOf(info.excepts_, grade.excepts);
    info.grades_.push_back(grade.grade);
  }
  std::ranges::sort(info.grades_, {},
                    [](const WaitingLinesBossGradeInfo& grade) {
                      return std::tuple(grade.boss_index, grade.difficulty);
                    });
  info.bosses_.reserve(bosses.size());
  for (PendingBoss& boss : bosses) {
    const auto first =
        std::ranges::lower_bound(info.grades_, boss.boss_index, {},
                                 &WaitingLinesBossGradeInfo::boss_index);
    const auto offset = static_cast<size_t>(first - info.grades_.begin());
    info.bosses_.push_back(
        {.boss_index = boss.boss_index,
         .name = std::move(boss.name),
         .grades = SpanOf(info.grades_,
                          {.offset = offset, .count = boss.grades.count})});
  }
  std::ranges::sort(info.bosses_, {}, &WaitingLinesBoss::boss_index);
  return info;
}

const WaitingLinesBossInfo& WaitingLinesBossInfo::Get() {
  return GameData::Get().waiting_lines_boss_info();
}

const WaitingLinesBossGradeInfo* WaitingLinesBossInfo::GetBossCon(
    const int32_t boss_index, const int32_t difficulty) const {
  const auto found = std::ranges::lower_bound(
      grades_, std::tuple(boss_index, difficulty), {},
      [](const WaitingLinesBossGradeInfo& grade) {
        return std::tuple(grade.boss_index, grade.difficulty);
      });
  return found != grades_.end() && found->boss_index == boss_index &&
                 found->difficulty == difficulty
             ? &*found
             : nullptr;
}

const WaitingLinesBossGradeInfo*
WaitingLinesBossInfo::GetBossGradeInfoByWaitingQueueID(
    const uint32_t waiting_queue_id) const {
  const auto found = std::ranges::find(
      grades_, waiting_queue_id, &WaitingLinesBossGradeInfo::waiting_queue_id);
  return found != grades_.end() ? &*found : nullptr;
}

const WaitingLinesBoss* WaitingLinesBossInfo::GetBossInfo(
    const int32_t boss_index) const {
  const auto found = std::ranges::lower_bound(bosses_, boss_index, {},
                                              &WaitingLinesBoss::boss_index);
  return found != bosses_.end() && found->boss_index == boss_index ? &*found
                                                                   : nullptr;
}

}  // namespace lonems::wz

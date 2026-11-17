#include "game/boss/boss_entry.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/timed_record.h"
#include "game/constants/boss_entry_constants.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/quest/quest_demand.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/waiting_lines_boss_info.h"

namespace lonems::game::boss {

namespace {

using character::TimedRecordPeriod;

constexpr size_t kMaxBossEntryNameLength = 64;
constexpr std::string_view kBossEntryRootTable = "boss";
constexpr std::array<std::string_view, 5> kBossEntryGroupFields = {
    "name", "boss_party", "limit", "period", "difficulties"};

BossEntryInfo& MutableBossEntryInfo() {
  static BossEntryInfo info;
  return info;
}

bool IsBossEntryKeyChar(const char letter) {
  return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') ||
         letter == '_';
}

bool IsValidBossEntryGroupKey(const std::string_view key) {
  return !key.empty() && key.size() <= constants::kMaxBossEntryGroupKeyLength &&
         std::ranges::all_of(key, IsBossEntryKeyChar);
}

struct ParsedBossEntryGroup {
  BossEntryGroup group;
  toml::source_region source;
};

class BossEntryLoader {
 public:
  explicit BossEntryLoader(std::string path) : path_(std::move(path)) {}

  void Error(const toml::source_region& source, const std::string_view key,
             const std::string_view message) {
    errors_.push_back(
        std::format("{}:{}: {}: {}", path_, source.begin.line, key, message));
  }

  void FileError(const std::string_view message) {
    errors_.push_back(std::format("{}: {}", path_, message));
  }

  [[nodiscard]] const std::string& path() const { return path_; }
  [[nodiscard]] std::vector<std::string> TakeErrors() {
    return std::move(errors_);
  }

 private:
  std::string path_;
  std::vector<std::string> errors_;
};

std::string BossEntryFieldName(const std::string_view key,
                               const std::string_view field) {
  return std::format("{}.{}.{}", kBossEntryRootTable, key, field);
}

const toml::node* RequiredBossEntryField(BossEntryLoader& loader,
                                         const toml::table& table,
                                         const std::string_view key,
                                         const std::string_view field) {
  const toml::node* node = table.get(field);
  if (node == nullptr) {
    loader.Error(table.source(), BossEntryFieldName(key, field),
                 "is required");
  }
  return node;
}

std::optional<int64_t> ReadBossEntryInt(BossEntryLoader& loader,
                                        const toml::table& table,
                                        const std::string_view key,
                                        const std::string_view field,
                                        const int64_t min, const int64_t max) {
  const toml::node* node = RequiredBossEntryField(loader, table, key, field);
  if (node == nullptr) {
    return std::nullopt;
  }
  const std::optional<int64_t> value = node->value_exact<int64_t>();
  if (!value) {
    loader.Error(node->source(), BossEntryFieldName(key, field),
                 "must be an integer");
    return std::nullopt;
  }
  if (*value < min || *value > max) {
    loader.Error(node->source(), BossEntryFieldName(key, field),
                 std::format("{} is out of range {}..{}", *value, min, max));
    return std::nullopt;
  }
  return value;
}

std::optional<std::string> ReadBossEntryString(BossEntryLoader& loader,
                                               const toml::table& table,
                                               const std::string_view key,
                                               const std::string_view field) {
  const toml::node* node = RequiredBossEntryField(loader, table, key, field);
  if (node == nullptr) {
    return std::nullopt;
  }
  std::optional<std::string> value = node->value_exact<std::string>();
  if (!value) {
    loader.Error(node->source(), BossEntryFieldName(key, field),
                 "must be a string");
  }
  return value;
}

bool CheckBossEntryFields(BossEntryLoader& loader, const toml::table& table,
                          const std::string_view key) {
  bool known = true;
  for (auto&& [field, node] : table) {
    if (!std::ranges::contains(kBossEntryGroupFields, field.str())) {
      loader.Error(node.source(), BossEntryFieldName(key, field.str()),
                   "unknown key (valid: name, boss_party, limit, period, "
                   "difficulties)");
      known = false;
    }
  }
  return known;
}

std::optional<TimedRecordPeriod> ParseBossEntryPeriod(
    const std::string_view text) {
  if (text == "day") {
    return TimedRecordPeriod::kDay;
  }
  if (text == "week") {
    return TimedRecordPeriod::kWeek;
  }
  return std::nullopt;
}

bool BossHasDifficulty(const wz::WaitingLinesBoss& boss,
                       const int64_t difficulty) {
  return std::ranges::any_of(
      boss.grades, [difficulty](const wz::WaitingLinesBossGradeInfo& grade) {
        return grade.difficulty == difficulty;
      });
}

bool ReadBossEntryDifficulties(BossEntryLoader& loader,
                               const toml::table& table,
                               const std::string_view key,
                               const wz::WaitingLinesBoss* boss,
                               std::vector<int32_t>& out) {
  const toml::node* node = table.get("difficulties");
  if (node == nullptr) {
    return true;
  }
  const std::string field = BossEntryFieldName(key, "difficulties");
  const toml::array* array = node->as_array();
  if (array == nullptr || array->empty()) {
    loader.Error(node->source(), field,
                 "must be a non-empty array of difficulties, or left out to "
                 "cover every difficulty");
    return false;
  }
  bool valid = true;
  for (const toml::node& entry : *array) {
    const std::optional<int64_t> difficulty = entry.value_exact<int64_t>();
    if (!difficulty || !std::in_range<int32_t>(*difficulty)) {
      loader.Error(entry.source(), field, "each difficulty must be an integer");
      valid = false;
      continue;
    }
    if (boss != nullptr && !BossHasDifficulty(*boss, *difficulty)) {
      loader.Error(entry.source(), field,
                   std::format("boss {} has no difficulty {} in BossParty.img",
                               boss->boss_index, *difficulty));
      valid = false;
      continue;
    }
    if (std::ranges::contains(out, static_cast<int32_t>(*difficulty))) {
      loader.Error(entry.source(), field,
                   std::format("difficulty {} is listed twice", *difficulty));
      valid = false;
      continue;
    }
    out.push_back(static_cast<int32_t>(*difficulty));
  }
  return valid;
}

std::optional<BossEntryGroup> ParseBossEntryGroup(BossEntryLoader& loader,
                                                  const std::string_view key,
                                                  const toml::node& node) {
  const toml::table* table = node.as_table();
  if (table == nullptr) {
    loader.Error(node.source(), std::format("{}.{}", kBossEntryRootTable, key),
                 "must be a [boss.<key>] table");
    return std::nullopt;
  }
  bool valid = CheckBossEntryFields(loader, *table, key);
  if (!IsValidBossEntryGroupKey(key)) {
    loader.Error(table->source(),
                 std::format("{}.{}", kBossEntryRootTable, key),
                 std::format("a group key is 1 to {} characters of a-z, 0-9 "
                             "and _",
                             constants::kMaxBossEntryGroupKeyLength));
    valid = false;
  }
  BossEntryGroup group;
  group.key = std::string(key);
  group.record_key =
      std::string(constants::kBossEntryRecordPrefix) + std::string(key);
  const std::optional<std::string> name =
      ReadBossEntryString(loader, *table, key, "name");
  if (name && (name->empty() || name->size() > kMaxBossEntryNameLength)) {
    loader.Error(table->source(), BossEntryFieldName(key, "name"),
                 std::format("must be 1 to {} characters",
                             kMaxBossEntryNameLength));
    valid = false;
  } else if (name) {
    group.name = *name;
  } else {
    valid = false;
  }
  const std::optional<int64_t> limit = ReadBossEntryInt(
      loader, *table, key, "limit", 1, constants::kMaxBossEntryLimit);
  group.limit = limit ? static_cast<int32_t>(*limit) : 0;
  valid = valid && limit.has_value();
  const std::optional<std::string> period_text =
      ReadBossEntryString(loader, *table, key, "period");
  const std::optional<TimedRecordPeriod> period =
      period_text ? ParseBossEntryPeriod(*period_text) : std::nullopt;
  if (period_text && !period) {
    loader.Error(table->get("period")->source(),
                 BossEntryFieldName(key, "period"),
                 std::format("{} is not day or week", *period_text));
  }
  group.period = period.value_or(TimedRecordPeriod::kDay);
  valid = valid && period.has_value();
  const std::optional<int64_t> boss_index =
      ReadBossEntryInt(loader, *table, key, "boss_party", 0,
                       std::numeric_limits<int32_t>::max());
  const wz::WaitingLinesBoss* boss = nullptr;
  if (boss_index) {
    group.boss_index = static_cast<int32_t>(*boss_index);
    boss = wz::WaitingLinesBossInfo::Get().GetBossInfo(group.boss_index);
    if (boss == nullptr) {
      loader.Error(table->get("boss_party")->source(),
                   BossEntryFieldName(key, "boss_party"),
                   std::format("boss {} is not in BossParty.img",
                               group.boss_index));
    }
  }
  valid = valid && boss != nullptr;
  valid = ReadBossEntryDifficulties(loader, *table, key, boss,
                                    group.difficulties) &&
          valid;
  if (!valid) {
    return std::nullopt;
  }
  return group;
}

std::vector<int32_t> ClaimedDifficulties(const BossEntryGroup& group) {
  if (!group.difficulties.empty()) {
    return group.difficulties;
  }
  std::vector<int32_t> claimed;
  if (const wz::WaitingLinesBoss* boss =
          wz::WaitingLinesBossInfo::Get().GetBossInfo(group.boss_index)) {
    for (const wz::WaitingLinesBossGradeInfo& grade : boss->grades) {
      claimed.push_back(grade.difficulty);
    }
  }
  return claimed;
}

void CheckBossEntryClaims(BossEntryLoader& loader,
                          const std::span<const ParsedBossEntryGroup> parsed) {
  for (size_t index = 0; index < parsed.size(); ++index) {
    const BossEntryGroup& group = parsed[index].group;
    for (const int32_t difficulty : ClaimedDifficulties(group)) {
      for (size_t earlier = 0; earlier < index; ++earlier) {
        const BossEntryGroup& other = parsed[earlier].group;
        if (other.boss_index == group.boss_index &&
            other.CoversDifficulty(difficulty)) {
          loader.Error(parsed[index].source,
                       std::format("{}.{}", kBossEntryRootTable, group.key),
                       std::format("boss {} difficulty {} is already claimed "
                                   "by group {}",
                                   group.boss_index, difficulty, other.key));
        }
      }
    }
  }
}

std::optional<toml::table> ParseBossEntryFile(
    BossEntryLoader& loader, const std::filesystem::path& path) {
  std::error_code error;
  if (!std::filesystem::is_regular_file(path, error)) {
    loader.FileError("the boss entry file does not exist");
    return std::nullopt;
  }
  toml::parse_result parsed = toml::parse_file(loader.path());
  if (!parsed) {
    const toml::parse_error& parse_error = parsed.error();
    loader.Error(parse_error.source(), "", parse_error.description());
    return std::nullopt;
  }
  return std::move(parsed).table();
}

std::vector<BossEntryGroup> LoadBossEntryGroups(
    BossEntryLoader& loader, const std::filesystem::path& path) {
  const std::optional<toml::table> root = ParseBossEntryFile(loader, path);
  if (!root) {
    return {};
  }
  for (auto&& [key, node] : *root) {
    if (key.str() != kBossEntryRootTable) {
      loader.Error(node.source(), key.str(), "unknown key (valid: boss)");
    }
  }
  const toml::node* boss_node = root->get(kBossEntryRootTable);
  if (boss_node == nullptr) {
    return {};
  }
  const toml::table* boss_table = boss_node->as_table();
  if (boss_table == nullptr) {
    loader.Error(boss_node->source(), kBossEntryRootTable,
                 "must be a [boss] table of [boss.<key>] groups");
    return {};
  }
  if (boss_table->size() > constants::kMaxBossEntryGroups) {
    loader.Error(boss_table->source(), kBossEntryRootTable,
                 std::format("{} groups is more than the {} allowed",
                             boss_table->size(),
                             constants::kMaxBossEntryGroups));
    return {};
  }
  std::vector<ParsedBossEntryGroup> parsed;
  for (auto&& [key, node] : *boss_table) {
    if (std::optional<BossEntryGroup> group =
            ParseBossEntryGroup(loader, key.str(), node)) {
      parsed.push_back(
          {.group = std::move(*group), .source = node.source()});
    }
  }
  CheckBossEntryClaims(loader, parsed);
  std::vector<BossEntryGroup> groups;
  groups.reserve(parsed.size());
  for (ParsedBossEntryGroup& entry : parsed) {
    groups.push_back(std::move(entry.group));
  }
  return groups;
}

}

bool BossEntryGroup::CoversDifficulty(const int32_t difficulty) const {
  return difficulties.empty() ||
         std::ranges::contains(difficulties, difficulty);
}

BossEntryLoadResult BossEntryInfo::Load(const std::filesystem::path& path) {
  BossEntryLoader loader(path.generic_string());
  std::vector<BossEntryGroup> groups = LoadBossEntryGroups(loader, path);
  BossEntryLoadResult result{.group_count = 0, .errors = loader.TakeErrors()};
  if (result.errors.empty()) {
    result.group_count = groups.size();
    MutableBossEntryInfo().groups_ = std::move(groups);
  }
  return result;
}

const BossEntryInfo& BossEntryInfo::Get() { return MutableBossEntryInfo(); }

const BossEntryGroup* BossEntryInfo::Find(const std::string_view key) const {
  const auto found = std::ranges::find(groups_, key, &BossEntryGroup::key);
  return found == groups_.end() ? nullptr : &*found;
}

const BossEntryGroup* BossEntryInfo::FindByGrade(
    const int32_t boss_index, const int32_t difficulty) const {
  const auto found =
      std::ranges::find_if(groups_, [&](const BossEntryGroup& group) {
        return group.boss_index == boss_index &&
               group.CoversDifficulty(difficulty);
      });
  return found == groups_.end() ? nullptr : &*found;
}

std::filesystem::path BossEntryPathFromEnvironment() {
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / constants::kBossEntryDataFile;
}

int32_t BossEntriesUsed(const character::CharacterRecords& records,
                        const BossEntryGroup& group,
                        const std::chrono::system_clock::time_point now) {
  const int64_t used =
      character::GetTimedRecord(records, group.record_key, group.period, now);
  return static_cast<int32_t>(
      std::clamp<int64_t>(used, 0, int64_t{group.limit}));
}

int32_t BossEntriesLeft(const character::CharacterRecords& records,
                        const BossEntryGroup& group,
                        const std::chrono::system_clock::time_point now) {
  return group.limit - BossEntriesUsed(records, group, now);
}

void CountBossEntry(user::User& user, const BossEntryGroup& group,
                    const std::chrono::system_clock::time_point now) {
  if (!user.AddTimedRecord(group.record_key, group.period, 1, now)) {
    util::LogWarn("[BossEntry] {} was not charged for {}",
                  user.character_id(), group.key);
  }
}

const user::User* FirstBossEntryBlocked(
    const user::User& user, const BossEntryGroup& group, const bool with_party,
    const std::chrono::system_clock::time_point now) {
  const auto has_none_left = [&group, now](const user::User& candidate) {
    return BossEntriesLeft(candidate.character_data().records(), group, now) <=
           0;
  };
  if (has_none_left(user)) {
    return &user;
  }
  const field::Field* origin = user.field();
  if (!with_party || origin == nullptr || user.party_members().party_id == 0) {
    return nullptr;
  }
  for (const uint32_t member : user.party_members().character_ids) {
    if (member == 0 || member == user.character_id()) {
      continue;
    }
    const user::User* other = origin->user_pool().Find(member);
    if (other != nullptr && has_none_left(*other)) {
      return other;
    }
  }
  return nullptr;
}

bool MeetsBossGrade(const user::User& user,
                    const wz::WaitingLinesBossGradeInfo& grade) {
  const character::CharacterData& character = user.character_data();
  const character::CharacterStat& stat = character.character_stat();
  if (!grade.IsAllowedLevel(stat.level)) {
    return false;
  }
  return std::ranges::all_of(
      grade.DemandQuestsFor(stat.job),
      [&character](const wz::WaitingLinesQuestIdState& quest) {
        return quest.state == wz::kQuestDemandComplete
                   ? quest::GetQuestState(character, quest.quest_id) ==
                         quest::QuestState::kComplete
                   : character.GetQuest(quest.quest_id) == quest.state;
      });
}

const user::User* FirstBossGradeBlocked(
    const user::User& user, const wz::WaitingLinesBossGradeInfo& grade,
    const bool with_party) {
  if (!MeetsBossGrade(user, grade)) {
    return &user;
  }
  const field::Field* origin = user.field();
  if (!with_party || origin == nullptr || user.party_members().party_id == 0) {
    return nullptr;
  }
  for (const uint32_t member : user.party_members().character_ids) {
    if (member == 0 || member == user.character_id()) {
      continue;
    }
    const user::User* other = origin->user_pool().Find(member);
    if (other != nullptr && !MeetsBossGrade(*other, grade)) {
      return other;
    }
  }
  return nullptr;
}

std::string BossEntryBlockedText(
    const BossEntryGroup& group, const std::string_view name,
    const std::chrono::system_clock::time_point now) {
  if (group.period == TimedRecordPeriod::kDay) {
    return std::format("{} has already hit the entry limit for today.", name);
  }
  return std::format("{} has already entered {} {} {}.", name, group.name,
                     group.limit == 1 ? std::string("1 time")
                                      : std::format("{} times", group.limit),
                     BossEntryResetText(group, now));
}

std::string TimeUntilResetText(
    const TimedRecordPeriod period,
    const std::chrono::system_clock::time_point now) {
  const std::chrono::minutes wait =
      std::max(std::chrono::ceil<std::chrono::minutes>(
                   character::NextTimedRecordReset(period, now) - now),
               std::chrono::minutes(1));
  const auto days = std::chrono::floor<std::chrono::days>(wait);
  const auto hours = std::chrono::floor<std::chrono::hours>(wait - days);
  const auto minutes = wait - days - hours;
  if (days.count() > 0) {
    return std::format("{}d {}h", days.count(), hours.count());
  }
  return std::format("{}h {}m", hours.count(), minutes.count());
}

std::string BossEntryResetText(
    const BossEntryGroup& group,
    const std::chrono::system_clock::time_point now) {
  return std::format(
      "{} (resets in {})",
      group.period == TimedRecordPeriod::kWeek ? "this week" : "today",
      TimeUntilResetText(group.period, now));
}

}

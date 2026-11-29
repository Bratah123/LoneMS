#include "game/quest/story_reset.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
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
#include "game/constants/quest/story_reset_constants.h"
#include "game/quest/quest_demand.h"
#include "util/load_error.h"
#include "util/toml_reader.h"
#include "wz/quest_info.h"

namespace lonems::game::quest {

namespace {

using character::TimedRecordPeriod;
using StoryResetReader = util::TomlReader<util::LoadError>;

constexpr std::string_view kStoryResetRootTable = "story";
constexpr std::array<std::string_view, 6> kStoryResetGroupKeys = {
    "name",   "period",        "requires_completed",
    "quests", "quest_ex_keys", "clear_timed"};
constexpr std::array<std::string_view, 2> kStoryResetQuestExFields = {"quest",
                                                                      "keys"};
constexpr size_t kStoryResetRangeBounds = 2;

StoryResetTable& MutableStoryResetTable() {
  static StoryResetTable table;
  return table;
}

bool IsStoryResetKeyChar(const char letter) {
  return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') ||
         letter == '_';
}

bool IsValidStoryResetGroupKey(const std::string_view key) {
  return !key.empty() &&
         key.size() <= constants::kMaxStoryResetGroupKeyLength &&
         std::ranges::all_of(key, IsStoryResetKeyChar);
}

bool IsValidStoryResetQuestExKey(const std::string_view key) {
  return !key.empty() &&
         key.size() <= constants::kMaxStoryResetQuestExKeyLength &&
         key.find_first_of("=;") == std::string_view::npos;
}

std::optional<TimedRecordPeriod> ParseStoryResetPeriod(
    const std::string_view text) {
  if (text == "day") {
    return TimedRecordPeriod::kDay;
  }
  if (text == "week") {
    return TimedRecordPeriod::kWeek;
  }
  return std::nullopt;
}

std::optional<uint16_t> ReadStoryResetQuestId(StoryResetReader& reader,
                                              const toml::node& node,
                                              const std::string_view field) {
  const std::optional<int64_t> value = node.value_exact<int64_t>();
  if (!value || *value <= 0 || !std::in_range<uint16_t>(*value)) {
    reader.Error(node, field, "must be a quest id from 1 to 65535");
    return std::nullopt;
  }
  return static_cast<uint16_t>(*value);
}

const toml::array* ReadStoryResetList(StoryResetReader& reader,
                                      const toml::table& table,
                                      const std::string_view key,
                                      const std::string& field,
                                      const size_t min_count,
                                      const size_t max_count) {
  const toml::node* node = table.get(key);
  if (node == nullptr) {
    if (min_count > 0) {
      reader.Error(table, field, "is required");
    }
    return nullptr;
  }
  const toml::array* list = node->as_array();
  if (list == nullptr || list->size() < min_count ||
      list->size() > max_count) {
    reader.Error(*node, field,
                 std::format("must be a list of {} to {} entries", min_count,
                             max_count));
    return nullptr;
  }
  return list;
}

void ReadStoryResetRequired(StoryResetReader& reader, const toml::table& table,
                            const std::string& name, StoryResetGroup& group) {
  const std::string field = std::format("{}.requires_completed", name);
  const toml::array* list =
      ReadStoryResetList(reader, table, "requires_completed", field, 0,
                         constants::kMaxStoryResetRequiredQuests);
  if (list == nullptr) {
    return;
  }
  for (const toml::node& entry : *list) {
    const std::optional<uint16_t> quest_id =
        ReadStoryResetQuestId(reader, entry, field);
    if (!quest_id) {
      continue;
    }
    if (wz::QuestInfo::Get().GetQuest(*quest_id) == nullptr) {
      reader.Error(entry, field,
                   std::format("quest {} is not in Quest.wz", *quest_id));
      continue;
    }
    if (std::ranges::contains(group.required_completed, *quest_id)) {
      reader.Error(entry, field,
                   std::format("quest {} is listed twice", *quest_id));
      continue;
    }
    group.required_completed.push_back(*quest_id);
  }
}

void ReadStoryResetRange(StoryResetReader& reader, const toml::node& entry,
                         const std::string& field, StoryResetGroup& group) {
  const toml::array* bounds = entry.as_array();
  if (bounds == nullptr || bounds->size() != kStoryResetRangeBounds) {
    reader.Error(entry, field, "a range is [<first id>, <last id>]");
    return;
  }
  const std::optional<uint16_t> first =
      ReadStoryResetQuestId(reader, *bounds->get(0), field);
  const std::optional<uint16_t> last =
      ReadStoryResetQuestId(reader, *bounds->get(1), field);
  if (!first || !last) {
    return;
  }
  if (*first > *last) {
    reader.Error(entry, field,
                 std::format("range [{}, {}] runs backwards", *first, *last));
    return;
  }
  if (group.quests.size() + (*last - *first + 1) >
      constants::kMaxStoryResetQuests) {
    reader.Error(entry, field,
                 std::format("the ranges hold more than {} quests",
                             constants::kMaxStoryResetQuests));
    return;
  }
  for (uint32_t quest_id = *first; quest_id <= *last; ++quest_id) {
    if (std::ranges::contains(group.quests, quest_id)) {
      reader.Error(entry, field,
                   std::format("quest {} is in two ranges", quest_id));
      return;
    }
    group.quests.push_back(static_cast<uint16_t>(quest_id));
  }
}

void ReadStoryResetQuests(StoryResetReader& reader, const toml::table& table,
                          const std::string& name, StoryResetGroup& group) {
  const std::string field = std::format("{}.quests", name);
  const toml::array* list = ReadStoryResetList(
      reader, table, "quests", field, 1, constants::kMaxStoryResetQuestRanges);
  if (list == nullptr) {
    return;
  }
  for (const toml::node& entry : *list) {
    ReadStoryResetRange(reader, entry, field, group);
  }
}

std::optional<StoryResetQuestExKeys> ReadStoryResetQuestExRow(
    StoryResetReader& reader, const toml::node& node,
    const std::string& field) {
  const toml::table* table = node.as_table();
  if (table == nullptr) {
    reader.Error(node, field, "must be { quest = <id>, keys = [<key>, ...] }");
    return std::nullopt;
  }
  reader.CheckKeys(*table, kStoryResetQuestExFields, field);
  const toml::node* quest_node = table->get("quest");
  const toml::node* keys_node = table->get("keys");
  if (quest_node == nullptr || keys_node == nullptr) {
    reader.Error(*table, field, "needs both quest and keys");
    return std::nullopt;
  }
  const std::optional<uint16_t> quest_id =
      ReadStoryResetQuestId(reader, *quest_node, field);
  const toml::array* keys = keys_node->as_array();
  if (keys == nullptr || keys->empty() ||
      keys->size() > constants::kMaxStoryResetQuestExKeys) {
    reader.Error(*keys_node, field,
                 std::format("keys must be a list of 1 to {} QuestEx keys",
                             constants::kMaxStoryResetQuestExKeys));
    return std::nullopt;
  }
  StoryResetQuestExKeys row{.quest_id = quest_id.value_or(0), .keys = {}};
  for (const toml::node& entry : *keys) {
    const std::optional<std::string> key = entry.value_exact<std::string>();
    if (!key || !IsValidStoryResetQuestExKey(*key)) {
      reader.Error(entry, field,
                   std::format("a key is 1 to {} characters without = or ;",
                               constants::kMaxStoryResetQuestExKeyLength));
      continue;
    }
    if (std::ranges::contains(row.keys, *key)) {
      reader.Error(entry, field, std::format("key {} is listed twice", *key));
      continue;
    }
    row.keys.push_back(*key);
  }
  if (!quest_id) {
    return std::nullopt;
  }
  return row;
}

void ReadStoryResetQuestExKeys(StoryResetReader& reader,
                               const toml::table& table,
                               const std::string& name,
                               StoryResetGroup& group) {
  const std::string field = std::format("{}.quest_ex_keys", name);
  const toml::array* list =
      ReadStoryResetList(reader, table, "quest_ex_keys", field, 0,
                         constants::kMaxStoryResetQuestExRows);
  if (list == nullptr) {
    return;
  }
  for (const toml::node& entry : *list) {
    std::optional<StoryResetQuestExKeys> row =
        ReadStoryResetQuestExRow(reader, entry, field);
    if (!row) {
      continue;
    }
    if (std::ranges::contains(group.quest_ex_keys, row->quest_id,
                              &StoryResetQuestExKeys::quest_id)) {
      reader.Error(entry, field,
                   std::format("QuestEx {} is listed twice", row->quest_id));
      continue;
    }
    group.quest_ex_keys.push_back(std::move(*row));
  }
}

[[nodiscard]] bool CoversStoryResetMarks(const std::string_view prefix) {
  constexpr char kTimedKeySeparator = '.';
  if (constants::kStoryResetRecordPrefix.starts_with(prefix)) {
    return true;
  }
  return prefix.starts_with(constants::kStoryResetRecordPrefix) &&
         !prefix.substr(constants::kStoryResetRecordPrefix.size())
              .contains(kTimedKeySeparator);
}

void ReadStoryResetClearTimed(StoryResetReader& reader,
                              const toml::table& table,
                              const std::string& name,
                              StoryResetGroup& group) {
  const std::string field = std::format("{}.clear_timed", name);
  const toml::array* list =
      ReadStoryResetList(reader, table, "clear_timed", field, 0,
                         constants::kMaxStoryResetTimedPrefixes);
  if (list == nullptr) {
    return;
  }
  for (const toml::node& entry : *list) {
    const std::optional<std::string> prefix = entry.value_exact<std::string>();
    if (!prefix ||
        prefix->size() < constants::kMinStoryResetTimedPrefixLength ||
        !character::IsValidTimedRecordKey(*prefix)) {
      reader.Error(entry, field,
                   std::format("a prefix is {} to 48 characters of a-z, 0-9, "
                               "_ and .",
                               constants::kMinStoryResetTimedPrefixLength));
      continue;
    }
    if (CoversStoryResetMarks(*prefix)) {
      reader.Error(entry, field,
                   std::format("the prefix {} would clear the {}<key> reset "
                               "marks",
                               *prefix, constants::kStoryResetRecordPrefix));
      continue;
    }
    group.clear_timed.push_back(*prefix);
  }
}

void ReadStoryResetName(StoryResetReader& reader, const toml::table& table,
                        const std::string& name, StoryResetGroup& group) {
  const toml::node* name_node = table.get("name");
  if (name_node == nullptr) {
    reader.Error(table, name, "name is required");
    return;
  }
  const std::optional<std::string> text = name_node->value_exact<std::string>();
  if (!text || text->empty() ||
      text->size() > constants::kMaxStoryResetNameLength) {
    reader.Error(*name_node, name,
                 std::format("name must be 1 to {} characters",
                             constants::kMaxStoryResetNameLength));
    return;
  }
  group.name = *text;
}

std::optional<StoryResetGroup> ParseStoryResetGroup(StoryResetReader& reader,
                                                    const std::string_view key,
                                                    const toml::node& node) {
  const std::string name = std::format("{}.{}", kStoryResetRootTable, key);
  const toml::table* table = node.as_table();
  if (table == nullptr) {
    reader.Error(node, name, "must be a [story.<key>] table");
    return std::nullopt;
  }
  const size_t errors_before = reader.error_count();
  reader.CheckKeys(*table, kStoryResetGroupKeys, name);
  if (!IsValidStoryResetGroupKey(key)) {
    reader.Error(*table, name,
                 std::format("a group key is 1 to {} characters of a-z, 0-9 "
                             "and _",
                             constants::kMaxStoryResetGroupKeyLength));
  }
  StoryResetGroup group;
  group.key = std::string(key);
  ReadStoryResetName(reader, *table, name, group);
  const std::optional<std::string> period_text =
      reader.String(*table, "period");
  const std::optional<TimedRecordPeriod> period =
      period_text ? ParseStoryResetPeriod(*period_text) : std::nullopt;
  if (!period) {
    reader.Error(*table, name, "period must be day or week");
  }
  group.period = period.value_or(TimedRecordPeriod::kWeek);
  ReadStoryResetRequired(reader, *table, name, group);
  ReadStoryResetQuests(reader, *table, name, group);
  ReadStoryResetQuestExKeys(reader, *table, name, group);
  ReadStoryResetClearTimed(reader, *table, name, group);
  group.record_key =
      std::format("{}{}", constants::kStoryResetRecordPrefix, key);
  if (!character::IsValidTimedRecordKey(group.record_key)) {
    reader.Error(*table, name,
                 std::format("its mark {} is no valid timed record key",
                             group.record_key));
  }
  if (reader.error_count() != errors_before) {
    return std::nullopt;
  }
  return group;
}

std::vector<StoryResetGroup> LoadStoryResetGroups(
    StoryResetReader& reader, const std::filesystem::path& path) {
  std::error_code error;
  if (!std::filesystem::is_regular_file(path, error)) {
    reader.Error(0, "", "the story reset file does not exist");
    return {};
  }
  toml::parse_result parsed = toml::parse_file(reader.path());
  if (!parsed) {
    reader.Error(parsed.error().source(), "", parsed.error().description());
    return {};
  }
  const toml::table root = std::move(parsed).table();
  reader.CheckKeys(root, std::span(&kStoryResetRootTable, 1), "the file");
  const toml::node* story_node = root.get(kStoryResetRootTable);
  if (story_node == nullptr) {
    return {};
  }
  const toml::table* story_table = story_node->as_table();
  if (story_table == nullptr) {
    reader.Error(*story_node, kStoryResetRootTable,
                 "must be a [story] table of [story.<key>] groups");
    return {};
  }
  if (story_table->size() > constants::kMaxStoryResetGroups) {
    reader.Error(
        *story_table, kStoryResetRootTable,
        std::format("{} groups is more than the {} allowed",
                    story_table->size(), constants::kMaxStoryResetGroups));
    return {};
  }
  std::vector<StoryResetGroup> groups;
  for (auto&& [key, node] : *story_table) {
    if (std::optional<StoryResetGroup> group =
            ParseStoryResetGroup(reader, key.str(), node)) {
      groups.push_back(std::move(*group));
    }
  }
  return groups;
}

}

StoryResetLoadResult StoryResetTable::Load(const std::filesystem::path& path) {
  std::vector<util::LoadError> errors;
  StoryResetReader reader(path.generic_string(), errors);
  std::vector<StoryResetGroup> groups = LoadStoryResetGroups(reader, path);
  StoryResetLoadResult result;
  for (const util::LoadError& load_error : errors) {
    result.errors.push_back(load_error.ToString());
  }
  if (result.errors.empty()) {
    result.group_count = groups.size();
    MutableStoryResetTable().groups_ = std::move(groups);
  }
  return result;
}

const StoryResetTable& StoryResetTable::Get() {
  return MutableStoryResetTable();
}

const StoryResetGroup* StoryResetTable::Find(const std::string_view key) const {
  const auto found = std::ranges::find(groups_, key, &StoryResetGroup::key);
  return found == groups_.end() ? nullptr : &*found;
}

std::filesystem::path StoryResetPathFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_STORY_RESET_FILE",
                                       constants::kStoryResetDataFile);
}

bool StoryResetUsedThisPeriod(const character::CharacterRecords& records,
                              const StoryResetGroup& group,
                              const std::chrono::system_clock::time_point now) {
  return character::GetTimedRecord(records, group.record_key, group.period,
                                   now) != 0;
}

bool StoryResetRequirementsMet(const character::CharacterData& character,
                               const StoryResetGroup& group) {
  return std::ranges::all_of(
      group.required_completed, [&character](const uint16_t quest_id) {
        return GetQuestState(character, quest_id) == QuestState::kComplete;
      });
}

}

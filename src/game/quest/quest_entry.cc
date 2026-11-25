#include "game/quest/quest_entry.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "game/character/character_records.h"
#include "game/character/timed_record.h"
#include "game/constants/quest/quest_entry_constants.h"
#include "util/load_error.h"
#include "util/toml_reader.h"
#include "wz/quest_info.h"

namespace lonems::game::quest {

namespace {

using character::TimedRecordPeriod;
using QuestEntryReader = util::TomlReader<util::LoadError>;

constexpr std::string_view kQuestEntryRootTable = "quest";
constexpr std::array<std::string_view, 4> kQuestEntryGroupKeys = {
    "name", "period", "quests", "counters"};
constexpr std::array<std::string_view, 2> kQuestEntryCounterFields = {"quest",
                                                                      "keys"};

QuestEntryInfo& MutableQuestEntryInfo() {
  static QuestEntryInfo info;
  return info;
}

bool IsQuestEntryKeyChar(const char letter) {
  return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') ||
         letter == '_';
}

bool IsValidQuestEntryGroupKey(const std::string_view key) {
  return !key.empty() &&
         key.size() <= constants::kMaxQuestEntryGroupKeyLength &&
         std::ranges::all_of(key, IsQuestEntryKeyChar);
}

// QuestEx is one string of key=value pairs, so a key holds no separator
bool IsValidQuestEntryCounterKey(const std::string_view key) {
  return !key.empty() &&
         key.size() <= constants::kMaxQuestEntryCounterKeyLength &&
         key.find_first_of("=;") == std::string_view::npos;
}

std::optional<TimedRecordPeriod> ParseQuestEntryPeriod(
    const std::string_view text) {
  if (text == "day") {
    return TimedRecordPeriod::kDay;
  }
  if (text == "week") {
    return TimedRecordPeriod::kWeek;
  }
  return std::nullopt;
}

std::optional<uint16_t> ReadQuestEntryId(QuestEntryReader& reader,
                                         const toml::node& node,
                                         const std::string_view field,
                                         const bool must_be_quest) {
  const std::optional<int64_t> value = node.value_exact<int64_t>();
  if (!value || *value <= 0 || !std::in_range<uint16_t>(*value)) {
    reader.Error(node, field, "must be a quest id from 1 to 65535");
    return std::nullopt;
  }
  const auto quest_id = static_cast<uint16_t>(*value);
  if (must_be_quest && wz::QuestInfo::Get().GetQuest(quest_id) == nullptr) {
    reader.Error(node, field,
                 std::format("quest {} is not in Quest.wz", quest_id));
    return std::nullopt;
  }
  return quest_id;
}

void ReadQuestEntryQuests(QuestEntryReader& reader, const toml::table& table,
                          const std::string& name, QuestEntryGroup& group) {
  const std::string field = std::format("{}.quests", name);
  const toml::node* node = table.get("quests");
  if (node == nullptr) {
    reader.Error(table, field, "is required");
    return;
  }
  const toml::array* list = node->as_array();
  if (list == nullptr || list->empty() ||
      list->size() > constants::kMaxQuestEntryQuests) {
    reader.Error(*node, field,
                 std::format("must be a list of 1 to {} quest ids",
                             constants::kMaxQuestEntryQuests));
    return;
  }
  for (const toml::node& entry : *list) {
    const std::optional<uint16_t> quest_id =
        ReadQuestEntryId(reader, entry, field, true);
    if (!quest_id) {
      continue;
    }
    if (std::ranges::contains(group.quests, *quest_id)) {
      reader.Error(entry, field,
                   std::format("quest {} is listed twice", *quest_id));
      continue;
    }
    group.quests.push_back(*quest_id);
  }
}

std::optional<QuestEntryCounter> ReadQuestEntryCounter(
    QuestEntryReader& reader, const toml::node& node,
    const std::string& field) {
  const toml::table* table = node.as_table();
  if (table == nullptr) {
    reader.Error(node, field, "must be { quest = <id>, keys = [<key>, ...] }");
    return std::nullopt;
  }
  reader.CheckKeys(*table, kQuestEntryCounterFields, field);
  const toml::node* quest_node = table->get("quest");
  const toml::node* keys_node = table->get("keys");
  if (quest_node == nullptr || keys_node == nullptr) {
    reader.Error(*table, field, "needs both quest and keys");
    return std::nullopt;
  }
  const std::optional<uint16_t> quest_id =
      ReadQuestEntryId(reader, *quest_node, field, false);
  const toml::array* keys = keys_node->as_array();
  if (keys == nullptr || keys->empty() ||
      keys->size() > constants::kMaxQuestEntryCounterKeys) {
    reader.Error(*keys_node, field,
                 std::format("keys must be a list of 1 to {} QuestEx keys",
                             constants::kMaxQuestEntryCounterKeys));
    return std::nullopt;
  }
  QuestEntryCounter counter{.quest_id = quest_id.value_or(0), .keys = {}};
  for (const toml::node& entry : *keys) {
    const std::optional<std::string> key = entry.value_exact<std::string>();
    if (!key || !IsValidQuestEntryCounterKey(*key)) {
      reader.Error(entry, field,
                   std::format("a key is 1 to {} characters without = or ;",
                               constants::kMaxQuestEntryCounterKeyLength));
      continue;
    }
    if (std::ranges::contains(counter.keys, *key)) {
      reader.Error(entry, field, std::format("key {} is listed twice", *key));
      continue;
    }
    counter.keys.push_back(*key);
  }
  if (!quest_id) {
    return std::nullopt;
  }
  return counter;
}

void ReadQuestEntryCounters(QuestEntryReader& reader, const toml::table& table,
                            const std::string& name, QuestEntryGroup& group) {
  const toml::node* node = table.get("counters");
  if (node == nullptr) {
    return;
  }
  const std::string field = std::format("{}.counters", name);
  const toml::array* list = node->as_array();
  if (list == nullptr || list->size() > constants::kMaxQuestEntryCounters) {
    reader.Error(*node, field,
                 std::format("must be a list of up to {} counters",
                             constants::kMaxQuestEntryCounters));
    return;
  }
  for (const toml::node& entry : *list) {
    std::optional<QuestEntryCounter> counter =
        ReadQuestEntryCounter(reader, entry, field);
    if (!counter) {
      continue;
    }
    if (std::ranges::contains(group.counters, counter->quest_id,
                              &QuestEntryCounter::quest_id)) {
      reader.Error(
          entry, field,
          std::format("QuestEx {} is listed twice", counter->quest_id));
      continue;
    }
    group.counters.push_back(std::move(*counter));
  }
}

std::optional<QuestEntryGroup> ParseQuestEntryGroup(QuestEntryReader& reader,
                                                    const std::string_view key,
                                                    const toml::node& node) {
  const std::string name = std::format("{}.{}", kQuestEntryRootTable, key);
  const toml::table* table = node.as_table();
  if (table == nullptr) {
    reader.Error(node, name, "must be a [quest.<key>] table");
    return std::nullopt;
  }
  const size_t errors_before = reader.error_count();
  reader.CheckKeys(*table, kQuestEntryGroupKeys, name);
  if (!IsValidQuestEntryGroupKey(key)) {
    reader.Error(*table, name,
                 std::format("a group key is 1 to {} characters of a-z, 0-9 "
                             "and _",
                             constants::kMaxQuestEntryGroupKeyLength));
  }
  QuestEntryGroup group;
  group.key = std::string(key);
  if (const toml::node* name_node = table->get("name"); name_node == nullptr) {
    reader.Error(*table, name, "name is required");
  } else if (const std::optional<std::string> text =
                 name_node->value_exact<std::string>();
             !text || text->empty() ||
             text->size() > constants::kMaxQuestEntryNameLength) {
    reader.Error(*name_node, name,
                 std::format("name must be 1 to {} characters",
                             constants::kMaxQuestEntryNameLength));
  } else {
    group.name = *text;
  }
  const std::optional<std::string> period_text =
      reader.String(*table, "period");
  const std::optional<TimedRecordPeriod> period =
      period_text ? ParseQuestEntryPeriod(*period_text) : std::nullopt;
  if (!period) {
    reader.Error(*table, name, "period must be day or week");
  }
  group.period = period.value_or(TimedRecordPeriod::kDay);
  ReadQuestEntryQuests(reader, *table, name, group);
  ReadQuestEntryCounters(reader, *table, name, group);
  if (reader.error_count() != errors_before) {
    return std::nullopt;
  }
  group.record_key =
      std::format("{}{}", constants::kQuestEntryRecordPrefix, key);
  return group;
}

void CheckQuestEntryClaims(QuestEntryReader& reader,
                           const std::vector<QuestEntryGroup>& groups,
                           const toml::table& quest_table) {
  for (size_t index = 0; index < groups.size(); ++index) {
    const QuestEntryGroup& group = groups[index];
    const toml::node* node = quest_table.get(group.key);
    const std::string name =
        std::format("{}.{}", kQuestEntryRootTable, group.key);
    for (size_t earlier = 0; earlier < index; ++earlier) {
      const QuestEntryGroup& other = groups[earlier];
      for (const uint16_t quest_id : group.quests) {
        if (std::ranges::contains(other.quests, quest_id)) {
          reader.Error(*node, name,
                       std::format("quest {} is already reset by group {}",
                                   quest_id, other.key));
        }
      }
      for (const QuestEntryCounter& counter : group.counters) {
        if (std::ranges::contains(other.counters, counter.quest_id,
                                  &QuestEntryCounter::quest_id)) {
          reader.Error(*node, name,
                       std::format("QuestEx {} is already reset by group {}",
                                   counter.quest_id, other.key));
        }
      }
    }
  }
}

std::vector<QuestEntryGroup> LoadQuestEntryGroups(
    QuestEntryReader& reader, const std::filesystem::path& path) {
  std::error_code error;
  if (!std::filesystem::is_regular_file(path, error)) {
    reader.Error(0, "", "the quest entry file does not exist");
    return {};
  }
  toml::parse_result parsed = toml::parse_file(reader.path());
  if (!parsed) {
    reader.Error(parsed.error().source(), "", parsed.error().description());
    return {};
  }
  const toml::table root = std::move(parsed).table();
  reader.CheckKeys(root, std::span(&kQuestEntryRootTable, 1), "the file");
  const toml::node* quest_node = root.get(kQuestEntryRootTable);
  if (quest_node == nullptr) {
    return {};
  }
  const toml::table* quest_table = quest_node->as_table();
  if (quest_table == nullptr) {
    reader.Error(*quest_node, kQuestEntryRootTable,
                 "must be a [quest] table of [quest.<key>] groups");
    return {};
  }
  if (quest_table->size() > constants::kMaxQuestEntryGroups) {
    reader.Error(
        *quest_table, kQuestEntryRootTable,
        std::format("{} groups is more than the {} allowed",
                    quest_table->size(), constants::kMaxQuestEntryGroups));
    return {};
  }
  std::vector<QuestEntryGroup> groups;
  for (auto&& [key, node] : *quest_table) {
    if (std::optional<QuestEntryGroup> group =
            ParseQuestEntryGroup(reader, key.str(), node)) {
      groups.push_back(std::move(*group));
    }
  }
  CheckQuestEntryClaims(reader, groups, *quest_table);
  return groups;
}

}  // namespace

QuestEntryLoadResult QuestEntryInfo::Load(const std::filesystem::path& path) {
  std::vector<util::LoadError> errors;
  QuestEntryReader reader(path.generic_string(), errors);
  std::vector<QuestEntryGroup> groups = LoadQuestEntryGroups(reader, path);
  QuestEntryLoadResult result;
  for (const util::LoadError& load_error : errors) {
    result.errors.push_back(load_error.ToString());
  }
  if (result.errors.empty()) {
    result.group_count = groups.size();
    MutableQuestEntryInfo().groups_ = std::move(groups);
  }
  return result;
}

const QuestEntryInfo& QuestEntryInfo::Get() { return MutableQuestEntryInfo(); }

const QuestEntryGroup* QuestEntryInfo::Find(const std::string_view key) const {
  const auto found = std::ranges::find(groups_, key, &QuestEntryGroup::key);
  return found == groups_.end() ? nullptr : &*found;
}

std::filesystem::path QuestEntryPathFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_QUEST_ENTRY_FILE",
                                       constants::kQuestEntryDataFile);
}

bool QuestEntryResetDue(const character::CharacterRecords& records,
                        const QuestEntryGroup& group,
                        const std::chrono::system_clock::time_point now) {
  return character::GetTimedRecord(records, group.record_key, group.period,
                                   now) == 0;
}

}  // namespace lonems::game::quest

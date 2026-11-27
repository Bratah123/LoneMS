#include "game/field/party_quest/pq_entry.h"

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
#include "game/character/timed_record.h"
#include "game/constants/character/timed_record_constants.h"
#include "game/constants/instance/party_quest_constants.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/p_quest_info.h"

namespace lonems::game::field {

namespace {

using character::TimedRecordPeriod;

constexpr size_t kMaxPqEntryNameLength = 64;
constexpr std::string_view kPqEntryRootTable = "pq";
constexpr std::string_view kPqEntryCountKey = "count";
constexpr std::array<std::string_view, 11> kPqEntryGroupFields = {
    "name",  "pquest", "quest", "record_key",   "limit", "period",
    "mesos", "nx",     "vp",    "maple_points", "dp"};

PqEntryInfo& MutablePqEntryInfo() {
  static PqEntryInfo info;
  return info;
}

int32_t ParsePqEntryCount(const std::string_view text) {
  const int32_t value = util::ParseInt32Prefix(text);
  return value > 0 ? value : 0;
}

bool IsPqEntryKeyChar(const char letter) {
  return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') ||
         letter == '_';
}

bool IsValidPqEntryGroupKey(const std::string_view key) {
  return !key.empty() && key.size() <= constants::kMaxPqEntryGroupKeyLength &&
         std::ranges::all_of(key, IsPqEntryKeyChar);
}

struct ParsedPqEntryGroup {
  PqEntryGroup group;
  toml::source_region source;
};

class PqEntryLoader {
 public:
  explicit PqEntryLoader(std::string path) : path_(std::move(path)) {}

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

std::string PqEntryFieldName(const std::string_view key,
                             const std::string_view field) {
  return std::format("{}.{}.{}", kPqEntryRootTable, key, field);
}

const toml::node* RequiredPqEntryField(PqEntryLoader& loader,
                                       const toml::table& table,
                                       const std::string_view key,
                                       const std::string_view field) {
  const toml::node* node = table.get(field);
  if (node == nullptr) {
    loader.Error(table.source(), PqEntryFieldName(key, field), "is required");
  }
  return node;
}

std::optional<int64_t> ReadPqEntryInt(PqEntryLoader& loader,
                                      const toml::table& table,
                                      const std::string_view key,
                                      const std::string_view field,
                                      const int64_t low, const int64_t high) {
  const toml::node* node = RequiredPqEntryField(loader, table, key, field);
  if (node == nullptr) {
    return std::nullopt;
  }
  const std::optional<int64_t> value = node->value_exact<int64_t>();
  if (!value) {
    loader.Error(node->source(), PqEntryFieldName(key, field),
                 "must be an integer");
    return std::nullopt;
  }
  if (*value < low || *value > high) {
    loader.Error(node->source(), PqEntryFieldName(key, field),
                 std::format("{} is out of range {}..{}", *value, low, high));
    return std::nullopt;
  }
  return value;
}

std::optional<std::string> ReadPqEntryString(PqEntryLoader& loader,
                                             const toml::table& table,
                                             const std::string_view key,
                                             const std::string_view field) {
  const toml::node* node = RequiredPqEntryField(loader, table, key, field);
  if (node == nullptr) {
    return std::nullopt;
  }
  std::optional<std::string> value = node->value_exact<std::string>();
  if (!value) {
    loader.Error(node->source(), PqEntryFieldName(key, field),
                 "must be a string");
  }
  return value;
}

bool CheckPqEntryFields(PqEntryLoader& loader, const toml::table& table,
                        const std::string_view key) {
  bool known = true;
  for (auto&& [field, node] : table) {
    if (!std::ranges::contains(kPqEntryGroupFields, field.str())) {
      loader.Error(node.source(), PqEntryFieldName(key, field.str()),
                   "unknown key (valid: name, pquest, quest, record_key, "
                   "limit, period, mesos, nx, maple_points, vp, dp)");
      known = false;
    }
  }
  return known;
}

std::optional<TimedRecordPeriod> ParsePqEntryPeriod(
    const std::string_view text) {
  if (text == "day") {
    return TimedRecordPeriod::kDay;
  }
  if (text == "week") {
    return TimedRecordPeriod::kWeek;
  }
  return std::nullopt;
}

bool ReadPqEntryPQuest(PqEntryLoader& loader, const toml::table& table,
                       const std::string_view key, PqEntryGroup& group) {
  const toml::node* node = table.get("pquest");
  if (node == nullptr) {
    return true;
  }
  const std::string field = PqEntryFieldName(key, "pquest");
  const std::optional<int64_t> value = node->value_exact<int64_t>();
  if (!value || *value <= 0 || !std::in_range<int32_t>(*value)) {
    loader.Error(node->source(), field, "must be a positive PQuest.img id");
    return false;
  }
  const auto pquest_id = static_cast<int32_t>(*value);
  const wz::PQInfo* info = wz::PQuestInfo::Get().GetPartyQuestInfo(pquest_id);
  if (info == nullptr) {
    loader.Error(node->source(), field,
                 std::format("pquest {} is not in PQuest.img", pquest_id));
    return false;
  }
  group.pquest = pquest_id;
  group.daily_challenge = info->daily_challenge;
  return true;
}

bool ReadPqEntryQuest(PqEntryLoader& loader, const toml::table& table,
                      const std::string_view key, PqEntryGroup& group) {
  const toml::node* node = table.get("quest");
  if (node == nullptr) {
    return true;
  }
  const std::string field = PqEntryFieldName(key, "quest");
  const std::optional<int64_t> value = node->value_exact<int64_t>();
  if (!value || *value <= 0 || !std::in_range<uint16_t>(*value)) {
    loader.Error(node->source(), field, "must be a valid quest id");
    return false;
  }
  group.quest = static_cast<uint16_t>(*value);
  return true;
}

bool ReadPqEntryRecordKey(PqEntryLoader& loader, const toml::table& table,
                          const std::string_view key, PqEntryGroup& group) {
  const toml::node* node = table.get("record_key");
  if (node == nullptr) {
    return true;
  }
  const std::string field = PqEntryFieldName(key, "record_key");
  const std::optional<std::string> value = node->value_exact<std::string>();
  if (!value || value->size() > constants::kMaxTimedRecordKeyLength ||
      !character::IsValidTimedRecordKey(*value)) {
    loader.Error(node->source(), field,
                 std::format("must be 1 to {} characters of a-z, 0-9, _ and .",
                             constants::kMaxTimedRecordKeyLength));
    return false;
  }
  group.record_key = *value;
  return true;
}

bool ReadPqEntryRewardAmount(PqEntryLoader& loader, const toml::table& table,
                             const std::string_view key,
                             const std::string_view field,
                             std::optional<int32_t>& amount) {
  const toml::node* node = table.get(field);
  if (node == nullptr) {
    return true;
  }
  const std::optional<int64_t> value = node->value_exact<int64_t>();
  if (!value || *value < 0 || !std::in_range<int32_t>(*value)) {
    loader.Error(node->source(), PqEntryFieldName(key, field),
                 std::format("must be an integer from 0 to {}",
                             std::numeric_limits<int32_t>::max()));
    return false;
  }
  amount = static_cast<int32_t>(*value);
  return true;
}

bool ReadPqEntryReward(PqEntryLoader& loader, const toml::table& table,
                       const std::string_view key, PqEntryReward& reward) {
  bool valid =
      ReadPqEntryRewardAmount(loader, table, key, "mesos", reward.meso);
  valid = ReadPqEntryRewardAmount(loader, table, key, "nx", reward.nx_credit) &&
          valid;
  valid = ReadPqEntryRewardAmount(loader, table, key, "maple_points",
                                  reward.maple_point) &&
          valid;
  valid =
      ReadPqEntryRewardAmount(loader, table, key, "vp", reward.vote_point) &&
      valid;
  valid = ReadPqEntryRewardAmount(loader, table, key, "dp",
                                  reward.donation_point) &&
          valid;
  return valid;
}

std::optional<PqEntryGroup> ParsePqEntryGroup(PqEntryLoader& loader,
                                              const std::string_view key,
                                              const toml::node& node) {
  const toml::table* table = node.as_table();
  if (table == nullptr) {
    loader.Error(node.source(), std::format("{}.{}", kPqEntryRootTable, key),
                 "must be a [pq.<key>] table");
    return std::nullopt;
  }
  bool valid = CheckPqEntryFields(loader, *table, key);
  if (!IsValidPqEntryGroupKey(key)) {
    loader.Error(table->source(), std::format("{}.{}", kPqEntryRootTable, key),
                 std::format("a group key is 1 to {} characters of a-z, 0-9 "
                             "and _",
                             constants::kMaxPqEntryGroupKeyLength));
    valid = false;
  }
  PqEntryGroup group;
  group.key = std::string(key);
  const std::optional<std::string> name =
      ReadPqEntryString(loader, *table, key, "name");
  if (name && (name->empty() || name->size() > kMaxPqEntryNameLength)) {
    loader.Error(
        table->source(), PqEntryFieldName(key, "name"),
        std::format("must be 1 to {} characters", kMaxPqEntryNameLength));
    valid = false;
  } else if (name) {
    group.name = *name;
  } else {
    valid = false;
  }
  const std::optional<int64_t> limit = ReadPqEntryInt(
      loader, *table, key, "limit", 1, constants::kMaxPqEntryLimit);
  group.limit = limit ? static_cast<int32_t>(*limit) : 0;
  valid = valid && limit.has_value();
  const std::optional<std::string> period_text =
      ReadPqEntryString(loader, *table, key, "period");
  const std::optional<TimedRecordPeriod> period =
      period_text ? ParsePqEntryPeriod(*period_text) : std::nullopt;
  if (period_text && !period) {
    loader.Error(table->get("period")->source(),
                 PqEntryFieldName(key, "period"),
                 std::format("{} is not day or week", *period_text));
  }
  group.period = period.value_or(TimedRecordPeriod::kDay);
  valid = valid && period.has_value();
  valid = ReadPqEntryPQuest(loader, *table, key, group) && valid;
  valid = ReadPqEntryQuest(loader, *table, key, group) && valid;
  valid = ReadPqEntryRecordKey(loader, *table, key, group) && valid;
  valid = ReadPqEntryReward(loader, *table, key, group.reward) && valid;
  if (group.daily_challenge != 0 && group.quest != 0) {
    loader.Error(table->get("quest")->source(), PqEntryFieldName(key, "quest"),
                 "conflicts with the PQuest.img dailyChallenge");
    valid = false;
  }
  if (!group.record_key.empty() &&
      (group.daily_challenge != 0 || group.quest != 0)) {
    loader.Error(table->get("record_key")->source(),
                 PqEntryFieldName(key, "record_key"),
                 "cannot be combined with dailyChallenge or quest");
    valid = false;
  }
  if (!valid) {
    return std::nullopt;
  }
  if (group.daily_challenge != 0) {
    group.storage = PqEntryStorage::kDailyChallenge;
  } else if (group.quest != 0) {
    group.storage = PqEntryStorage::kQuestEx;
  } else {
    group.storage = PqEntryStorage::kTimedRecord;
    if (group.record_key.empty()) {
      group.record_key =
          std::format("{}{}", constants::kPartyQuestDailyRecordPrefix, key);
    }
  }
  return group;
}

uint16_t ClaimedQuestOf(const PqEntryGroup& group) {
  return group.daily_challenge != 0 ? group.daily_challenge : group.quest;
}

void CheckPqEntryClaims(PqEntryLoader& loader,
                        const std::span<const ParsedPqEntryGroup> parsed) {
  for (size_t index = 0; index < parsed.size(); ++index) {
    const PqEntryGroup& group = parsed[index].group;
    const std::string name = std::format("{}.{}", kPqEntryRootTable, group.key);
    const uint16_t quest = ClaimedQuestOf(group);
    for (size_t earlier = 0; earlier < index; ++earlier) {
      const PqEntryGroup& other = parsed[earlier].group;
      if (group.pquest != 0 && other.pquest == group.pquest) {
        loader.Error(parsed[index].source, name,
                     std::format("pquest {} is already claimed by group {}",
                                 group.pquest, other.key));
      }
      if (quest != 0 && ClaimedQuestOf(other) == quest) {
        loader.Error(parsed[index].source, name,
                     std::format("quest {} is already claimed by group {}",
                                 quest, other.key));
      }
      if (group.storage == PqEntryStorage::kTimedRecord &&
          other.storage == PqEntryStorage::kTimedRecord &&
          other.record_key == group.record_key) {
        loader.Error(parsed[index].source, name,
                     std::format("record_key {} is already claimed by group {}",
                                 group.record_key, other.key));
      }
    }
  }
}

std::optional<toml::table> ParsePqEntryFile(PqEntryLoader& loader,
                                            const std::filesystem::path& path) {
  std::error_code error;
  if (!std::filesystem::is_regular_file(path, error)) {
    loader.FileError("the PQ entry file does not exist");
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

std::vector<PqEntryGroup> LoadPqEntryGroups(PqEntryLoader& loader,
                                            const std::filesystem::path& path) {
  const std::optional<toml::table> root = ParsePqEntryFile(loader, path);
  if (!root) {
    return {};
  }
  for (auto&& [key, node] : *root) {
    if (key.str() != kPqEntryRootTable) {
      loader.Error(node.source(), key.str(), "unknown key (valid: pq)");
    }
  }
  const toml::node* pq_node = root->get(kPqEntryRootTable);
  if (pq_node == nullptr) {
    return {};
  }
  const toml::table* pq_table = pq_node->as_table();
  if (pq_table == nullptr) {
    loader.Error(pq_node->source(), kPqEntryRootTable,
                 "must be a [pq] table of [pq.<key>] groups");
    return {};
  }
  if (pq_table->size() > constants::kMaxPqEntryGroups) {
    loader.Error(pq_table->source(), kPqEntryRootTable,
                 std::format("{} groups is more than the {} allowed",
                             pq_table->size(), constants::kMaxPqEntryGroups));
    return {};
  }
  std::vector<ParsedPqEntryGroup> parsed;
  for (auto&& [key, node] : *pq_table) {
    if (std::optional<PqEntryGroup> group =
            ParsePqEntryGroup(loader, key.str(), node)) {
      parsed.push_back({.group = std::move(*group), .source = node.source()});
    }
  }
  CheckPqEntryClaims(loader, parsed);
  std::vector<PqEntryGroup> groups;
  groups.reserve(parsed.size());
  for (ParsedPqEntryGroup& entry : parsed) {
    groups.push_back(std::move(entry.group));
  }
  return groups;
}

}  // namespace

PqEntryLoadResult PqEntryInfo::Load(const std::filesystem::path& path) {
  PqEntryLoader loader(path.generic_string());
  std::vector<PqEntryGroup> groups = LoadPqEntryGroups(loader, path);
  PqEntryLoadResult result{.group_count = 0, .errors = loader.TakeErrors()};
  if (result.errors.empty()) {
    result.group_count = groups.size();
    MutablePqEntryInfo().groups_ = std::move(groups);
  }
  return result;
}

const PqEntryInfo& PqEntryInfo::Get() { return MutablePqEntryInfo(); }

const PqEntryGroup* PqEntryInfo::Find(const std::string_view key) const {
  const auto found = std::ranges::find(groups_, key, &PqEntryGroup::key);
  return found == groups_.end() ? nullptr : &*found;
}

const PqEntryGroup* PqEntryInfo::FindByPQuest(const int32_t pquest) const {
  if (pquest == 0) {
    return nullptr;
  }
  const auto found = std::ranges::find(groups_, pquest, &PqEntryGroup::pquest);
  return found == groups_.end() ? nullptr : &*found;
}

const PqEntryGroup* PqEntryInfo::FindByDailyChallenge(
    const uint16_t daily_challenge) const {
  if (daily_challenge == 0) {
    return nullptr;
  }
  const auto found = std::ranges::find(groups_, daily_challenge,
                                       &PqEntryGroup::daily_challenge);
  return found == groups_.end() ? nullptr : &*found;
}

std::filesystem::path PqEntryPathFromEnvironment() {
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / constants::kPqEntryDataFile;
}

std::string PqEntryPeriodKey(const TimedRecordPeriod period,
                             const std::chrono::system_clock::time_point now) {
  const int32_t index = character::TimedRecordPeriodIndex(period, now);
  if (period == TimedRecordPeriod::kWeek) {
    return std::format("w{}", index);
  }
  return std::to_string(index);
}

int32_t PqEntriesUsed(const character::CharacterData& data,
                      const PqEntryGroup& group,
                      const std::chrono::system_clock::time_point now) {
  switch (group.storage) {
    case PqEntryStorage::kDailyChallenge:
      if (data.GetQuestEx(group.daily_challenge,
                          constants::kDailyChallengeDayKey) !=
          PqEntryPeriodKey(group.period, now)) {
        return 0;
      }
      return ParsePqEntryCount(data.GetQuest(group.daily_challenge));
    case PqEntryStorage::kQuestEx:
      if (data.GetQuestEx(group.quest, constants::kDailyChallengeDayKey) !=
          PqEntryPeriodKey(group.period, now)) {
        return 0;
      }
      return ParsePqEntryCount(data.GetQuestEx(group.quest, kPqEntryCountKey));
    case PqEntryStorage::kTimedRecord:
      break;
  }
  const int64_t used = character::GetTimedRecord(
      data.records(), group.record_key, group.period, now);
  return static_cast<int32_t>(
      std::clamp<int64_t>(used, 0, std::numeric_limits<int32_t>::max()));
}

int32_t PqEntriesLeft(const character::CharacterData& data,
                      const PqEntryGroup& group,
                      const std::chrono::system_clock::time_point now) {
  return std::max(group.limit - PqEntriesUsed(data, group, now), 0);
}

void SetPqEntryCount(user::User& user, const PqEntryGroup& group,
                     const int32_t count,
                     const std::chrono::system_clock::time_point now) {
  const int32_t clamped = std::max(count, 0);
  switch (group.storage) {
    case PqEntryStorage::kDailyChallenge:
      user.quests().SetQuestRecord(group.daily_challenge,
                                   std::to_string(clamped));
      user.quests().SetQuestEx(group.daily_challenge,
                               constants::kDailyChallengeDayKey,
                               PqEntryPeriodKey(group.period, now));
      return;
    case PqEntryStorage::kQuestEx:
      user.quests().SetQuestEx(group.quest, kPqEntryCountKey,
                               std::to_string(clamped));
      user.quests().SetQuestEx(group.quest, constants::kDailyChallengeDayKey,
                               PqEntryPeriodKey(group.period, now));
      return;
    case PqEntryStorage::kTimedRecord:
      break;
  }
  static_cast<void>(user.quests().SetTimedRecord(group.record_key, group.period,
                                                 clamped, now));
}

void CountPqEntry(user::User& user, const PqEntryGroup& group,
                  const std::chrono::system_clock::time_point now) {
  SetPqEntryCount(user, group,
                  PqEntriesUsed(user.character_data(), group, now) + 1, now);
}

void ResetPqEntry(user::User& user, const PqEntryGroup& group,
                  const std::chrono::system_clock::time_point now) {
  SetPqEntryCount(user, group, 0, now);
}

void ResetAllPqEntries(user::User& user,
                       const std::chrono::system_clock::time_point now) {
  for (const PqEntryGroup& group : PqEntryInfo::Get().groups()) {
    ResetPqEntry(user, group, now);
  }
}

}  // namespace lonems::game::field

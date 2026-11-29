#include "game/boss/boss_entry.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/timed_record.h"
#include "game/constants/boss/boss_entry_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/user_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/quest/quest_demand.h"
#include "server/server_settings.h"
#include "user/quest/user_quests.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/quest_info.h"
#include "wz/string_info.h"
#include "wz/waiting_lines_boss_info.h"

namespace lonems::game::boss {

namespace {

using character::TimedRecordPeriod;

constexpr size_t kMaxBossEntryNameLength = 64;
constexpr std::string_view kBossEntryRootTable = "boss";
constexpr std::array<std::string_view, 16> kBossEntryGroupFields = {
    "name",
    "boss_party",
    "limit",
    "period",
    "difficulties",
    "count_clears",
    "requires_clears",
    "requires_any_quest",
    "level_min",
    "level_max",
    "window_minutes",
    "cooldown_hours",
    "channel",
    "requires_quests_complete",
    "requires_item_level",
    "clear_lock"};
constexpr int32_t kMinutesPerBossEntryWindowDay = 1440;
constexpr int32_t kMinutesPerBossEntryWindowHour = 60;
constexpr std::array<std::string_view, 2> kBossClearRequirementFields = {
    "group", "count"};
constexpr std::array<std::string_view, 2> kBossItemLevelFields = {"item",
                                                                  "level"};
constexpr int32_t kOwnBossGradeDefaultLevelMin = 1;

BossEntryInfo& MutableBossEntryInfo() {
  static BossEntryInfo info;
  return info;
}

std::string BossTimesText(const int32_t count) {
  return count == 1 ? std::string("1 time") : std::format("{} times", count);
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
    loader.Error(table.source(), BossEntryFieldName(key, field), "is required");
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
                   "difficulties, count_clears, requires_clears, "
                   "requires_any_quest, level_min, level_max, "
                   "window_minutes, cooldown_hours, channel, "
                   "requires_quests_complete, requires_item_level, "
                   "clear_lock)");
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
  if (text == "window") {
    return TimedRecordPeriod::kWindow;
  }
  return std::nullopt;
}

bool ReadBossEntryWindow(BossEntryLoader& loader, const toml::table& table,
                         const std::string_view key,
                         const std::optional<TimedRecordPeriod> period,
                         BossEntryGroup& group) {
  if (period != TimedRecordPeriod::kWindow) {
    const toml::node* stray = table.get("window_minutes");
    if (stray != nullptr && period.has_value()) {
      loader.Error(stray->source(), BossEntryFieldName(key, "window_minutes"),
                   "is only read with period = \"window\"");
      return false;
    }
    return true;
  }
  const std::optional<int64_t> minutes =
      ReadBossEntryInt(loader, table, key, "window_minutes",
                       constants::kMinBossEntryWindowMinutes,
                       constants::kMaxBossEntryWindowMinutes);
  if (!minutes) {
    return false;
  }
  group.window = std::chrono::minutes(*minutes);
  return true;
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

std::string BossClearRecordKey(const std::string_view group_key) {
  return std::string(constants::kBossClearRecordPrefix) +
         std::string(group_key);
}

bool ReadBossEntryCountClears(BossEntryLoader& loader, const toml::table& table,
                              const std::string_view key, bool& out) {
  const toml::node* node = table.get("count_clears");
  if (node == nullptr) {
    return true;
  }
  const std::optional<bool> value = node->value_exact<bool>();
  if (!value) {
    loader.Error(node->source(), BossEntryFieldName(key, "count_clears"),
                 "must be true or false");
    return false;
  }
  out = *value;
  return true;
}

std::string BossClearLockRecordKey(const std::string_view group_key) {
  return std::string(constants::kBossEntryRecordPrefix) +
         std::string(group_key) +
         std::string(constants::kBossClearLockRecordSuffix);
}

bool ReadBossEntryClearLock(BossEntryLoader& loader, const toml::table& table,
                            const std::string_view key, BossEntryGroup& group) {
  const toml::node* node = table.get("clear_lock");
  if (node == nullptr) {
    return true;
  }
  const std::optional<std::string> value = node->value_exact<std::string>();
  if (!value || *value != constants::kBossClearLockWeek) {
    loader.Error(node->source(), BossEntryFieldName(key, "clear_lock"),
                 std::format("must be \"{}\"", constants::kBossClearLockWeek));
    return false;
  }
  group.weekly_clear_lock = true;
  group.clear_lock_record_key = BossClearLockRecordKey(key);
  return true;
}

bool ReadBossClearRequirement(BossEntryLoader& loader, const toml::table& table,
                              const std::string_view key,
                              std::optional<BossClearRequirement>& out) {
  const toml::node* node = table.get("requires_clears");
  if (node == nullptr) {
    return true;
  }
  const std::string field = BossEntryFieldName(key, "requires_clears");
  const toml::table* requirement = node->as_table();
  if (requirement == nullptr) {
    loader.Error(node->source(), field,
                 "must be a table { group = \"<group>\", count = <n> }");
    return false;
  }
  bool valid = true;
  for (auto&& [name, value] : *requirement) {
    if (!std::ranges::contains(kBossClearRequirementFields, name.str())) {
      loader.Error(
          value.source(), field,
          std::format("unknown key {} (valid: group, count)", name.str()));
      valid = false;
    }
  }
  const toml::node* group_node = requirement->get("group");
  const std::optional<std::string> group =
      group_node != nullptr ? group_node->value_exact<std::string>()
                            : std::nullopt;
  if (!group || !IsValidBossEntryGroupKey(*group)) {
    loader.Error(requirement->source(), field,
                 "group must name a boss entry group");
    valid = false;
  }
  const toml::node* count_node = requirement->get("count");
  const std::optional<int64_t> count =
      count_node != nullptr ? count_node->value_exact<int64_t>() : std::nullopt;
  if (!count || *count < constants::kMinRequiredBossClears ||
      *count > constants::kMaxRequiredBossClears) {
    loader.Error(requirement->source(), field,
                 std::format("count must be an integer {}..{}",
                             constants::kMinRequiredBossClears,
                             constants::kMaxRequiredBossClears));
    valid = false;
  }
  if (!valid) {
    return false;
  }
  out = BossClearRequirement{.group = *group,
                             .record_key = BossClearRecordKey(*group),
                             .count = static_cast<int32_t>(*count)};
  return true;
}

bool ReadBossEntryRequiredQuests(BossEntryLoader& loader,
                                 const toml::table& table,
                                 const std::string_view key,
                                 const std::string_view list,
                                 std::vector<uint16_t>& out) {
  const toml::node* node = table.get(list);
  if (node == nullptr) {
    return true;
  }
  const std::string field = BossEntryFieldName(key, list);
  const toml::array* array = node->as_array();
  if (array == nullptr || array->empty() ||
      array->size() > constants::kMaxBossEntryRequiredQuests) {
    loader.Error(node->source(), field,
                 std::format("must be an array of 1 to {} quest ids",
                             constants::kMaxBossEntryRequiredQuests));
    return false;
  }
  bool valid = true;
  for (const toml::node& entry : *array) {
    const std::optional<int64_t> quest = entry.value_exact<int64_t>();
    if (!quest || *quest <= 0 || !std::in_range<uint16_t>(*quest) ||
        wz::QuestInfo::Get().GetQuest(static_cast<int32_t>(*quest)) ==
            nullptr) {
      loader.Error(entry.source(), field, "each id must be a Quest.wz quest");
      valid = false;
      continue;
    }
    if (std::ranges::contains(out, static_cast<uint16_t>(*quest))) {
      loader.Error(entry.source(), field,
                   std::format("quest {} is listed twice", *quest));
      valid = false;
      continue;
    }
    out.push_back(static_cast<uint16_t>(*quest));
  }
  return valid;
}

bool ReadBossItemLevelRequirement(
    BossEntryLoader& loader, const toml::table& table,
    const std::string_view key, std::optional<BossItemLevelRequirement>& out) {
  const toml::node* node = table.get("requires_item_level");
  if (node == nullptr) {
    return true;
  }
  const std::string field = BossEntryFieldName(key, "requires_item_level");
  const toml::table* requirement = node->as_table();
  if (requirement == nullptr) {
    loader.Error(node->source(), field,
                 "must be a table { item = <equip id>, level = <n> }");
    return false;
  }
  bool valid = true;
  for (auto&& [name, value] : *requirement) {
    if (!std::ranges::contains(kBossItemLevelFields, name.str())) {
      loader.Error(
          value.source(), field,
          std::format("unknown key {} (valid: item, level)", name.str()));
      valid = false;
    }
  }
  const std::optional<int64_t> item =
      ReadBossEntryInt(loader, *requirement, key, "item", 1,
                       std::numeric_limits<int32_t>::max());
  if (item &&
      (item::GetInventoryType(static_cast<int32_t>(*item)) !=
           inventory::InventoryType::kEquip ||
       wz::ItemInfo::Get().GetItem(static_cast<int32_t>(*item)) == nullptr)) {
    loader.Error(requirement->source(), field,
                 std::format("item {} is not an Item.wz equip", *item));
    valid = false;
  }
  const std::optional<int64_t> level = ReadBossEntryInt(
      loader, *requirement, key, "level", constants::kMinBossEntryItemLevel,
      constants::kMaxBossEntryItemLevel);
  if (!valid || !item || !level) {
    return false;
  }
  out = BossItemLevelRequirement{.item_id = static_cast<int32_t>(*item),
                                 .level = static_cast<uint8_t>(*level)};
  return true;
}

bool ReadBossEntryChannel(BossEntryLoader& loader, const toml::table& table,
                          const std::string_view key, BossEntryGroup& group) {
  if (table.get("channel") == nullptr) {
    return true;
  }
  const std::optional<int64_t> channel = ReadBossEntryInt(
      loader, table, key, "channel", constants::kMinBossEntryChannel,
      constants::kMaxBossEntryChannel);
  if (!channel) {
    return false;
  }
  const int64_t last = server::GetServerSettings().channels_per_world;
  if (*channel > last) {
    util::LogWarn(
        "[BossEntry] {}: channel {} is past the world's last channel, {} "
        "runs on channel {}",
        BossEntryFieldName(key, "channel"), *channel, key, last);
  }
  group.channel = static_cast<uint8_t>(std::min(*channel, last));
  return true;
}

bool ReadBossEntryCooldown(BossEntryLoader& loader, const toml::table& table,
                           const std::string_view key, BossEntryGroup& group) {
  for (const std::string_view counted : {"limit", "period", "window_minutes"}) {
    if (const toml::node* stray = table.get(counted)) {
      loader.Error(stray->source(), BossEntryFieldName(key, counted),
                   "a group with cooldown_hours has no limit or period");
      return false;
    }
  }
  const std::optional<int64_t> hours = ReadBossEntryInt(
      loader, table, key, "cooldown_hours", constants::kMinBossCooldownHours,
      constants::kMaxBossCooldownHours);
  if (!hours) {
    return false;
  }
  group.cooldown = std::chrono::hours(*hours);
  group.limit = 1;
  group.period = TimedRecordPeriod::kLifetime;
  group.record_key =
      std::string(constants::kBossCooldownRecordPrefix) + std::string(key);
  return true;
}

bool ReadBossEntryLimit(BossEntryLoader& loader, const toml::table& table,
                        const std::string_view key, BossEntryGroup& group) {
  const std::optional<int64_t> limit = ReadBossEntryInt(
      loader, table, key, "limit", 1, constants::kMaxBossEntryLimit);
  group.limit = limit ? static_cast<int32_t>(*limit) : 0;
  bool valid = limit.has_value();
  const std::optional<std::string> period_text =
      ReadBossEntryString(loader, table, key, "period");
  const std::optional<TimedRecordPeriod> period =
      period_text ? ParseBossEntryPeriod(*period_text) : std::nullopt;
  if (period_text && !period) {
    loader.Error(table.get("period")->source(),
                 BossEntryFieldName(key, "period"),
                 std::format("{} is not day, week or window", *period_text));
  }
  group.period = period.value_or(TimedRecordPeriod::kDay);
  valid = valid && period.has_value();
  return ReadBossEntryWindow(loader, table, key, period, group) && valid;
}

bool ReadOwnBossGrade(BossEntryLoader& loader, const toml::table& table,
                      const std::string_view key, BossEntryGroup& group) {
  if (const toml::node* difficulties = table.get("difficulties")) {
    loader.Error(difficulties->source(),
                 BossEntryFieldName(key, "difficulties"),
                 "a group with no boss_party has one difficulty");
    return false;
  }
  std::optional<int64_t> level_min = kOwnBossGradeDefaultLevelMin;
  if (table.get("level_min") != nullptr) {
    level_min = ReadBossEntryInt(loader, table, key, "level_min", 1,
                                 wz::kWaitingLinesDefaultLevelMax);
  }
  if (!level_min) {
    return false;
  }
  int64_t level_max = wz::kWaitingLinesDefaultLevelMax;
  if (table.get("level_max") != nullptr) {
    const std::optional<int64_t> read =
        ReadBossEntryInt(loader, table, key, "level_max", *level_min,
                         wz::kWaitingLinesDefaultLevelMax);
    if (!read) {
      return false;
    }
    level_max = *read;
  }
  group.boss_index = constants::kNoBossPartyIndex;
  group.difficulties = {constants::kOwnBossGradeDifficulty};
  wz::WaitingLinesBossGradeInfo& grade = group.own_grade.emplace();
  grade.boss_index = constants::kNoBossPartyIndex;
  grade.difficulty = constants::kOwnBossGradeDifficulty;
  grade.level_min = static_cast<int32_t>(*level_min);
  grade.level_max = static_cast<int32_t>(level_max);
  return true;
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
  group.clears_record_key = BossClearRecordKey(key);
  valid = ReadBossEntryCountClears(loader, *table, key, group.count_clears) &&
          valid;
  valid = ReadBossEntryClearLock(loader, *table, key, group) && valid;
  valid =
      ReadBossClearRequirement(loader, *table, key, group.requires_clears) &&
      valid;
  valid = ReadBossEntryRequiredQuests(loader, *table, key, "requires_any_quest",
                                      group.requires_any_quest) &&
          valid;
  valid = ReadBossEntryRequiredQuests(loader, *table, key,
                                      "requires_quests_complete",
                                      group.requires_quests_complete) &&
          valid;
  valid = ReadBossItemLevelRequirement(loader, *table, key,
                                       group.requires_item_level) &&
          valid;
  valid = ReadBossEntryChannel(loader, *table, key, group) && valid;
  const std::optional<std::string> name =
      ReadBossEntryString(loader, *table, key, "name");
  if (name && (name->empty() || name->size() > kMaxBossEntryNameLength)) {
    loader.Error(
        table->source(), BossEntryFieldName(key, "name"),
        std::format("must be 1 to {} characters", kMaxBossEntryNameLength));
    valid = false;
  } else if (name) {
    group.name = *name;
  } else {
    valid = false;
  }
  valid = (table->get("cooldown_hours") != nullptr
               ? ReadBossEntryCooldown(loader, *table, key, group)
               : ReadBossEntryLimit(loader, *table, key, group)) &&
          valid;
  if (table->get("boss_party") == nullptr) {
    return ReadOwnBossGrade(loader, *table, key, group) && valid
               ? std::optional(std::move(group))
               : std::nullopt;
  }
  for (const std::string_view own : {"level_min", "level_max"}) {
    if (const toml::node* level = table->get(own)) {
      loader.Error(level->source(), BossEntryFieldName(key, own),
                   "only a group with no boss_party sets its own levels");
      valid = false;
    }
  }
  const std::optional<int64_t> boss_index =
      ReadBossEntryInt(loader, *table, key, "boss_party", 0,
                       std::numeric_limits<int32_t>::max());
  const wz::WaitingLinesBoss* boss = nullptr;
  if (boss_index) {
    group.boss_index = static_cast<int32_t>(*boss_index);
    boss = wz::WaitingLinesBossInfo::Get().GetBossInfo(group.boss_index);
    if (boss == nullptr) {
      loader.Error(
          table->get("boss_party")->source(),
          BossEntryFieldName(key, "boss_party"),
          std::format("boss {} is not in BossParty.img", group.boss_index));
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
  if (!group.in_boss_party()) {
    return {};
  }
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

void CheckBossClearRequirements(
    BossEntryLoader& loader,
    const std::span<const ParsedBossEntryGroup> parsed) {
  for (const ParsedBossEntryGroup& entry : parsed) {
    const std::optional<BossClearRequirement>& requirement =
        entry.group.requires_clears;
    if (!requirement) {
      continue;
    }
    const std::string field =
        BossEntryFieldName(entry.group.key, "requires_clears");
    const auto required = std::ranges::find_if(
        parsed, [&requirement](const ParsedBossEntryGroup& other) {
          return other.group.key == requirement->group;
        });
    if (required == parsed.end()) {
      loader.Error(
          entry.source, field,
          std::format("group {} is not in the file", requirement->group));
    } else if (required->group.key == entry.group.key) {
      loader.Error(entry.source, field, "a group cannot require itself");
    } else if (!required->group.count_clears) {
      loader.Error(entry.source, field,
                   std::format("group {} does not set count_clears = true, so "
                               "its clears are never counted",
                               requirement->group));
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
    loader.Error(
        boss_table->source(), kBossEntryRootTable,
        std::format("{} groups is more than the {} allowed", boss_table->size(),
                    constants::kMaxBossEntryGroups));
    return {};
  }
  std::vector<ParsedBossEntryGroup> parsed;
  for (auto&& [key, node] : *boss_table) {
    if (std::optional<BossEntryGroup> group =
            ParseBossEntryGroup(loader, key.str(), node)) {
      parsed.push_back({.group = std::move(*group), .source = node.source()});
    }
  }
  CheckBossEntryClaims(loader, parsed);
  CheckBossClearRequirements(loader, parsed);
  std::vector<BossEntryGroup> groups;
  groups.reserve(parsed.size());
  for (ParsedBossEntryGroup& entry : parsed) {
    groups.push_back(std::move(entry.group));
  }
  return groups;
}

}  // namespace

bool BossEntryGroup::CoversDifficulty(const int32_t difficulty) const {
  return difficulties.empty() ||
         std::ranges::contains(difficulties, difficulty);
}

const wz::WaitingLinesBossGradeInfo* FindBossEntryGrade(
    const BossEntryGroup& group, const int32_t difficulty) {
  if (group.own_grade) {
    return group.own_grade->difficulty == difficulty ? &*group.own_grade
                                                     : nullptr;
  }
  return wz::WaitingLinesBossInfo::Get().GetBossCon(group.boss_index,
                                                    difficulty);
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
        return group.in_boss_party() && group.boss_index == boss_index &&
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

std::chrono::system_clock::time_point BossCooldownEnd(
    const character::CharacterRecords& records, const BossEntryGroup& group) {
  const int64_t opens_at = character::GetTimedRecord(
      records, group.record_key, TimedRecordPeriod::kLifetime, {});
  return std::chrono::system_clock::time_point(std::chrono::seconds(opens_at));
}

int32_t BossEntriesUsed(const character::CharacterRecords& records,
                        const BossEntryGroup& group,
                        const std::chrono::system_clock::time_point now) {
  if (group.cooldown) {
    return BossCooldownEnd(records, group) > now ? group.limit : 0;
  }
  const int64_t used =
      character::GetTimedRecord(records, group.record_key, group.period, now);
  return static_cast<int32_t>(
      std::clamp<int64_t>(used, 0, int64_t{group.limit}));
}

int32_t BossEntriesLeft(const character::CharacterRecords& records,
                        const BossEntryGroup& group,
                        const std::chrono::system_clock::time_point now) {
  if (IsBossClearLocked(records, group, now)) {
    return 0;
  }
  return group.limit - BossEntriesUsed(records, group, now);
}

bool IsBossClearLocked(const character::CharacterRecords& records,
                       const BossEntryGroup& group,
                       const std::chrono::system_clock::time_point now) {
  return group.weekly_clear_lock &&
         character::GetTimedRecord(records, group.clear_lock_record_key,
                                   TimedRecordPeriod::kWeek, now) > 0;
}

int64_t BossClears(const character::CharacterRecords& records,
                   const BossEntryGroup& group,
                   const std::chrono::system_clock::time_point now) {
  return character::GetTimedRecord(records, group.clears_record_key,
                                   TimedRecordPeriod::kLifetime, now);
}

int32_t BossClearsMissing(const character::CharacterRecords& records,
                          const BossEntryGroup& group,
                          const std::chrono::system_clock::time_point now) {
  if (!group.requires_clears) {
    return 0;
  }
  const BossClearRequirement& requirement = *group.requires_clears;
  const int64_t clears = character::GetTimedRecord(
      records, requirement.record_key, TimedRecordPeriod::kLifetime, now);
  return static_cast<int32_t>(std::clamp<int64_t>(
      int64_t{requirement.count} - clears, 0, int64_t{requirement.count}));
}

bool MeetsBossEntryQuest(const character::CharacterData& character,
                         const BossEntryGroup& group) {
  return group.requires_any_quest.empty() ||
         std::ranges::any_of(group.requires_any_quest,
                             [&character](const uint16_t quest) {
                               return quest::GetQuestState(character, quest) !=
                                      quest::QuestState::kNone;
                             });
}

uint16_t FirstIncompleteBossEntryQuest(
    const character::CharacterData& character, const BossEntryGroup& group) {
  const auto found = std::ranges::find_if(
      group.requires_quests_complete, [&character](const uint16_t quest) {
        return quest::GetQuestState(character, quest) !=
               quest::QuestState::kComplete;
      });
  return found != group.requires_quests_complete.end() ? *found : 0;
}

bool MeetsBossEntryItemLevel(const character::CharacterData& character,
                             const BossEntryGroup& group) {
  if (!group.requires_item_level) {
    return true;
  }
  const BossItemLevelRequirement& required = *group.requires_item_level;
  const int64_t now = util::NowUnixMillis();
  bool found = false;
  character.inventory(inventory::InventoryType::kEquip)
      .ForEachItem([&](const inventory::InventoryItem& slot) {
        const auto* equip = std::get_if<item::ItemSlotEquip>(&slot.item);
        found = found ||
                (equip != nullptr && equip->base.item_id == required.item_id &&
                 equip->item.level >= required.level &&
                 !equip->base.IsExpired(now));
      });
  return found;
}

void CreditBossClear(const field::FieldInstance& instance,
                     const BossEntryGroup& group) {
  if (!group.count_clears && !group.weekly_clear_lock) {
    return;
  }
  const std::chrono::system_clock::time_point now =
      std::chrono::system_clock::now();
  for (const uint32_t member : instance.members()) {
    user::User* user = instance.FindUser(member);
    if (user == nullptr) {
      continue;
    }
    if (group.weekly_clear_lock &&
        !user->quests().SetTimedRecord(group.clear_lock_record_key,
                                       TimedRecordPeriod::kWeek,
                                       constants::kBossClearLockValue, now)) {
      util::LogWarn("[BossEntry] {} was not locked out of {} for the week",
                    member, group.key);
    }
    if (!group.count_clears) {
      continue;
    }
    const std::optional<int64_t> clears = user->quests().AddTimedRecord(
        group.clears_record_key, TimedRecordPeriod::kLifetime, 1, now);
    if (!clears) {
      util::LogWarn("[BossEntry] {} was not credited a {} clear", member,
                    group.key);
      continue;
    }
    util::LogInfo("[BossEntry] {} cleared {} ({} clears)", member, group.key,
                  *clears);
  }
}

void CountBossEntry(user::User& user, const BossEntryGroup& group,
                    const std::chrono::system_clock::time_point now) {
  if (group.cooldown) {
    const auto opens_at =
        std::chrono::floor<std::chrono::seconds>(now + *group.cooldown);
    if (!user.quests().SetTimedRecord(
            group.record_key, TimedRecordPeriod::kLifetime,
            opens_at.time_since_epoch().count(), now)) {
      util::LogWarn("[BossEntry] {} was not given the {} cooldown",
                    user.character_id(), group.key);
    }
    return;
  }
  const std::optional<int64_t> used =
      group.period == TimedRecordPeriod::kWindow
          ? user.quests().AddWindowTimedRecord(group.record_key, group.window,
                                               1, now)
          : user.quests().AddTimedRecord(group.record_key, group.period, 1,
                                         now);
  if (!used) {
    util::LogWarn("[BossEntry] {} was not charged for {}", user.character_id(),
                  group.key);
  }
}

bool ResetBossEntry(user::User& user, const BossEntryGroup& group) {
  user.quests().RemoveTimedRecord(group.record_key);
  if (group.weekly_clear_lock) {
    user.quests().RemoveTimedRecord(group.clear_lock_record_key);
  }
  return true;
}

user::User* VisitPartyMembersInField(const user::User& user,
                                     const PartyMemberVisitor visit,
                                     void* const context) {
  const field::Field* origin = user.field();
  if (origin == nullptr || user.party().party_members().party_id == 0) {
    return nullptr;
  }
  for (const uint32_t member : user.party().party_members().character_ids) {
    if (member == 0 || member == user.character_id()) {
      continue;
    }
    user::User* other = origin->user_pool().Find(member);
    if (other != nullptr && visit(context, *other)) {
      return other;
    }
  }
  return nullptr;
}

std::optional<BossEntryBlock> FirstBossEntryBlocked(
    const user::User& user, const BossEntryGroup& group, const bool with_party,
    const std::chrono::system_clock::time_point now) {
  const auto block_of =
      [&group,
       now](const user::User& candidate) -> std::optional<BossEntryBlock> {
    const character::CharacterRecords& records =
        candidate.character_data().records();
    if (BossEntriesLeft(records, group, now) <= 0) {
      return BossEntryBlock{
          .user = &candidate,
          .refusal = BossEntryRefusal::kNoEntriesLeft,
          .clears_missing = 0,
          .quest_missing = 0,
          .clear_locked = IsBossClearLocked(records, group, now)};
    }
    if (const int32_t missing = BossClearsMissing(records, group, now);
        missing > 0) {
      return BossEntryBlock{.user = &candidate,
                            .refusal = BossEntryRefusal::kNotEnoughClears,
                            .clears_missing = missing,
                            .quest_missing = 0};
    }
    if (!MeetsBossEntryQuest(candidate.character_data(), group)) {
      return BossEntryBlock{.user = &candidate,
                            .refusal = BossEntryRefusal::kQuestNotAccepted,
                            .clears_missing = 0,
                            .quest_missing = 0};
    }
    if (const uint16_t quest =
            FirstIncompleteBossEntryQuest(candidate.character_data(), group);
        quest != 0) {
      return BossEntryBlock{.user = &candidate,
                            .refusal = BossEntryRefusal::kQuestNotComplete,
                            .clears_missing = 0,
                            .quest_missing = quest};
    }
    if (!MeetsBossEntryItemLevel(candidate.character_data(), group)) {
      return BossEntryBlock{.user = &candidate,
                            .refusal = BossEntryRefusal::kItemLevel,
                            .clears_missing = 0,
                            .quest_missing = 0};
    }
    return std::nullopt;
  };
  if (std::optional<BossEntryBlock> own = block_of(user)) {
    return own;
  }
  if (!with_party) {
    return std::nullopt;
  }
  std::optional<BossEntryBlock> found;
  std::ignore = FindPartyMemberInField(user, [&](const user::User& member) {
    found = block_of(member);
    return found.has_value();
  });
  return found;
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
  if (!with_party) {
    return nullptr;
  }
  return FindPartyMemberInField(user, [&grade](const user::User& member) {
    return !MeetsBossGrade(member, grade);
  });
}

std::string BossEntryBlockedText(
    const BossEntryGroup& group, const std::string_view name,
    const character::CharacterRecords* records,
    const std::chrono::system_clock::time_point now) {
  if (records != nullptr && IsBossClearLocked(*records, group, now)) {
    return std::format(
        "{} has already cleared {} this week (resets in {}).", name,
        group.name, TimeUntilResetText(TimedRecordPeriod::kWeek, now));
  }
  if (group.cooldown) {
    if (records != nullptr) {
      if (const auto opens_at = BossCooldownEnd(*records, group);
          opens_at > now) {
        return std::format("{} can enter {} again in {}.", name, group.name,
                           TimeUntilText(opens_at, now));
      }
    }
    return std::format("{} entered {} less than {} hours ago.", name,
                       group.name, group.cooldown->count());
  }
  if (group.period == TimedRecordPeriod::kDay) {
    return std::format("{} has already hit the entry limit for today.", name);
  }
  return std::format("{} has already entered {} {} {}.", name, group.name,
                     BossTimesText(group.limit),
                     BossEntryResetText(group, records, now));
}

std::string BossEntryClearsText(const BossEntryGroup& group,
                                const std::string_view name,
                                const int32_t clears_missing,
                                const BossEntryTextMarkup markup) {
  const BossEntryGroup* required =
      group.requires_clears
          ? BossEntryInfo::Get().Find(group.requires_clears->group)
          : nullptr;
  const std::string_view required_name = required != nullptr
                                             ? std::string_view(required->name)
                                             : std::string_view(group.name);
  const bool dialog = markup == BossEntryTextMarkup::kDialog;
  return std::format("Party member {}{}{} must clear {} {} more {} first.",
                     dialog ? "#b" : "", name, dialog ? "#k" : "",
                     required_name, clears_missing,
                     clears_missing == 1 ? "time" : "times");
}

namespace {

std::string BossEntryQuestText(const BossEntryGroup& group,
                               const std::string_view name,
                               const uint16_t quest_id,
                               const BossEntryTextMarkup markup) {
  const wz::QuestTemplate* quest = wz::QuestInfo::Get().GetQuest(quest_id);
  const bool dialog = markup == BossEntryTextMarkup::kDialog;
  return std::format("{} must complete {}{}{} to enter {}.", name,
                     dialog ? "#b" : "",
                     quest != nullptr ? quest->name() : std::string_view(),
                     dialog ? "#k" : "", group.name);
}

std::string BossEntryItemLevelText(const BossEntryGroup& group,
                                   const std::string_view name,
                                   const BossEntryTextMarkup markup) {
  const BossItemLevelRequirement required =
      group.requires_item_level.value_or(BossItemLevelRequirement{});
  const bool dialog = markup == BossEntryTextMarkup::kDialog;
  return std::format(
      "{} needs {}{}{} at level {} or higher, worn or in the Equip tab, to "
      "enter {}.",
      name, dialog ? "#b" : "",
      wz::StringInfo::Get().GetItemName(required.item_id), dialog ? "#k" : "",
      required.level, group.name);
}

}  // namespace

std::string BossEntryRefusalText(
    const BossEntryGroup& group, const BossEntryBlock& block,
    const BossEntryTextMarkup markup,
    const std::chrono::system_clock::time_point now) {
  const std::string_view name =
      block.user != nullptr
          ? std::string_view(
                block.user->character_data().character_stat().character_name)
          : std::string_view();
  const character::CharacterRecords* records =
      block.user != nullptr ? &block.user->character_data().records() : nullptr;
  switch (block.refusal) {
    case BossEntryRefusal::kNotEnoughClears:
      return BossEntryClearsText(group, name, block.clears_missing, markup);
    case BossEntryRefusal::kQuestNotAccepted:
      return std::format("{} has not accepted the quest for {}.", name,
                         group.name);
    case BossEntryRefusal::kQuestNotComplete:
      return BossEntryQuestText(group, name, block.quest_missing, markup);
    case BossEntryRefusal::kItemLevel:
      return BossEntryItemLevelText(group, name, markup);
    case BossEntryRefusal::kNoEntriesLeft:
      break;
  }
  return BossEntryBlockedText(group, name, records, now);
}

std::string TimeUntilText(const std::chrono::system_clock::time_point at,
                          const std::chrono::system_clock::time_point now) {
  const std::chrono::minutes wait =
      std::max(std::chrono::ceil<std::chrono::minutes>(at - now),
               std::chrono::minutes(1));
  const auto days = std::chrono::floor<std::chrono::days>(wait);
  const auto hours = std::chrono::floor<std::chrono::hours>(wait - days);
  const auto minutes = wait - days - hours;
  if (days.count() > 0) {
    return std::format("{}d {}h", days.count(), hours.count());
  }
  return std::format("{}h {}m", hours.count(), minutes.count());
}

std::string TimeUntilResetText(
    const TimedRecordPeriod period,
    const std::chrono::system_clock::time_point now) {
  if (!character::TimedRecordPeriodResets(period)) {
    return "never";
  }
  return TimeUntilText(character::NextTimedRecordReset(period, now), now);
}

namespace {

std::string BossEntryWindowLengthText(const std::chrono::minutes window) {
  const auto count = static_cast<int32_t>(window.count());
  const auto plural = [](const int32_t amount, const std::string_view unit) {
    return std::format("{} {}{}", amount, unit, amount == 1 ? "" : "s");
  };
  if (count % kMinutesPerBossEntryWindowDay == 0) {
    return plural(count / kMinutesPerBossEntryWindowDay, "day");
  }
  if (count % kMinutesPerBossEntryWindowHour == 0) {
    return plural(count / kMinutesPerBossEntryWindowHour, "hour");
  }
  return plural(count, "minute");
}

std::optional<std::chrono::system_clock::time_point> OpenBossEntryWindowEnd(
    const BossEntryGroup& group, const character::CharacterRecords* records,
    const std::chrono::system_clock::time_point now) {
  if (records == nullptr) {
    return std::nullopt;
  }
  return character::FindTimedRecordWindowEnd(*records, group.record_key, now);
}

}  // namespace

std::string BossEntryResetText(
    const BossEntryGroup& group, const character::CharacterRecords* records,
    const std::chrono::system_clock::time_point now) {
  if (group.cooldown) {
    return std::format("once every {} hours", group.cooldown->count());
  }
  switch (group.period) {
    case TimedRecordPeriod::kWeek:
      return std::format("this week (resets in {})",
                         TimeUntilResetText(group.period, now));
    case TimedRecordPeriod::kLifetime:
      return "in total (never resets)";
    case TimedRecordPeriod::kWindow:
      if (const auto end = OpenBossEntryWindowEnd(group, records, now)) {
        return std::format("in this window (resets in {})",
                           TimeUntilText(*end, now));
      }
      return std::format("within {} of the first entry",
                         BossEntryWindowLengthText(group.window));
    case TimedRecordPeriod::kDay:
      break;
  }
  return std::format("today (resets in {})",
                     TimeUntilResetText(group.period, now));
}

std::string BossEntryResetInText(
    const BossEntryGroup& group, const character::CharacterRecords& records,
    const std::chrono::system_clock::time_point now) {
  if (group.cooldown) {
    const auto opens_at = BossCooldownEnd(records, group);
    return opens_at > now ? std::format("cooldown ends in {}",
                                        TimeUntilText(opens_at, now))
                          : std::string("cooldown over");
  }
  if (group.period != TimedRecordPeriod::kWindow) {
    return std::format("resets in {}", TimeUntilResetText(group.period, now));
  }
  if (const auto end = OpenBossEntryWindowEnd(group, &records, now)) {
    return std::format("window resets in {}", TimeUntilText(*end, now));
  }
  return std::format("no window open ({} from the first entry)",
                     BossEntryWindowLengthText(group.window));
}

}  // namespace lonems::game::boss

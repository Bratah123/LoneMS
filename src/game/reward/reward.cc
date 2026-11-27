#include "game/reward/reward.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <tuple>
#include <utility>
#include <vector>

#include "game/constants/item/reward_constants.h"
#include "game/constants/job/phantom_constants.h"
#include "game/item/item.h"
#include "game/job/job.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/ascii.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/toml_reader.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/quest_info.h"
#include "wz/reactor_info.h"
#include "wz/string_info.h"

namespace lonems::game::reward {

namespace {

constexpr int64_t kInt32Max = std::numeric_limits<int32_t>::max();
constexpr int64_t kUint16Max = std::numeric_limits<uint16_t>::max();
// Every Ellinia catalog award is even, a final x2 on the rolled half
constexpr int32_t kMaplePointIncrement = 2;
// Mob.wz info/level never passes the client's character level cap
constexpr int64_t kMaxMobLevel = 300;

using Cts = stat::CharacterTemporaryStat;

bool ItemUpApplies(const ItemUpBonus& bonus, const int32_t item_id,
                   const wz::MobTemplate& mob) {
  switch (bonus.type) {
    case ItemUpByItemType::kAll:
      return true;
    case ItemUpByItemType::kItemCode:
      return item_id == bonus.code;
    case ItemUpByItemType::kItemRange:
      return item::ItemSubType(item_id) == bonus.code;
    case ItemUpByItemType::kNotBoss:
      return mob.boss() == 0;
    case ItemUpByItemType::kNone:
      break;
  }
  return false;
}

// A base amount raised by a percent, never below 0 and with no overflow
int64_t AddPercent(const int64_t base, const int64_t percent) {
  const int64_t factor =
      std::clamp<int64_t>(util::kPercent + percent, 0, kInt32Max);
  return std::clamp<int64_t>(base, 0, kInt32Max) * factor / util::kPercent;
}

constexpr size_t kMaxDropSearchQueryLength = 64;
constexpr size_t kMaxDropSearchResults = 64;
constexpr size_t kTrigramDirectScanLimit = 64;
constexpr uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

uint64_t HashLowerName(const std::string_view text) noexcept {
  uint64_t hash = kFnvOffsetBasis;
  for (const char byte : text) {
    hash ^= static_cast<unsigned char>(byte);
    hash *= kFnvPrime;
  }
  return hash;
}

int32_t PackBigram(const char a, const char b) noexcept {
  return (static_cast<int32_t>(static_cast<unsigned char>(a)) << 8) |
         static_cast<int32_t>(static_cast<unsigned char>(b));
}

int32_t PackTrigram(const char a, const char b, const char c) noexcept {
  return (static_cast<int32_t>(static_cast<unsigned char>(a)) << 16) |
         (static_cast<int32_t>(static_cast<unsigned char>(b)) << 8) |
         static_cast<int32_t>(static_cast<unsigned char>(c));
}

void RollEntry(const RewardEntry& entry, const RewardRates& rates,
               const wz::MobTemplate& mob,
               const std::span<const uint16_t> active_quests, util::Rng& rng,
               RewardRollList& out) {
  if (out.size == out.rolls.size()) {
    return;
  }
  if (entry.quest_id != 0 &&
      !std::ranges::contains(active_quests, entry.quest_id)) {
    return;
  }
  const int32_t prob = EffectiveEntryProb(entry, rates, mob);
  if (!rng.Roll(prob, constants::kRewardProbMax)) {
    return;
  }
  out.rolls[out.size++] = RewardRoll{.item_id = entry.item_id,
                                     .count = rng.NextInt(entry.min, entry.max),
                                     .meso = 0,
                                     .quest_id = entry.quest_id,
                                     .period_minutes = entry.period_minutes};
}

size_t RewardUnitSize(const std::span<const RewardEntry> entries,
                      const size_t index) {
  const size_t group = entries[index].group_size;
  return std::clamp<size_t>(group, 1, entries.size() - index);
}

std::string Path(const std::filesystem::path& path) {
  return path.generic_string();
}

using FileLoader = util::TomlReader<RewardLoadError>;

constexpr std::array<std::string_view, 4> kMobKeys = {"id", "meso", "entries",
                                                      "global"};
constexpr std::array<std::string_view, 4> kMesoKeys = {"min", "max", "prob",
                                                       "piles"};
constexpr std::array<std::string_view, 7> kEntryKeys = {
    "item", "min", "max", "prob", "quest", "period", "group"};
constexpr std::array<std::string_view, 6> kReactorEntryKeys = {
    "item", "min", "max", "prob", "quest", "period"};
constexpr size_t kMaxRewardGroupMembers = 32;
constexpr size_t kMaxRewardGroupNameLength = 32;
constexpr std::array<std::string_view, 8> kGlobalKeys = {
    "item", "min_level", "max_level", "min", "max", "prob", "quest", "period"};
constexpr std::array<std::string_view, 1> kGlobalFileKeys = {"global"};
constexpr std::array<std::string_view, 2> kReactorKeys = {"id", "entries"};
constexpr std::string_view kBoxTableKey = "box";
constexpr std::array<std::string_view, 2> kBoxKeys = {"id", "entries"};
constexpr std::array<std::string_view, 7> kBoxEntryKeys = {
    "item", "min", "max", "weight", "period", "jobs", "job_categories"};
constexpr int64_t kMaxBoxEntryJobId = std::numeric_limits<int16_t>::max();

std::optional<RewardEntry> LoadEntry(FileLoader& loader,
                                     const toml::table& row) {
  const std::optional<int64_t> item_id =
      loader.RequiredInt(row, "item", 1, kInt32Max);
  const std::optional<int64_t> min =
      loader.RequiredInt(row, "min", 1, kInt32Max);
  const std::optional<int64_t> max =
      loader.RequiredInt(row, "max", 1, kInt32Max);
  const std::optional<int64_t> prob =
      loader.RequiredInt(row, "prob", 1, constants::kRewardProbMax);
  const std::optional<int64_t> quest = loader.Int(row, "quest", 1, kUint16Max);
  const std::optional<int64_t> period = loader.Int(row, "period", 1, kInt32Max);
  if (!item_id || !min || !max || !prob) {
    return std::nullopt;
  }
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(static_cast<int32_t>(*item_id));
  if (item == nullptr) {
    loader.Error(row, "item",
                 std::format("item {} is not in Item.wz", *item_id));
    return std::nullopt;
  }
  if (*min > *max) {
    loader.Error(row, "min", std::format("min {} is above max {}", *min, *max));
    return std::nullopt;
  }
  if (const int32_t slot_max = item::GetSlotMax(*item); *max > slot_max) {
    loader.Error(row, "max",
                 std::format("max {} is above item {}'s slotMax {}", *max,
                             *item_id, slot_max));
    return std::nullopt;
  }
  if (quest &&
      wz::QuestInfo::Get().GetQuest(static_cast<int32_t>(*quest)) == nullptr) {
    loader.Error(row, "quest",
                 std::format("quest {} is not in Quest.wz", *quest));
    return std::nullopt;
  }
  return RewardEntry{
      .item_id = static_cast<int32_t>(*item_id),
      .min = static_cast<int32_t>(*min),
      .max = static_cast<int32_t>(*max),
      .prob = static_cast<int32_t>(*prob),
      .quest_id = static_cast<uint16_t>(quest.value_or(0)),
      .period_minutes = static_cast<int32_t>(period.value_or(0))};
}

std::optional<MesoReward> LoadMeso(FileLoader& loader, const toml::node& node) {
  const toml::table* table = node.as_table();
  if (table == nullptr) {
    loader.Error(node, "meso", "must be a table { min, max, prob, piles? }");
    return std::nullopt;
  }
  loader.CheckKeys(*table, kMesoKeys, "meso");
  const std::optional<int64_t> min =
      loader.RequiredInt(*table, "min", 1, kInt32Max);
  const std::optional<int64_t> max =
      loader.RequiredInt(*table, "max", 1, kInt32Max);
  const std::optional<int64_t> prob =
      loader.RequiredInt(*table, "prob", 0, constants::kRewardProbMax);
  const std::optional<int64_t> piles =
      loader.Int(*table, "piles", 1, constants::kMaxMesoPiles);
  if (!min || !max || !prob) {
    return std::nullopt;
  }
  if (*min > *max) {
    loader.Error(*table, "min",
                 std::format("min {} is above max {}", *min, *max));
    return std::nullopt;
  }
  return MesoReward{.min = static_cast<int32_t>(*min),
                    .max = static_cast<int32_t>(*max),
                    .prob = static_cast<int32_t>(*prob),
                    .piles = static_cast<int32_t>(piles.value_or(1))};
}

void LoadReactorEntries(FileLoader& loader, const toml::table& table,
                        std::vector<RewardEntry>& entries) {
  const toml::node* node = table.get("entries");
  if (node == nullptr) {
    return;
  }
  const toml::array* rows = node->as_array();
  if (rows == nullptr) {
    loader.Error(*node, "entries", "must be an array of { item, ... }");
    return;
  }
  for (const toml::node& row : *rows) {
    const toml::table* entry = row.as_table();
    if (entry == nullptr) {
      loader.Error(row, "entries", "each entry must be a table");
      continue;
    }
    loader.CheckKeys(*entry, kReactorEntryKeys, "an entry");
    if (std::optional<RewardEntry> loaded = LoadEntry(loader, *entry)) {
      entries.push_back(*loaded);
    }
  }
}

struct LoadedRewardRow {
  RewardEntry entry;
  std::string group;
  const toml::table* source = nullptr;
};

std::optional<std::string> LoadRewardGroupName(FileLoader& loader,
                                               const toml::table& row) {
  const toml::node* node = row.get("group");
  if (node == nullptr) {
    return std::string();
  }
  std::optional<std::string> name = node->value_exact<std::string>();
  if (!name || name->empty() || name->size() > kMaxRewardGroupNameLength) {
    loader.Error(*node, "group",
                 std::format("must be a name of 1 to {} characters",
                             kMaxRewardGroupNameLength));
    return std::nullopt;
  }
  return name;
}

size_t AppendRewardGroup(FileLoader& loader,
                         const std::span<const LoadedRewardRow> rows,
                         const size_t first,
                         std::vector<RewardEntry>& entries) {
  const LoadedRewardRow& head = rows[first];
  size_t members = 0;
  for (size_t index = first; index < rows.size(); ++index) {
    if (rows[index].group != head.group) {
      continue;
    }
    ++members;
    if (rows[index].entry.prob != head.entry.prob) {
      loader.Error(
          *rows[index].source, "prob",
          std::format("group {} needs one prob for every member, "
                      "{} differs from {}",
                      head.group, rows[index].entry.prob, head.entry.prob));
    }
  }
  if (members > kMaxRewardGroupMembers) {
    loader.Error(*head.source, "group",
                 std::format("group {} has {} members, at most {} are allowed",
                             head.group, members, kMaxRewardGroupMembers));
    return members;
  }
  for (size_t index = first; index < rows.size(); ++index) {
    if (rows[index].group == head.group) {
      RewardEntry member = rows[index].entry;
      member.group_size = static_cast<uint8_t>(members);
      entries.push_back(member);
    }
  }
  return members;
}

size_t AppendRewardRows(FileLoader& loader,
                        const std::span<const LoadedRewardRow> rows,
                        std::vector<RewardEntry>& entries) {
  std::vector<std::string_view> placed_groups;
  size_t drop_slots = 0;
  for (size_t index = 0; index < rows.size(); ++index) {
    const LoadedRewardRow& row = rows[index];
    if (row.group.empty()) {
      entries.push_back(row.entry);
      ++drop_slots;
      continue;
    }
    if (std::ranges::contains(placed_groups, std::string_view(row.group))) {
      continue;
    }
    placed_groups.emplace_back(row.group);
    std::ignore = AppendRewardGroup(loader, rows, index, entries);
    ++drop_slots;
  }
  return drop_slots;
}

void LoadMob(FileLoader& loader, const toml::table& table,
             std::vector<MobReward>& mobs, std::vector<RewardEntry>& entries,
             std::vector<int32_t>& lines) {
  loader.CheckKeys(table, kMobKeys, "[[mob]]");
  const toml::node* ids = table.get("id");
  if (ids == nullptr) {
    loader.Error(table, "id", "a mob reward needs at least one mob id");
    return;
  }
  MobReward mob{.mob_id = 0,
                .meso = std::nullopt,
                .first_entry = static_cast<uint32_t>(entries.size()),
                .entry_count = 0,
                .global = true};
  if (const toml::node* meso = table.get("meso")) {
    mob.meso = LoadMeso(loader, *meso);
  }
  if (const std::optional<bool> global = loader.Bool(table, "global")) {
    mob.global = *global;
  }
  std::vector<LoadedRewardRow> loaded_rows;
  if (const toml::node* node = table.get("entries")) {
    const toml::array* rows = node->as_array();
    if (rows == nullptr) {
      loader.Error(*node, "entries", "must be an array of { item, ... }");
    } else {
      for (const toml::node& row : *rows) {
        const toml::table* entry = row.as_table();
        if (entry == nullptr) {
          loader.Error(row, "entries", "each entry must be a table");
          continue;
        }
        loader.CheckKeys(*entry, kEntryKeys, "an entry");
        std::optional<RewardEntry> loaded = LoadEntry(loader, *entry);
        std::optional<std::string> group = LoadRewardGroupName(loader, *entry);
        if (loaded && group) {
          loaded_rows.push_back(
              {.entry = *loaded, .group = std::move(*group), .source = entry});
        }
      }
    }
  }
  const size_t drop_slots = AppendRewardRows(loader, loaded_rows, entries);
  mob.entry_count = static_cast<uint32_t>(entries.size() - mob.first_entry);
  const size_t meso_slots =
      mob.meso ? static_cast<size_t>(mob.meso->piles) : size_t{1};
  if (drop_slots + meso_slots > constants::kMaxRewardsPerKill) {
    loader.Error(
        table, "entries",
        std::format("mob reward has {} drops and {} meso piles, at most {} "
                    "can drop",
                    drop_slots, meso_slots, constants::kMaxRewardsPerKill));
  }
  const auto add = [&](const toml::node& node) {
    const auto id = node.value_exact<int64_t>();
    if (!id || *id < 1 || *id > kInt32Max) {
      loader.Error(node, "id", "expected a positive mob id");
      return;
    }
    mob.mob_id = static_cast<int32_t>(*id);
    if (wz::MobInfo::Get().GetMobTemplate(mob.mob_id) == nullptr) {
      loader.Error(node, "id",
                   std::format("mob {} is not in Mob.wz", mob.mob_id));
      return;
    }
    mobs.push_back(mob);
    lines.push_back(static_cast<int32_t>(node.source().begin.line));
  };
  if (const toml::array* list = ids->as_array()) {
    if (list->empty()) {
      loader.Error(*ids, "id", "a mob reward needs at least one mob id");
    }
    for (const toml::node& node : *list) {
      add(node);
    }
  } else {
    add(*ids);
  }
}

void LoadGlobal(FileLoader& loader, const toml::table& table,
                std::vector<GlobalReward>& globals) {
  loader.CheckKeys(table, kGlobalKeys, "[[global]]");
  const std::optional<int64_t> min_level =
      loader.RequiredInt(table, "min_level", 1, kMaxMobLevel);
  const std::optional<int64_t> max_level =
      loader.RequiredInt(table, "max_level", 1, kMaxMobLevel);
  std::optional<RewardEntry> entry = LoadEntry(loader, table);
  if (!min_level || !max_level || !entry) {
    return;
  }
  if (*min_level > *max_level) {
    loader.Error(table, "min_level",
                 std::format("min_level {} is above max_level {}", *min_level,
                             *max_level));
    return;
  }
  globals.push_back({.entry = *entry,
                     .min_level = static_cast<int32_t>(*min_level),
                     .max_level = static_cast<int32_t>(*max_level)});
}

void LoadReactor(FileLoader& loader, const toml::table& table,
                 std::vector<ReactorReward>& reactors,
                 std::vector<RewardEntry>& entries,
                 std::vector<int32_t>& lines) {
  loader.CheckKeys(table, kReactorKeys, "[[reactor]]");
  const toml::node* ids = table.get("id");
  if (ids == nullptr) {
    loader.Error(table, "id", "a reactor reward needs at least one id");
    return;
  }
  ReactorReward reactor{.reactor_id = 0,
                        .first_entry = static_cast<uint32_t>(entries.size()),
                        .entry_count = 0};
  LoadReactorEntries(loader, table, entries);
  reactor.entry_count =
      static_cast<uint32_t>(entries.size() - reactor.first_entry);
  for (const RewardEntry& entry :
       std::span(entries).subspan(reactor.first_entry)) {
    if (entry.period_minutes != 0) {
      loader.Error(table, "entries",
                   std::format("item {} has a period, which a reactor drop "
                               "cannot carry",
                               entry.item_id));
    }
  }
  if (reactor.entry_count > constants::kMaxRewardsPerKill) {
    loader.Error(
        table, "entries",
        std::format("reactor reward has {} entries, at most {} can "
                    "drop",
                    reactor.entry_count, constants::kMaxRewardsPerKill));
  }
  const auto add = [&](const toml::node& node) {
    const auto id = node.value_exact<int64_t>();
    if (!id || *id < 1 || *id > kInt32Max) {
      loader.Error(node, "id", "expected a positive reactor id");
      return;
    }
    reactor.reactor_id = static_cast<int32_t>(*id);
    if (wz::ReactorInfo::Get().GetReactorTemplate(reactor.reactor_id) ==
        nullptr) {
      loader.Error(
          node, "id",
          std::format("reactor {} is not in Reactor.wz", reactor.reactor_id));
      return;
    }
    reactors.push_back(reactor);
    lines.push_back(static_cast<int32_t>(node.source().begin.line));
  };
  if (const toml::array* list = ids->as_array()) {
    if (list->empty()) {
      loader.Error(*ids, "id", "a reactor reward needs at least one id");
    }
    for (const toml::node& node : *list) {
      add(node);
    }
  } else {
    add(*ids);
  }
}

const toml::array* TableArray(FileLoader& loader, const toml::table& file,
                              const std::string_view key) {
  const toml::node* node = file.get(key);
  if (node == nullptr) {
    return nullptr;
  }
  const toml::array* array = node->as_array();
  if (array == nullptr || !array->is_array_of_tables()) {
    loader.Error(*node, key, std::format("must be [[{}]] tables", key));
    return nullptr;
  }
  return array;
}

std::optional<std::vector<int32_t>> LoadBoxIntList(FileLoader& loader,
                                                   const toml::table& row,
                                                   const std::string_view key,
                                                   const int64_t min,
                                                   const int64_t max) {
  const toml::node* node = row.get(key);
  if (node == nullptr) {
    return std::vector<int32_t>();
  }
  const toml::array* list = node->as_array();
  if (list == nullptr || list->empty() ||
      list->size() > constants::kMaxBoxEntryJobs) {
    loader.Error(
        *node, key,
        std::format("must list 1 to {} numbers", constants::kMaxBoxEntryJobs));
    return std::nullopt;
  }
  std::vector<int32_t> values;
  values.reserve(list->size());
  for (const toml::node& element : *list) {
    const std::optional<int64_t> value = element.value_exact<int64_t>();
    if (!value || *value < min || *value > max) {
      loader.Error(
          element, key,
          std::format("each value must be an integer in {}..{}", min, max));
      return std::nullopt;
    }
    values.push_back(static_cast<int32_t>(*value));
  }
  std::ranges::sort(values);
  const auto duplicates = std::ranges::unique(values);
  values.erase(duplicates.begin(), duplicates.end());
  return values;
}

std::optional<BoxRewardEntry> LoadBoxEntry(FileLoader& loader,
                                           const toml::table& row,
                                           const int32_t box_item_id) {
  loader.CheckKeys(row, kBoxEntryKeys,
                   std::format("a box {} entry", box_item_id));
  const std::optional<int64_t> item_id =
      loader.RequiredInt(row, "item", 1, kInt32Max);
  const std::optional<int64_t> min =
      loader.RequiredInt(row, "min", 1, kInt32Max);
  const std::optional<int64_t> max =
      loader.RequiredInt(row, "max", 1, kInt32Max);
  const std::optional<int64_t> weight =
      loader.RequiredInt(row, "weight", 1, kInt32Max);
  const std::optional<int64_t> period = loader.Int(row, "period", 1, kInt32Max);
  std::optional<std::vector<int32_t>> jobs =
      LoadBoxIntList(loader, row, "jobs", 0, kMaxBoxEntryJobId);
  const std::optional<std::vector<int32_t>> categories = LoadBoxIntList(
      loader, row, "job_categories", 0, constants::kMaxBoxJobCategory);
  if (!item_id || !min || !max || !weight || !jobs || !categories) {
    return std::nullopt;
  }
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(static_cast<int32_t>(*item_id));
  if (item == nullptr) {
    loader.Error(row, "item",
                 std::format("box {}: item {} is not in Item.wz", box_item_id,
                             *item_id));
    return std::nullopt;
  }
  if (*min > *max) {
    loader.Error(row, "min",
                 std::format("box {}: item {} min {} is above max {}",
                             box_item_id, *item_id, *min, *max));
    return std::nullopt;
  }
  if (const int32_t slot_max = item::GetSlotMax(*item); *max > slot_max) {
    loader.Error(row, "max",
                 std::format("box {}: max {} is above item {}'s slotMax {}",
                             box_item_id, *max, *item_id, slot_max));
    return std::nullopt;
  }
  uint16_t category_bits = 0;
  for (const int32_t category : *categories) {
    category_bits |=
        static_cast<uint16_t>(1U << static_cast<uint32_t>(category));
  }
  return BoxRewardEntry{
      .item_id = static_cast<int32_t>(*item_id),
      .min = static_cast<int32_t>(*min),
      .max = static_cast<int32_t>(*max),
      .weight = static_cast<int32_t>(*weight),
      .period_minutes = static_cast<int32_t>(period.value_or(0)),
      .jobs = std::move(*jobs),
      .job_category_bits = category_bits};
}

std::optional<BoxReward> LoadBox(FileLoader& loader, const toml::table& table) {
  loader.CheckKeys(table, kBoxKeys, "[[box]]");
  const std::optional<int64_t> id =
      loader.RequiredInt(table, "id", 1, kInt32Max);
  if (!id) {
    return std::nullopt;
  }
  BoxReward box{.box_item_id = static_cast<int32_t>(*id), .entries = {}};
  if (wz::ItemInfo::Get().GetItem(box.box_item_id) == nullptr) {
    loader.Error(table, "id",
                 std::format("box {} is not in Item.wz", box.box_item_id));
    return std::nullopt;
  }
  const toml::node* node = table.get("entries");
  const toml::array* rows = node != nullptr ? node->as_array() : nullptr;
  if (rows == nullptr || rows->empty() ||
      rows->size() > constants::kMaxBoxEntries) {
    loader.Error(table, "entries",
                 std::format("box {} must list 1 to {} entries of {{ item, "
                             "min, max, weight }}",
                             box.box_item_id, constants::kMaxBoxEntries));
    return std::nullopt;
  }
  const size_t errors_before = loader.error_count();
  box.entries.reserve(rows->size());
  for (const toml::node& row : *rows) {
    const toml::table* entry = row.as_table();
    if (entry == nullptr) {
      loader.Error(
          row, "entries",
          std::format("box {}: each entry must be a table", box.box_item_id));
      continue;
    }
    if (std::optional<BoxRewardEntry> loaded =
            LoadBoxEntry(loader, *entry, box.box_item_id)) {
      box.entries.push_back(std::move(*loaded));
    }
  }
  if (loader.error_count() != errors_before) {
    return std::nullopt;
  }
  if (std::ranges::all_of(box.entries, &BoxRewardEntry::job_filtered)) {
    loader.Error(table, "entries",
                 std::format("box {} needs an entry with no jobs or "
                             "job_categories, so every opener can roll",
                             box.box_item_id));
    return std::nullopt;
  }
  return box;
}

void LoadBoxFiles(const std::filesystem::path& root,
                  std::vector<RewardLoadError>& errors,
                  std::vector<BoxReward>& boxes) {
  std::vector<std::pair<int32_t, std::string>> seen;
  for (const std::filesystem::path& file : util::TomlFilesIn(root)) {
    FileLoader loader(Path(file), errors);
    toml::parse_result parsed = toml::parse_file(Path(file));
    if (!parsed) {
      loader.Error(parsed.error().source(), "", parsed.error().description());
      continue;
    }
    loader.CheckKeys(parsed.table(), std::span(&kBoxTableKey, 1), "a box file");
    const toml::array* tables =
        TableArray(loader, parsed.table(), kBoxTableKey);
    if (tables == nullptr) {
      continue;
    }
    for (const toml::node& node : *tables) {
      const toml::table& table = *node.as_table();
      if (std::optional<BoxReward> box = LoadBox(loader, table)) {
        seen.emplace_back(
            box->box_item_id,
            std::format("{}:{}", loader.path(), table.source().begin.line));
        boxes.push_back(std::move(*box));
      }
    }
  }
  std::ranges::sort(seen);
  for (size_t i = 1; i < seen.size(); ++i) {
    if (seen[i].first == seen[i - 1].first) {
      errors.push_back(
          {.path = seen[i].second,
           .line = 0,
           .key = "id",
           .message = std::format("box {} is already listed at {}",
                                  seen[i].first, seen[i - 1].second)});
    }
  }
}

// Every .toml of root holds [[kind]] tables. An id listed twice is an error
template <typename Reward>
void LoadRewardFiles(
    const std::filesystem::path& root, const std::string_view kind,
    int32_t Reward::* const id, std::vector<RewardLoadError>& errors,
    std::vector<Reward>& rewards, std::vector<RewardEntry>& entries,
    void (*const load)(FileLoader&, const toml::table&, std::vector<Reward>&,
                       std::vector<RewardEntry>&, std::vector<int32_t>&)) {
  const std::string where = std::format("a {} file", kind);
  std::vector<std::pair<int32_t, std::string>> seen;
  for (const std::filesystem::path& file : util::TomlFilesIn(root)) {
    FileLoader loader(Path(file), errors);
    toml::parse_result parsed = toml::parse_file(Path(file));
    if (!parsed) {
      loader.Error(parsed.error().source(), "", parsed.error().description());
      continue;
    }
    loader.CheckKeys(parsed.table(), std::span(&kind, 1), where);
    const toml::array* tables = TableArray(loader, parsed.table(), kind);
    if (tables == nullptr) {
      continue;
    }
    std::vector<int32_t> lines;
    const size_t first = rewards.size();
    for (const toml::node& node : *tables) {
      load(loader, *node.as_table(), rewards, entries, lines);
    }
    for (size_t i = first; i < rewards.size(); ++i) {
      seen.emplace_back(rewards[i].*id,
                        std::format("{}:{}", loader.path(), lines[i - first]));
    }
  }
  std::ranges::sort(seen);
  for (size_t i = 1; i < seen.size(); ++i) {
    if (seen[i].first == seen[i - 1].first) {
      errors.push_back(
          {.path = seen[i].second,
           .line = 0,
           .key = "id",
           .message = std::format("{} {} is already listed at {}", kind,
                                  seen[i].first, seen[i - 1].second)});
    }
  }
}

}  // namespace

RewardInfo::RewardInfo(std::vector<MobReward> mobs,
                       std::vector<RewardEntry> entries,
                       std::vector<GlobalReward> globals,
                       std::vector<ReactorReward> reactors,
                       std::vector<BoxReward> boxes,
                       const wz::StringInfo* const strings)
    : mobs_(std::move(mobs)),
      reactors_(std::move(reactors)),
      boxes_(std::move(boxes)),
      entries_(std::move(entries)),
      globals_(std::move(globals)),
      globals_by_item_(globals_) {
  std::ranges::sort(mobs_, {}, &MobReward::mob_id);
  std::ranges::sort(reactors_, {}, &ReactorReward::reactor_id);
  mob_index_.Build(mobs_, &MobReward::mob_id);
  reactor_index_.Build(reactors_, &ReactorReward::reactor_id);

  std::ranges::sort(globals_by_item_, {}, [](const GlobalReward& reward) {
    return std::tuple(reward.entry.item_id, reward.min_level, reward.max_level);
  });
  for (size_t i = 0; i < globals_by_item_.size();) {
    const int32_t item_id = globals_by_item_[i].entry.item_id;
    size_t end = i + 1;
    while (end < globals_by_item_.size() &&
           globals_by_item_[end].entry.item_id == item_id) {
      ++end;
    }
    if (item_id != 0) {
      global_ranges_.push_back({.key = item_id,
                                .first = static_cast<uint32_t>(i),
                                .count = static_cast<uint32_t>(end - i)});
    }
    i = end;
  }
  global_ranges_.shrink_to_fit();
  global_index_.Build(global_ranges_, &ItemRange::key);
  std::ranges::sort(boxes_, {}, &BoxReward::box_item_id);

  for (const MobReward& mob : mobs_) {
    for (const RewardEntry& entry : this->entries(mob)) {
      if (entry.item_id != 0 && entry.prob > 0) {
        droppers_.push_back(ItemDropper{.item_id = entry.item_id,
                                        .mob_id = mob.mob_id,
                                        .min = entry.min,
                                        .max = entry.max,
                                        .prob = entry.prob,
                                        .quest_id = entry.quest_id,
                                        .group_size = entry.group_size});
      }
    }
  }
  const auto identity = [](const ItemDropper& dropper) {
    return std::tuple(dropper.item_id, dropper.mob_id, dropper.quest_id);
  };
  const auto sort_key = [](const ItemDropper& dropper) {
    const int32_t unit = std::max<int32_t>(dropper.group_size, 1);
    return std::tuple(dropper.item_id, dropper.mob_id, dropper.quest_id,
                      -(dropper.prob / unit));
  };
  std::ranges::sort(droppers_, {}, sort_key);
  const auto [first, last] = std::ranges::unique(
      droppers_, [&](const ItemDropper& left, const ItemDropper& right) {
        return identity(left) == identity(right);
      });
  droppers_.erase(first, last);
  droppers_.shrink_to_fit();

  for (size_t i = 0; i < droppers_.size();) {
    const int32_t item_id = droppers_[i].item_id;
    size_t end = i + 1;
    while (end < droppers_.size() && droppers_[end].item_id == item_id) {
      ++end;
    }
    dropper_ranges_.push_back({.key = item_id,
                               .first = static_cast<uint32_t>(i),
                               .count = static_cast<uint32_t>(end - i)});
    i = end;
  }
  dropper_ranges_.shrink_to_fit();
  dropper_index_.Build(dropper_ranges_, &ItemRange::key);

  if (strings != nullptr) {
    BuildNameIndex(*strings);
  }
}

void RewardInfo::BuildNameIndex(const wz::StringInfo& strings) {
  std::vector<int32_t> item_ids;
  item_ids.reserve(dropper_ranges_.size() + global_ranges_.size());
  size_t drop_i = 0;
  size_t global_i = 0;
  while (drop_i < dropper_ranges_.size() || global_i < global_ranges_.size()) {
    int32_t next_id = 0;
    if (global_i == global_ranges_.size() ||
        (drop_i < dropper_ranges_.size() &&
         dropper_ranges_[drop_i].key < global_ranges_[global_i].key)) {
      next_id = dropper_ranges_[drop_i++].key;
    } else if (drop_i == dropper_ranges_.size() ||
               global_ranges_[global_i].key < dropper_ranges_[drop_i].key) {
      next_id = global_ranges_[global_i++].key;
    } else {
      next_id = dropper_ranges_[drop_i++].key;
      ++global_i;
    }
    item_ids.push_back(next_id);
  }

  droppable_items_.reserve(item_ids.size());
  for (const int32_t item_id : item_ids) {
    const std::string_view name = util::TrimAscii(strings.GetItemName(item_id));
    if (name.empty()) {
      continue;
    }
    const size_t length =
        std::min<size_t>(name.size(), std::numeric_limits<uint16_t>::max());
    const auto offset = static_cast<uint32_t>(droppable_lower_names_.size());
    droppable_lower_names_.reserve(droppable_lower_names_.size() + length);
    for (size_t i = 0; i < length; ++i) {
      droppable_lower_names_.push_back(util::ToLowerAscii(name[i]));
    }
    droppable_items_.push_back({.item_id = item_id,
                                .name_offset = offset,
                                .name_length = static_cast<uint16_t>(length)});
  }
  droppable_items_.shrink_to_fit();
  droppable_lower_names_.shrink_to_fit();
  if (droppable_items_.empty()) {
    return;
  }

  std::vector<uint32_t> by_name(droppable_items_.size());
  for (size_t i = 0; i < by_name.size(); ++i) {
    by_name[i] = static_cast<uint32_t>(i);
  }
  std::ranges::sort(by_name, [&](const uint32_t left, const uint32_t right) {
    const std::string_view left_name = DroppableLowerName(left);
    const std::string_view right_name = DroppableLowerName(right);
    if (left_name != right_name) {
      return left_name < right_name;
    }
    return droppable_items_[left].item_id < droppable_items_[right].item_id;
  });

  std::vector<ExactNameSlot> exact_entries;
  exact_name_items_.reserve(by_name.size());
  for (size_t i = 0; i < by_name.size();) {
    const std::string_view name = DroppableLowerName(by_name[i]);
    const auto first = static_cast<uint32_t>(exact_name_items_.size());
    size_t end = i;
    while (end < by_name.size() && DroppableLowerName(by_name[end]) == name) {
      exact_name_items_.push_back(droppable_items_[by_name[end]].item_id);
      ++end;
    }
    exact_entries.push_back({.hash = HashLowerName(name),
                             .sample_index = by_name[i],
                             .first = first,
                             .count = static_cast<uint32_t>(end - i)});
    i = end;
  }
  exact_name_items_.shrink_to_fit();

  const size_t exact_target =
      std::max<size_t>(((exact_entries.size() * 5) + 2) / 3, 2);
  const size_t exact_capacity = std::bit_ceil(exact_target);
  exact_name_slots_.assign(exact_capacity, ExactNameSlot{});
  exact_name_mask_ = static_cast<uint32_t>(exact_capacity - 1);
  for (const ExactNameSlot& entry : exact_entries) {
    uint32_t pos = static_cast<uint32_t>(entry.hash) & exact_name_mask_;
    while (exact_name_slots_[pos].count != 0) {
      pos = (pos + 1) & exact_name_mask_;
    }
    exact_name_slots_[pos] = entry;
  }

  std::vector<std::pair<int32_t, uint32_t>> bigrams;
  std::vector<std::pair<int32_t, uint32_t>> trigrams;
  bigrams.reserve(droppable_lower_names_.size());
  trigrams.reserve(droppable_lower_names_.size());
  for (uint32_t i = 0; i < droppable_items_.size(); ++i) {
    const std::string_view name = DroppableLowerName(i);
    for (size_t pos = 0; pos + 1 < name.size(); ++pos) {
      bigrams.emplace_back(PackBigram(name[pos], name[pos + 1]), i);
    }
    for (size_t pos = 0; pos + 2 < name.size(); ++pos) {
      trigrams.emplace_back(
          PackTrigram(name[pos], name[pos + 1], name[pos + 2]), i);
    }
  }

  const auto build_ngrams = [](std::vector<std::pair<int32_t, uint32_t>>& pairs,
                               std::vector<ItemRange>& ranges,
                               std::vector<uint32_t>& postings,
                               util::FlatIntIndex& index) {
    std::ranges::sort(pairs);
    const auto [dup_first, dup_last] = std::ranges::unique(pairs);
    pairs.erase(dup_first, dup_last);
    postings.reserve(pairs.size());
    for (size_t i = 0; i < pairs.size();) {
      const int32_t key = pairs[i].first;
      const auto first = static_cast<uint32_t>(postings.size());
      size_t end = i;
      while (end < pairs.size() && pairs[end].first == key) {
        postings.push_back(pairs[end].second);
        ++end;
      }
      ranges.push_back({.key = key,
                        .first = first,
                        .count = static_cast<uint32_t>(end - i)});
      i = end;
    }
    ranges.shrink_to_fit();
    postings.shrink_to_fit();
    index.Build(ranges, &ItemRange::key);
  };

  build_ngrams(bigrams, bigram_ranges_, bigram_postings_, bigram_index_);
  build_ngrams(trigrams, trigram_ranges_, trigram_postings_, trigram_index_);
}

std::string_view RewardInfo::DroppableLowerName(const size_t index) const {
  const DroppableItem& item = droppable_items_[index];
  return std::string_view(droppable_lower_names_)
      .substr(item.name_offset, item.name_length);
}

std::span<const ItemDropper> RewardInfo::GetDroppers(
    const int32_t item_id) const {
  const ItemRange* range = dropper_index_.Lookup(dropper_ranges_, item_id);
  return range != nullptr
             ? std::span(droppers_).subspan(range->first, range->count)
             : std::span<const ItemDropper>{};
}

std::span<const GlobalReward> RewardInfo::GetGlobalRewards(
    const int32_t item_id) const {
  const ItemRange* range = global_index_.Lookup(global_ranges_, item_id);
  return range != nullptr
             ? std::span(globals_by_item_).subspan(range->first, range->count)
             : std::span<const GlobalReward>{};
}

bool RewardInfo::HasDroppers(const int32_t item_id) const {
  return dropper_index_.Find(item_id) != util::FlatIntIndex::kNotFound ||
         global_index_.Find(item_id) != util::FlatIntIndex::kNotFound;
}

std::span<const int32_t> RewardInfo::FindExactDroppableItems(
    const std::string_view name) const {
  const std::string_view trimmed = util::TrimAscii(name);
  if (trimmed.empty() || exact_name_slots_.empty() ||
      trimmed.size() > kMaxDropSearchQueryLength) {
    return {};
  }
  std::array<char, kMaxDropSearchQueryLength> lower{};
  for (size_t i = 0; i < trimmed.size(); ++i) {
    lower[i] = util::ToLowerAscii(trimmed[i]);
  }
  const std::string_view needle(lower.data(), trimmed.size());
  const uint64_t hash = HashLowerName(needle);
  uint32_t pos = static_cast<uint32_t>(hash) & exact_name_mask_;
  while (exact_name_slots_[pos].count != 0) {
    const ExactNameSlot& slot = exact_name_slots_[pos];
    if (slot.hash == hash && DroppableLowerName(slot.sample_index) == needle) {
      return std::span(exact_name_items_).subspan(slot.first, slot.count);
    }
    pos = (pos + 1) & exact_name_mask_;
  }
  return {};
}

DroppableItemSearchResult RewardInfo::SearchDroppableItems(
    const std::string_view query, const std::span<int32_t> out) const {
  const std::string_view trimmed = util::TrimAscii(query);
  if (trimmed.empty() || out.empty()) {
    return {};
  }

  struct RankedMatch {
    int32_t item_id = 0;
    uint16_t name_length = 0;
    uint8_t rank = 0;
  };
  const auto better = [](const RankedMatch& left, const RankedMatch& right) {
    return std::tuple(left.rank, left.name_length, left.item_id) <
           std::tuple(right.rank, right.name_length, right.item_id);
  };

  std::array<RankedMatch, kMaxDropSearchResults> top{};
  const size_t limit = std::min(out.size(), top.size());
  size_t count = 0;
  size_t total = 0;
  const auto push = [&](const RankedMatch match) {
    ++total;
    if (count < limit) {
      top[count++] = match;
      size_t i = count - 1;
      while (i > 0 && better(top[i], top[i - 1])) {
        std::swap(top[i], top[i - 1]);
        --i;
      }
      return;
    }
    if (!better(match, top[count - 1])) {
      return;
    }
    top[count - 1] = match;
    size_t i = count - 1;
    while (i > 0 && better(top[i], top[i - 1])) {
      std::swap(top[i], top[i - 1]);
      --i;
    }
  };

  int32_t exact_id = 0;
  if (const std::optional<int32_t> parsed = util::ParseInt32(trimmed);
      parsed && *parsed > 0 && HasDroppers(*parsed)) {
    exact_id = *parsed;
    push({.item_id = exact_id, .name_length = 0, .rank = 0});
  }

  if (trimmed.size() <= kMaxDropSearchQueryLength &&
      !droppable_items_.empty()) {
    std::array<char, kMaxDropSearchQueryLength> lower{};
    for (size_t i = 0; i < trimmed.size(); ++i) {
      lower[i] = util::ToLowerAscii(trimmed[i]);
    }
    const std::string_view needle(lower.data(), trimmed.size());

    const auto consider = [&](const uint32_t index) {
      const DroppableItem& item = droppable_items_[index];
      if (item.item_id == exact_id) {
        return;
      }
      const std::string_view name = DroppableLowerName(index);
      const size_t pos = name.find(needle);
      if (pos == std::string_view::npos) {
        return;
      }
      uint8_t rank = 4;
      if (name.size() == needle.size()) {
        rank = 1;
      } else if (pos == 0) {
        rank = 2;
      } else if (!util::IsAlnumAscii(name[pos - 1])) {
        rank = 3;
      }
      push({.item_id = item.item_id,
            .name_length = item.name_length,
            .rank = rank});
    };

    if (needle.size() == 1) {
      for (uint32_t i = 0; i < droppable_items_.size(); ++i) {
        consider(i);
      }
    } else if (needle.size() == 2) {
      if (const ItemRange* range = bigram_index_.Lookup(
              bigram_ranges_, PackBigram(needle[0], needle[1]))) {
        for (const uint32_t index :
             std::span(bigram_postings_).subspan(range->first, range->count)) {
          consider(index);
        }
      }
    } else {
      const ItemRange* smallest = nullptr;
      const ItemRange* second = nullptr;
      bool possible = true;
      for (size_t i = 0; i + 2 < needle.size(); ++i) {
        const ItemRange* range = trigram_index_.Lookup(
            trigram_ranges_,
            PackTrigram(needle[i], needle[i + 1], needle[i + 2]));
        if (range == nullptr) {
          possible = false;
          break;
        }
        if (smallest == nullptr || range->count < smallest->count) {
          if (smallest != range) {
            second = smallest;
            smallest = range;
          }
        } else if (range != smallest &&
                   (second == nullptr || range->count < second->count)) {
          second = range;
        }
      }
      if (possible && smallest != nullptr) {
        const std::span<const uint32_t> primary =
            std::span(trigram_postings_)
                .subspan(smallest->first, smallest->count);
        if (second != nullptr && primary.size() > kTrigramDirectScanLimit) {
          const std::span<const uint32_t> filter =
              std::span(trigram_postings_)
                  .subspan(second->first, second->count);
          size_t a = 0;
          size_t b = 0;
          while (a < primary.size() && b < filter.size()) {
            if (primary[a] == filter[b]) {
              consider(primary[a]);
              ++a;
              ++b;
            } else if (primary[a] < filter[b]) {
              ++a;
            } else {
              ++b;
            }
          }
        } else {
          for (const uint32_t index : primary) {
            consider(index);
          }
        }
      }
    }
  }

  for (size_t i = 0; i < count; ++i) {
    out[i] = top[i].item_id;
  }
  return {.count = count, .total_matches = total};
}

const MobReward* RewardInfo::GetMob(const int32_t mob_id) const {
  return mob_index_.Lookup(mobs_, mob_id);
}

const ReactorReward* RewardInfo::GetReactor(const int32_t reactor_id) const {
  return reactor_index_.Lookup(reactors_, reactor_id);
}

int32_t EffectiveEntryProb(const RewardEntry& entry, const RewardRates& rates,
                           const wz::MobTemplate& mob) {
  int64_t bonus_r =
      int64_t{rates.drop_bonus_r} +
      (ItemUpApplies(rates.item_up, entry.item_id, mob) ? rates.item_up.rate
                                                        : 0);
  if (rates.field != nullptr) {
    bonus_r += rates.field->drop_rate;
    for (const ItemDropRateRange& range : rates.field->item_rates) {
      if (entry.item_id >= range.first && entry.item_id <= range.last) {
        bonus_r += range.rate;
      }
    }
  }
  return static_cast<int32_t>(std::min<int64_t>(
      constants::kRewardProbMax,
      AddPercent(int64_t{entry.prob} * rates.drop_rate, bonus_r)));
}

double EffectiveDropChancePercent(const RewardEntry& entry,
                                  const RewardRates& rates,
                                  const wz::MobTemplate& mob) {
  const int32_t prob = EffectiveEntryProb(entry, rates, mob);
  const double unit =
      static_cast<double>(std::max<uint8_t>(entry.group_size, 1));
  return static_cast<double>(prob) / unit /
         static_cast<double>(constants::kRewardProbMax) * util::kPercentDouble;
}

int32_t EffectiveMesoAmount(const int32_t base, const RewardRates& rates) {
  const int64_t amount =
      AddPercent(int64_t{base} * rates.meso_rate, rates.meso_bonus_r);
  return static_cast<int32_t>(std::clamp<int64_t>(amount, 1, kInt32Max));
}

const BoxReward* RewardInfo::GetBox(const int32_t box_item_id) const {
  const auto found = std::ranges::lower_bound(boxes_, box_item_id, {},
                                              &BoxReward::box_item_id);
  return found == boxes_.end() || found->box_item_id != box_item_id ? nullptr
                                                                    : &*found;
}

bool BoxEntryAllowsJob(const BoxRewardEntry& entry, const int32_t job) {
  if (!entry.jobs.empty() && !std::ranges::binary_search(entry.jobs, job)) {
    return false;
  }
  if (entry.job_category_bits == 0) {
    return true;
  }
  const int32_t category = job::GetJobCategory(job);
  return category >= 0 && category <= constants::kMaxBoxJobCategory &&
         (entry.job_category_bits & (1U << static_cast<uint32_t>(category))) !=
             0;
}

const BoxRewardEntry* RollBoxEntry(
    const std::span<const BoxRewardEntry* const> candidates, util::Rng& rng) {
  int64_t total_weight = 0;
  for (const BoxRewardEntry* entry : candidates) {
    total_weight += entry->weight;
  }
  if (total_weight <= 0) {
    return nullptr;
  }
  auto pick =
      static_cast<int64_t>(rng.Next() % static_cast<uint64_t>(total_weight));
  for (const BoxRewardEntry* entry : candidates) {
    if (pick < entry->weight) {
      return entry;
    }
    pick -= entry->weight;
  }
  return nullptr;
}

std::optional<MesoReward> GetMesoRule(const wz::MobTemplate& mob) {
  if ((mob.boss() != 0 && !constants::kBossUsesMesoRule) || mob.level() <= 0) {
    return std::nullopt;
  }
  const int32_t min = std::max(1, mob.level() * constants::kMesoPerLevelMin /
                                      constants::kMesoPerLevelDivisor);
  const int32_t max = std::max(min, mob.level() * constants::kMesoPerLevelMax /
                                        constants::kMesoPerLevelDivisor);
  return MesoReward{
      .min = min, .max = max, .prob = constants::kMesoDropProb, .piles = 1};
}

void Roll(const RewardInfo& info, const wz::MobTemplate& mob,
          const RewardRates& rates,
          const std::span<const uint16_t> active_quests, util::Rng& rng,
          RewardRollList& out) {
  out.size = 0;
  const MobReward* table = info.GetMob(mob.template_id());
  const std::optional<MesoReward> meso =
      table != nullptr && table->meso ? table->meso : GetMesoRule(mob);
  if (meso && meso->prob > 0) {
    for (int32_t pile = 0; pile < meso->piles; ++pile) {
      if (!rng.Roll(meso->prob, constants::kRewardProbMax)) {
        continue;
      }
      const int32_t amount =
          EffectiveMesoAmount(rng.NextInt(meso->min, meso->max), rates);
      out.rolls[out.size++] = RewardRoll{.item_id = 0,
                                         .count = 0,
                                         .meso = amount,
                                         .quest_id = 0,
                                         .period_minutes = 0};
    }
  }
  if (table != nullptr) {
    const std::span<const RewardEntry> entries = info.entries(*table);
    for (size_t index = 0; index < entries.size();) {
      const size_t unit = RewardUnitSize(entries, index);
      const size_t pick = unit == 1
                              ? index
                              : index + static_cast<size_t>(rng.NextInt(
                                            0, static_cast<int32_t>(unit - 1)));
      RollEntry(entries[pick], rates, mob, active_quests, rng, out);
      index += unit;
    }
  }
  if (rates.field != nullptr) {
    for (const RandomItemReward& reward : rates.field->random_items) {
      if (reward.items.empty() || (reward.boss_only && mob.boss() == 0)) {
        continue;
      }
      const size_t index = static_cast<size_t>(
          rng.NextInt(0, static_cast<int32_t>(reward.items.size() - 1)));
      RollEntry({.item_id = reward.items[index], .prob = reward.prob}, rates,
                mob, active_quests, rng, out);
    }
  }
  if (table != nullptr && !table->global) {
    return;
  }
  for (const GlobalReward& global : info.globals()) {
    if (mob.level() >= global.min_level && mob.level() <= global.max_level) {
      RollEntry(global.entry, rates, mob, active_quests, rng, out);
    }
  }
}

std::optional<RewardRoll> RollStealItem(const RewardInfo& info,
                                        const int32_t mob_id, util::Rng& rng) {
  const MobReward* table = info.GetMob(mob_id);
  if (table == nullptr) {
    return std::nullopt;
  }
  const auto stealable = [](const RewardEntry& entry) {
    return entry.item_id != 0 && entry.quest_id == 0 && entry.prob > 0 &&
           !item::IsMonsterCard(entry.item_id);
  };
  const auto steal_weight = [](const RewardEntry& entry) {
    return entry.group_size > 1
               ? std::max<int64_t>(1, entry.prob / entry.group_size)
               : int64_t{entry.prob};
  };
  int64_t total = 0;
  for (const RewardEntry& entry : info.entries(*table)) {
    if (stealable(entry)) {
      total += steal_weight(entry);
    }
  }
  if (total <= 0) {
    return std::nullopt;
  }
  auto pick = static_cast<int64_t>(rng.Next() % static_cast<uint64_t>(total));
  for (const RewardEntry& entry : info.entries(*table)) {
    if (!stealable(entry)) {
      continue;
    }
    const int64_t weight = steal_weight(entry);
    if (pick < weight) {
      return RewardRoll{.item_id = entry.item_id,
                        .count = rng.NextInt(entry.min, entry.max),
                        .meso = 0,
                        .quest_id = 0,
                        .period_minutes = entry.period_minutes};
    }
    pick -= weight;
  }
  return std::nullopt;
}

void RollReactor(const RewardInfo& info, const int32_t reactor_id,
                 const ReactorRollBoost& boost,
                 const std::span<const uint16_t> active_quests, util::Rng& rng,
                 RewardRollList& out) {
  const ReactorReward* table = info.GetReactor(reactor_id);
  if (table == nullptr) {
    return;
  }
  const int64_t factor = util::kPercent + std::max(boost.drop_rate_percent, 0);
  for (const RewardEntry& entry : info.entries(*table)) {
    if (out.size == out.rolls.size()) {
      return;
    }
    if (entry.quest_id != 0 &&
        !std::ranges::contains(active_quests, entry.quest_id)) {
      continue;
    }
    const int64_t prob =
        std::min<int64_t>(constants::kRewardProbMax,
                          int64_t{entry.prob} * factor / util::kPercent);
    if (rng.NextInt(0, constants::kRewardProbMax - 1) >= prob) {
      continue;
    }
    int32_t count = rng.NextInt(entry.min, entry.max);
    if (boost.extra_count > 0 &&
        rng.NextInt(0, util::kPercent32 - 1) < boost.extra_count_prob) {
      count += boost.extra_count;
    }
    if (const wz::ItemTemplate* item =
            wz::ItemInfo::Get().GetItem(entry.item_id)) {
      count = std::min(count, item::GetSlotMax(*item));
    }
    out.rolls[out.size++] = RewardRoll{.item_id = entry.item_id,
                                       .count = count,
                                       .meso = 0,
                                       .quest_id = entry.quest_id,
                                       .period_minutes = 0};
  }
}

namespace {

// No client code reads Malheur's or Final Judgment Draw's drop rate
int32_t GetJudgementDropR(const stat::TemporaryStats& temporary) {
  int32_t rate = 0;
  if (temporary.GetValue(Cts::kJudgement) ==
      std::to_underlying(constants::JudgementCard::kMalheur)) {
    rate +=
        temporary.GetExtra(Cts::kJudgement, constants::kJudgementValueExtra);
  }
  if (temporary.GetValue(Cts::kFinalJudgement) ==
      constants::kFinalJudgementActive) {
    rate += temporary.GetExtra(Cts::kFinalJudgement,
                               constants::kFinalJudgementDropExtra);
  }
  return rate;
}

}  // namespace

UserRewardBonus GetUserRewardBonus(const stat::TemporaryStats& temporary,
                                   const stat::PassiveSkillData& psd,
                                   const stat::SecondaryStat& secondary) {
  const int32_t drop_rate = temporary.GetValue(Cts::kDropRate);
  UserRewardBonus bonus{
      .potion_exp_r = std::max(0, temporary.GetValue(Cts::kExpBuffRate) -
                                      constants::kExpBuffRateWhole) +
                      temporary.GetValue(Cts::kPlusExpRate),
      .passive_exp_r = psd.exp_r,
      .buff_exp_r = temporary.GetValue(Cts::kIndieEXP) +
                    temporary.GetValue(Cts::kHolySymbol),
      .item_option_exp_r = secondary.inc_exp_r(),
      .meso_r = temporary.GetValue(Cts::kMesoUpByItem) + drop_rate +
                psd.meso_r + secondary.meso_up_by_item(),
      .drop_r = drop_rate + GetJudgementDropR(temporary) + psd.drop_r +
                secondary.item_up_by_item(),
      .item_up = {}};
  const int32_t item_up = temporary.GetValue(Cts::kItemUpByItem);
  if (item_up == 0) {
    return bonus;
  }
  bonus.item_up = {.rate = item_up, .type = ItemUpByItemType::kAll, .code = 0};
  // An item buff's reason is the item id negated
  const int32_t reason = temporary.GetReason(Cts::kItemUpByItem);
  const wz::ItemTemplate* source =
      reason < 0 && reason != std::numeric_limits<int32_t>::min()
          ? wz::ItemInfo::Get().GetItem(-reason)
          : nullptr;
  if (source == nullptr) {
    return bonus;
  }
  switch (static_cast<ItemUpByItemType>(source->spec_itemupbyitem())) {
    case ItemUpByItemType::kItemCode:
      bonus.item_up.type = ItemUpByItemType::kItemCode;
      bonus.item_up.code = source->spec_item_code();
      break;
    case ItemUpByItemType::kItemRange:
      bonus.item_up.type = ItemUpByItemType::kItemRange;
      bonus.item_up.code = source->spec_item_range();
      break;
    case ItemUpByItemType::kNotBoss:
      bonus.item_up.type = ItemUpByItemType::kNotBoss;
      break;
    case ItemUpByItemType::kNone:
    case ItemUpByItemType::kAll:
      break;
  }
  return bonus;
}

RewardRates MakeRewardRates(const int32_t drop_rate, const int32_t meso_rate,
                            const UserRewardBonus& bonus) {
  return {.drop_rate = drop_rate,
          .meso_rate = meso_rate,
          .drop_bonus_r = bonus.drop_r,
          .meso_bonus_r = bonus.meso_r,
          .item_up = bonus.item_up};
}

ExpBonus GetExpBonus(const int64_t base, const UserRewardBonus& bonus) {
  const int64_t clamped = std::clamp<int64_t>(base, 0, kInt32Max);
  const auto part = [clamped](const int32_t rate) {
    return util::ClampToInt32(rate > 0 ? clamped * rate / util::kPercent : 0);
  };
  return {.potion = part(bonus.potion_exp_r),
          .passive = part(bonus.passive_exp_r),
          .buff = part(bonus.buff_exp_r),
          .item_option = part(bonus.item_option_exp_r),
          .item = part(bonus.item_exp_r)};
}

// A fitted fallback fills gaps where no observed award is available
int32_t CalculateMobMaplePoints(const int32_t level, const int64_t max_hp,
                                const int32_t pd_rate) {
  if (level <= 0 || max_hp <= 0) {
    return 0;
  }
  constexpr int32_t kLevelKnee = 200;
  constexpr int32_t kMaxAward =
      (std::numeric_limits<int32_t>::max() / kMaplePointIncrement) *
      kMaplePointIncrement;
  constexpr double kHpCoefficient = 0.008259702969638854;
  constexpr double kHpExponent = 0.4;
  constexpr double kHpLevelExponent = 0.4049181358677424;
  constexpr double kHpCappedLevelExponent = 0.3950818641322576;
  constexpr double kDefenseCoefficient = 0.004125522400297932;
  constexpr double kDefenseExponent = 1.5;
  constexpr double kDefenseLevelExponent = 0.8469053912496529;
  constexpr double kDefenseCappedLevelExponent = -0.0469053912496529;
  const double mob_level = level;
  const double capped_level = std::min(level, kLevelKnee);
  const double defense = std::max(pd_rate, 0);
  const double hp_points = kHpCoefficient *
                           std::pow(static_cast<double>(max_hp), kHpExponent) *
                           std::pow(mob_level, kHpLevelExponent) *
                           std::pow(capped_level, kHpCappedLevelExponent);
  const double defense_points =
      kDefenseCoefficient * std::pow(defense, kDefenseExponent) *
      std::pow(mob_level, kDefenseLevelExponent) *
      std::pow(capped_level, kDefenseCappedLevelExponent);
  const double rounded =
      std::round((hp_points + defense_points) / kMaplePointIncrement) *
      kMaplePointIncrement;
  return static_cast<int32_t>(
      std::clamp(rounded, 0.0, static_cast<double>(kMaxAward)));
}

int32_t RollMobMaplePoints(const int32_t average, const int32_t spread_percent,
                           util::Rng& rng) {
  const int32_t half = average / kMaplePointIncrement;
  if (half <= 0 || spread_percent <= 0) {
    return average;
  }
  const auto spread = static_cast<int32_t>(
      std::min(int64_t{half} * spread_percent / util::kPercent,
               (kInt32Max / kMaplePointIncrement) - half));
  return rng.NextInt(half - spread, half + spread) * kMaplePointIncrement;
}

int64_t GetDamageExpShare(const int64_t mob_exp, const int64_t damage,
                          const int64_t max_hp) {
  if (mob_exp <= 0 || damage <= 0) {
    return 0;
  }
  const auto share = static_cast<int64_t>(
      static_cast<double>(mob_exp) * static_cast<double>(damage) /
      static_cast<double>(std::max<int64_t>(1, max_hp)));
  return std::clamp<int64_t>(share, 1, mob_exp);
}

namespace {

int64_t GetPartyBonusR(const size_t eligible) {
  if (eligible < 2) {
    return 0;
  }
  return constants::kPartyBonusBaseR + (constants::kPartyBonusPerMemberR *
                                        static_cast<int64_t>(eligible - 2));
}

void AddExpShare(const ExpSharer& sharer, const int64_t exp,
                 const int64_t bonus_r, const std::span<ExpShare> out,
                 size_t& count) {
  if (exp <= 0 || count == out.size()) {
    return;
  }
  out[count++] = {.character_id = sharer.character_id,
                  .exp = exp,
                  .party_bonus_exp = exp * bonus_r / util::kPercent};
}

bool IsExpEligible(const ExpSharer& sharer, const int32_t min_level) {
  return sharer.damage > 0 || sharer.level >= min_level;
}

// None when no member attacked or the party splits by damage alone
std::optional<int32_t> GetPartyShareMinLevel(
    const std::span<const ExpSharer> party, const int32_t mob_level) {
  int32_t lowest_attacker = std::numeric_limits<int32_t>::max();
  for (const ExpSharer& member : party) {
    if (member.damage > 0) {
      lowest_attacker = std::min(lowest_attacker, member.level);
    }
  }
  if (lowest_attacker == std::numeric_limits<int32_t>::max()) {
    return std::nullopt;
  }
  const int32_t min_level =
      std::min(mob_level, lowest_attacker) - constants::kPartyLeechLevelRange;
  int32_t low = std::numeric_limits<int32_t>::max();
  int32_t high = 0;
  for (const ExpSharer& member : party) {
    if (IsExpEligible(member, min_level)) {
      low = std::min(low, member.level);
      high = std::max(high, member.level);
    }
  }
  if (high - low > constants::kMaxPartyLevelGap) {
    return std::nullopt;
  }
  return min_level;
}

// The party is sorted by damage, so its first member is the top damager
void SplitPartyExp(const int64_t mob_exp, const int64_t max_hp,
                   const int32_t mob_level,
                   const std::span<const ExpSharer> party,
                   const std::span<ExpShare> out, size_t& count,
                   const int32_t party_exp_rate) {
  const std::optional<int32_t> min_level =
      GetPartyShareMinLevel(party, mob_level);
  if (!min_level) {
    for (const ExpSharer& member : party) {
      AddExpShare(member, GetDamageExpShare(mob_exp, member.damage, max_hp), 0,
                  out, count);
    }
    return;
  }
  int64_t party_damage = 0;
  int64_t total_level = 0;
  size_t eligible = 0;
  for (const ExpSharer& member : party) {
    party_damage += std::max<int64_t>(member.damage, 0);
    if (IsExpEligible(member, *min_level)) {
      total_level += std::max(member.level, 1);
      ++eligible;
    }
  }
  const int64_t split = GetDamageExpShare(mob_exp, party_damage, max_hp);
  const int64_t bonus_r =
      eligible >= 2 ? GetPartyBonusR(eligible) + party_exp_rate : 0;
  for (size_t index = 0; index < party.size(); ++index) {
    const ExpSharer& member = party[index];
    if (!IsExpEligible(member, *min_level)) {
      continue;
    }
    const int64_t top_weight =
        index == 0 ? constants::kPartyTopDamagerExpPercent * total_level : 0;
    const int64_t weight = top_weight + (constants::kPartyLevelExpPercent *
                                         std::max(member.level, 1));
    AddExpShare(member, split * weight / (util::kPercent * total_level),
                bonus_r, out, count);
  }
}

}  // namespace

size_t DistributeMobExp(const int64_t mob_exp, const int64_t max_hp,
                        const int32_t mob_level,
                        const std::span<const ExpSharer> sharers,
                        const std::span<ExpShare> out,
                        const int32_t party_exp_rate) {
  std::array<ExpSharer, constants::kMaxExpSharers> sorted{};
  const size_t size = std::min(sharers.size(), sorted.size());
  std::ranges::copy(sharers.first(size), sorted.begin());
  const std::span<ExpSharer> view = std::span(sorted).first(size);
  std::ranges::sort(view, [](const ExpSharer& a, const ExpSharer& b) {
    if (a.party_id != b.party_id) {
      return a.party_id < b.party_id;
    }
    if (a.damage != b.damage) {
      return a.damage > b.damage;
    }
    return a.character_id < b.character_id;
  });
  size_t count = 0;
  for (size_t begin = 0; begin < size;) {
    size_t end = begin + 1;
    while (view[begin].party_id != 0 && end < size &&
           view[end].party_id == view[begin].party_id) {
      ++end;
    }
    SplitPartyExp(mob_exp, max_hp, mob_level, view.subspan(begin, end - begin),
                  out, count, party_exp_rate);
    begin = end;
  }
  return count;
}

namespace {

int32_t ScaleMaplePoints(const int32_t average, const int64_t percent) {
  const int64_t scaled = std::clamp<int64_t>(
      int64_t{average} * percent / util::kPercent, 0, kInt32Max);
  return static_cast<int32_t>(scaled / kMaplePointIncrement *
                              kMaplePointIncrement);
}

}  // namespace

size_t DistributeMobMaplePoints(const int32_t average,
                                const std::span<const ExpSharer> sharers,
                                const MobMaplePointRule& rule,
                                util::Rng* const rng,
                                const std::span<MaplePointShare> out) {
  if (average <= 0 || out.empty()) {
    return 0;
  }
  const ExpSharer* earner = nullptr;
  for (const ExpSharer& sharer : sharers) {
    if (sharer.damage > 0 &&
        (earner == nullptr || sharer.damage > earner->damage)) {
      earner = &sharer;
    }
  }
  if (earner == nullptr) {
    return 0;
  }
  const auto roll = [&](const int32_t value) {
    return rng == nullptr
               ? value
               : RollMobMaplePoints(value, rule.spread_percent, *rng);
  };
  const int32_t member_average =
      ScaleMaplePoints(average, rule.party_share_percent);
  size_t count = 1;
  if (earner->party_id != 0 && member_average > 0) {
    for (const ExpSharer& sharer : sharers) {
      if (count == out.size()) {
        break;
      }
      if (sharer.party_id != earner->party_id ||
          sharer.character_id == earner->character_id) {
        continue;
      }
      const int32_t amount = roll(member_average);
      if (amount > 0) {
        out[count++] = {.character_id = sharer.character_id, .amount = amount};
      }
    }
  }
  const int64_t bonus_r = std::min(
      int64_t{rule.party_bonus_percent} * static_cast<int64_t>(count - 1),
      int64_t{rule.party_bonus_max_percent});
  out[0] = {
      .character_id = earner->character_id,
      .amount = roll(ScaleMaplePoints(average, util::kPercent + bonus_r))};
  return count;
}

std::string RewardLoadError::ToString() const {
  if (key.empty()) {
    return std::format("{}:{}: {}", path, line, message);
  }
  return std::format("{}:{}: {}: {}", path, line, key, message);
}

std::filesystem::path RewardRootFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_REWARD_DIR", "reward");
}

RewardLoadResult LoadRewardInfo(const std::filesystem::path& root) {
  RewardLoadResult result;
  std::error_code error;
  const std::filesystem::path mob_root = root / "mob";
  if (!std::filesystem::is_directory(mob_root, error)) {
    result.errors.push_back(
        {.path = Path(mob_root),
         .line = 0,
         .key = "",
         .message = "the mob reward folder does not exist"});
    return result;
  }
  std::vector<MobReward> mobs;
  std::vector<RewardEntry> entries;
  std::vector<GlobalReward> globals;
  LoadRewardFiles(mob_root, "mob", &MobReward::mob_id, result.errors, mobs,
                  entries, LoadMob);

  const std::filesystem::path global_file = root / "global.toml";
  if (std::filesystem::is_regular_file(global_file, error)) {
    FileLoader loader(Path(global_file), result.errors);
    toml::parse_result parsed = toml::parse_file(Path(global_file));
    if (!parsed) {
      loader.Error(parsed.error().source(), "", parsed.error().description());
    } else {
      loader.CheckKeys(parsed.table(), kGlobalFileKeys, "global.toml");
      if (const toml::array* tables =
              TableArray(loader, parsed.table(), "global")) {
        for (const toml::node& node : *tables) {
          LoadGlobal(loader, *node.as_table(), globals);
        }
      }
    }
  }

  std::vector<ReactorReward> reactors;
  const std::filesystem::path reactor_root = root / "reactor";
  if (std::filesystem::is_directory(reactor_root, error)) {
    LoadRewardFiles(reactor_root, "reactor", &ReactorReward::reactor_id,
                    result.errors, reactors, entries, LoadReactor);
  }

  std::vector<BoxReward> boxes;
  const std::filesystem::path box_root = root / kBoxTableKey;
  if (std::filesystem::is_directory(box_root, error)) {
    LoadBoxFiles(box_root, result.errors, boxes);
  }

  if (!result.errors.empty()) {
    return result;
  }
  result.info = std::make_shared<const RewardInfo>(
      std::move(mobs), std::move(entries), std::move(globals),
      std::move(reactors), std::move(boxes), &wz::StringInfo::Get());
  return result;
}

}  // namespace lonems::game::reward

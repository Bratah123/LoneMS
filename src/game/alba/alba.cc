#include "game/alba/alba.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "game/character/character_stat.h"
#include "game/constants/character/alba_constants.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/profession/profession_constants.h"
#include "game/item/item.h"
#include "net/packet.h"
#include "util/rng.h"
#include "util/time.h"
#include "util/toml_reader.h"
#include "wz/item_info.h"
#include "wz/string_info.h"

namespace lonems::game::alba {

namespace {

using AlbaReader = util::TomlReader<AlbaRewardLoadError>;

constexpr std::string_view kAlbaRewardFile = "reward/alba.toml";
constexpr int64_t kAlbaMaxItemId = 9'999'999;
constexpr int64_t kAlbaMaxCount = item::kMaxBundleNumber;
constexpr int64_t kAlbaMaxCountPerHour =
    kAlbaMaxCount / constants::kAlbaMaxHours;
constexpr int64_t kAlbaMaxWeight = 1'000'000;
constexpr int32_t kAlbaMinGatherTier = 1;
constexpr int32_t kAlbaMaxGatherTier = constants::profession::kExpertLevel;
constexpr size_t kAlbaMaxHoursSize =
    static_cast<size_t>(constants::kAlbaMaxHours);
constexpr size_t kAlbaGatherTierCount = static_cast<size_t>(kAlbaMaxGatherTier);
constexpr int32_t kAlbaMaxEquipReqLevel = character::kMaxLevel;

constexpr std::array<std::string_view, 9> kAlbaEquipFolders = {
    "Weapon", "Cap",   "Coat", "Longcoat", "Pants",
    "Shoes",  "Glove", "Cape", "Shield"};

constexpr std::array<std::string_view, 1> kAlbaRootKeys = {"activity"};
constexpr std::array<std::string_view, 5> kAlbaActivityKeys = {
    "id", "special_chance", "general", "special", "special_equip"};
constexpr std::array<std::string_view, 6> kAlbaGeneralKeys = {
    "hours", "min_profession_level", "max_profession_level", "item",
    "count", "count_per_hour"};
constexpr std::array<std::string_view, 4> kAlbaSpecialKeys = {
    "hours", "item", "count", "weight"};
constexpr std::array<std::string_view, 3> kAlbaSpecialEquipKeys = {
    "min_level", "max_level", "exclude"};

[[nodiscard]] bool IsAlbaGatherActivity(const uint8_t activity_id) {
  return activity_id == std::to_underlying(AlbaActivity::kGatherHerb) ||
         activity_id == std::to_underlying(AlbaActivity::kGatherMine);
}

[[nodiscard]] bool IsAlbaPoolEquip(const wz::ItemTemplate& item,
                                   const int32_t min_level,
                                   const int32_t max_level) {
  if (!std::ranges::contains(kAlbaEquipFolders, item.category())) {
    return false;
  }
  const int32_t item_id = item.item_id();
  const int32_t sub_type = item::ItemSubType(item_id);
  if (item::IsZeroWeaponItem(item_id) || item::IsNewSubWeapon(item_id) ||
      sub_type == constants::profession::kHerbToolCategory ||
      sub_type == constants::profession::kMineToolCategory) {
    return false;
  }
  return item.req_level() >= min_level && item.req_level() <= max_level &&
         item.cash() == 0 && item.quest() == 0 && item.only_() == 0 &&
         !wz::StringInfo::Get().GetItemName(item_id).empty();
}

void ReadAlbaSpecialChance(AlbaReader& reader, const toml::table& table,
                           std::array<int32_t, kAlbaMaxHoursSize>& out) {
  const toml::node* node = table.get("special_chance");
  if (node == nullptr) {
    reader.Error(table, "special_chance", "special_chance is required");
    return;
  }
  const toml::array* list = node->as_array();
  if (list == nullptr || list->size() != out.size()) {
    reader.Error(*node, "special_chance",
                 std::format("must be an array of {} integers", out.size()));
    return;
  }
  for (size_t i = 0; i < out.size(); ++i) {
    const toml::node* element = list->get(i);
    const std::optional<int64_t> value =
        element != nullptr ? element->value_exact<int64_t>() : std::nullopt;
    if (!value || *value < 0 || *value > constants::kAlbaSpecialChanceDenom) {
      reader.Error(element != nullptr ? *element : *node, "special_chance",
                   std::format("entry {} must be in 0..{}", i + 1,
                               constants::kAlbaSpecialChanceDenom));
      continue;
    }
    out[i] = static_cast<int32_t>(*value);
  }
}

void ReadAlbaGeneralRewards(AlbaReader& reader, const toml::table& table,
                            const uint8_t activity_id,
                            std::vector<AlbaGeneralReward>& out) {
  const toml::node* node = table.get("general");
  if (node == nullptr) {
    reader.Error(table, "general", "general is required");
    return;
  }
  const toml::array* rows = node->as_array();
  if (rows == nullptr || rows->empty()) {
    reader.Error(*node, "general", "must be a non-empty array of tables");
    return;
  }
  const bool gather = IsAlbaGatherActivity(activity_id);
  std::array<bool, kAlbaMaxHoursSize> hours_seen{};
  std::array<bool, kAlbaGatherTierCount> tiers_seen{};
  for (const toml::node& entry_node : *rows) {
    const toml::table* row = entry_node.as_table();
    if (row == nullptr) {
      reader.Error(entry_node, "general", "each entry must be a table");
      continue;
    }
    reader.CheckKeys(*row, kAlbaGeneralKeys, "[[activity.general]]");
    const size_t errors_before = reader.error_count();
    const std::optional<int64_t> item_id =
        reader.RequiredInt(*row, "item", 1, kAlbaMaxItemId);
    const std::optional<int32_t> count =
        reader.Int<int32_t>(*row, "count", 1, kAlbaMaxCount);
    const std::optional<int32_t> count_per_hour =
        reader.Int<int32_t>(*row, "count_per_hour", 1, kAlbaMaxCountPerHour);
    const std::optional<int32_t> hours =
        reader.Int<int32_t>(*row, "hours", 1, constants::kAlbaMaxHours);
    const std::optional<int32_t> min_prof = reader.Int<int32_t>(
        *row, "min_profession_level", kAlbaMinGatherTier, kAlbaMaxGatherTier);
    const std::optional<int32_t> max_prof = reader.Int<int32_t>(
        *row, "max_profession_level", kAlbaMinGatherTier, kAlbaMaxGatherTier);
    if (count.has_value() == count_per_hour.has_value()) {
      reader.Error(*row, "count", "set exactly one of count or count_per_hour");
    }
    if (item_id && wz::ItemInfo::Get().GetItem(
                       static_cast<int32_t>(*item_id)) == nullptr) {
      reader.Error(*row, "item",
                   std::format("item {} does not exist in WZ", *item_id));
    }
    if (gather) {
      if (hours) {
        reader.Error(*row, "hours",
                     "gather activities use profession levels, not hours");
      }
      if (!min_prof || !max_prof) {
        reader.Error(*row, "min_profession_level",
                     "min_profession_level and max_profession_level are "
                     "required");
      } else if (*min_prof > *max_prof) {
        reader.Error(*row, "max_profession_level",
                     "must be >= min_profession_level");
      } else {
        for (int32_t tier = *min_prof; tier <= *max_prof; ++tier) {
          if (tiers_seen[static_cast<size_t>(tier - 1)]) {
            reader.Error(
                *row, "min_profession_level",
                std::format("profession level {} is covered twice", tier));
            break;
          }
          tiers_seen[static_cast<size_t>(tier - 1)] = true;
        }
      }
    } else {
      if (min_prof || max_prof) {
        reader.Error(*row, "min_profession_level",
                     "only gather activities use profession levels");
      }
      if (!hours) {
        reader.Error(*row, "hours", "hours is required");
      } else if (hours_seen[static_cast<size_t>(*hours - 1)]) {
        reader.Error(*row, "hours",
                     std::format("hours {} is listed twice", *hours));
      } else {
        hours_seen[static_cast<size_t>(*hours - 1)] = true;
      }
    }
    if (reader.error_count() != errors_before || !item_id) {
      continue;
    }
    out.push_back(
        AlbaGeneralReward{.hours = hours.value_or(0),
                          .min_profession_level = min_prof.value_or(0),
                          .max_profession_level = max_prof.value_or(0),
                          .item_id = static_cast<int32_t>(*item_id),
                          .count = count.value_or(0),
                          .count_per_hour = count_per_hour.value_or(0)});
  }
  if (gather) {
    for (int32_t tier = kAlbaMinGatherTier; tier <= kAlbaMaxGatherTier;
         ++tier) {
      if (!tiers_seen[static_cast<size_t>(tier - 1)]) {
        reader.Error(*node, "general",
                     std::format("activity {} is missing profession level {}",
                                 activity_id, tier));
      }
    }
  } else {
    for (int32_t hour = 1; hour <= constants::kAlbaMaxHours; ++hour) {
      if (!hours_seen[static_cast<size_t>(hour - 1)]) {
        reader.Error(
            *node, "general",
            std::format("activity {} is missing hours {}", activity_id, hour));
      }
    }
  }
}

void ReadAlbaSpecialRewards(AlbaReader& reader, const toml::table& table,
                            std::vector<AlbaSpecialReward>& out) {
  const toml::node* node = table.get("special");
  if (node == nullptr) {
    return;
  }
  const toml::array* rows = node->as_array();
  if (rows == nullptr) {
    reader.Error(*node, "special", "must be an array of tables");
    return;
  }
  if (rows->size() > constants::kAlbaMaxSpecialEntries) {
    reader.Error(*node, "special",
                 std::format("at most {} entries are allowed",
                             constants::kAlbaMaxSpecialEntries));
    return;
  }
  for (const toml::node& entry_node : *rows) {
    const toml::table* row = entry_node.as_table();
    if (row == nullptr) {
      reader.Error(entry_node, "special", "each entry must be a table");
      continue;
    }
    reader.CheckKeys(*row, kAlbaSpecialKeys, "[[activity.special]]");
    const size_t errors_before = reader.error_count();
    const std::optional<int64_t> item_id =
        reader.RequiredInt(*row, "item", 1, kAlbaMaxItemId);
    const std::optional<int32_t> hours =
        reader.Int<int32_t>(*row, "hours", 1, constants::kAlbaMaxHours);
    const std::optional<int32_t> count =
        reader.Int<int32_t>(*row, "count", 1, kAlbaMaxCount);
    const std::optional<int32_t> weight =
        reader.Int<int32_t>(*row, "weight", 1, kAlbaMaxWeight);
    if (item_id && wz::ItemInfo::Get().GetItem(
                       static_cast<int32_t>(*item_id)) == nullptr) {
      reader.Error(*row, "item",
                   std::format("item {} does not exist in WZ", *item_id));
    }
    if (reader.error_count() != errors_before || !item_id) {
      continue;
    }
    out.push_back(AlbaSpecialReward{.hours = hours.value_or(0),
                                    .item_id = static_cast<int32_t>(*item_id),
                                    .count = count.value_or(1),
                                    .weight = weight.value_or(1)});
  }
}

void ReadAlbaSpecialEquips(AlbaReader& reader, const toml::table& table,
                           std::vector<int32_t>& out) {
  const toml::node* node = table.get("special_equip");
  if (node == nullptr) {
    return;
  }
  const toml::table* spec = node->as_table();
  if (spec == nullptr) {
    reader.Error(*node, "special_equip", "must be a table");
    return;
  }
  reader.CheckKeys(*spec, kAlbaSpecialEquipKeys, "[activity.special_equip]");
  const size_t errors_before = reader.error_count();
  const std::optional<int64_t> min_level =
      reader.RequiredInt(*spec, "min_level", 1, kAlbaMaxEquipReqLevel);
  const std::optional<int64_t> max_level =
      reader.RequiredInt(*spec, "max_level", 1, kAlbaMaxEquipReqLevel);
  if (min_level && max_level && *min_level > *max_level) {
    reader.Error(*spec, "max_level", "must be >= min_level");
  }
  std::vector<int32_t> excluded;
  if (const toml::node* exclude_node = spec->get("exclude")) {
    const toml::array* list = exclude_node->as_array();
    if (list == nullptr) {
      reader.Error(*exclude_node, "exclude", "must be an array of item ids");
    } else {
      excluded.reserve(list->size());
      for (const toml::node& item_node : *list) {
        const std::optional<int64_t> id = item_node.value_exact<int64_t>();
        if (!id || *id < 1 || *id > kAlbaMaxItemId) {
          reader.Error(item_node, "exclude", "must be a valid item id");
          continue;
        }
        const auto item_id = static_cast<int32_t>(*id);
        if (wz::ItemInfo::Get().GetItem(item_id) == nullptr) {
          reader.Error(item_node, "exclude",
                       std::format("item {} does not exist in WZ", item_id));
          continue;
        }
        excluded.push_back(item_id);
      }
      std::ranges::sort(excluded);
    }
  }
  if (reader.error_count() != errors_before || !min_level || !max_level) {
    return;
  }
  for (const wz::ItemTemplate& item : wz::ItemInfo::Get().items()) {
    if (!IsAlbaPoolEquip(item, static_cast<int32_t>(*min_level),
                         static_cast<int32_t>(*max_level))) {
      continue;
    }
    if (std::ranges::binary_search(excluded, item.item_id())) {
      continue;
    }
    out.push_back(item.item_id());
  }
  out.shrink_to_fit();
  if (out.empty()) {
    reader.Error(*spec, "special_equip", "matched no eligible equipment in WZ");
  }
}

void ValidateAlbaSpecialCoverage(AlbaReader& reader, const toml::table& table,
                                 const AlbaActivityRewards& activity) {
  if (!activity.special.empty() && !activity.special_equips.empty()) {
    reader.Error(table, "special_equip",
                 "cannot combine special and special_equip");
    return;
  }
  for (int32_t hour = 1; hour <= constants::kAlbaMaxHours; ++hour) {
    if (activity.special_chance[static_cast<size_t>(hour - 1)] <= 0) {
      continue;
    }
    if (!activity.special_equips.empty()) {
      continue;
    }
    int64_t total_weight = 0;
    for (const AlbaSpecialReward& entry : activity.special) {
      if (entry.hours == 0 || entry.hours == hour) {
        total_weight += entry.weight;
      }
    }
    if (total_weight <= 0) {
      reader.Error(table, "special",
                   std::format("activity {} hour {} has special_chance > 0 "
                               "but no special reward",
                               activity.activity_id, hour));
    }
  }
}

}  // namespace

std::string_view AlbaActivityName(const uint8_t activity_id) {
  switch (static_cast<AlbaActivity>(activity_id)) {
    case AlbaActivity::kRelax:
      return "Rest";
    case AlbaActivity::kGatherHerb:
      return "Herbalism";
    case AlbaActivity::kGatherMine:
      return "Mining";
    case AlbaActivity::kConsumeShop:
      return "General Store";
    case AlbaActivity::kEquipShop:
      return "Weapon & Armor Store";
    case AlbaActivity::kNone:
      break;
  }
  return "none";
}

std::string_view AlbaPhaseName(const AlbaPhase phase) {
  switch (phase) {
    case AlbaPhase::kIdle:
      return "idle";
    case AlbaPhase::kWorking:
      return "working";
    case AlbaPhase::kCompleted:
      return "completed";
  }
  return "idle";
}

std::string_view AlbaClaimResultName(const AlbaClaimResult result) {
  switch (result) {
    case AlbaClaimResult::kClaimed:
      return "claimed";
    case AlbaClaimResult::kNone:
      return "none";
    case AlbaClaimResult::kFull:
      return "full";
  }
  return "none";
}

// GW_CharacterStat::Decode 0x6C50D0 and CLogin::OnAlbaResult 0x9DD095
void AlbaState::Encode(net::OutPacket& packet) const {
  packet.Encode1(activity_id);
  const auto start = static_cast<uint64_t>(util::ToFileTime(start_time));
  packet.Encode4(static_cast<uint32_t>(start >> 32U));
  packet.Encode4(static_cast<uint32_t>(start));
  packet.Encode4(static_cast<uint32_t>(duration));
  packet.Encode1(special_reward ? 1 : 0);
}

void AlbaState::Decode(net::InPacket& packet) {
  activity_id = packet.Decode1();
  const uint64_t high = packet.Decode4();
  const uint64_t low = packet.Decode4();
  start_time = util::FromFileTime(static_cast<int64_t>((high << 32U) | low));
  duration = static_cast<int32_t>(packet.Decode4());
  special_reward = packet.Decode1() != 0;
}

AlbaRewardTable::AlbaRewardTable(
    std::array<AlbaActivityRewards, constants::kAlbaActivityCount> activities)
    : activities_(std::move(activities)), loaded_(true) {}

const AlbaActivityRewards* AlbaRewardTable::GetActivity(
    const uint8_t activity_id) const {
  if (!loaded_ || !IsValidAlbaActivity(activity_id)) {
    return nullptr;
  }
  return &activities_[static_cast<size_t>(activity_id - 1)];
}

int32_t AlbaRewardTable::SpecialChance(const uint8_t activity_id,
                                       const int32_t hours) const {
  const AlbaActivityRewards* activity = GetActivity(activity_id);
  if (activity == nullptr || hours < 1 || hours > constants::kAlbaMaxHours) {
    return 0;
  }
  return activity->special_chance[static_cast<size_t>(hours - 1)];
}

size_t AlbaRewardTable::special_equip_count() const {
  size_t total = 0;
  for (const AlbaActivityRewards& activity : activities_) {
    total += activity.special_equips.size();
  }
  return total;
}

bool RollAlbaSpecialReward(const AlbaRewardTable& table,
                           const uint8_t activity_id, const int32_t hours,
                           const int32_t special_roll) {
  return special_roll >= 0 &&
         special_roll < table.SpecialChance(activity_id, hours);
}

util::Rng MakeAlbaRewardRng(const uint32_t character_id,
                            const AlbaState& state) {
  util::Rng id_mix(static_cast<uint64_t>(character_id));
  util::Rng time_mix(static_cast<uint64_t>(state.start_time));
  util::Rng duration_mix(static_cast<uint64_t>(state.duration));
  return util::Rng(id_mix.Next() ^ time_mix.Next() ^ duration_mix.Next());
}

AlbaRewardRoll RollAlbaReward(const AlbaRewardTable& table,
                              const AlbaState& state,
                              const int32_t herbalism_level,
                              const int32_t mining_level, util::Rng& rng) {
  AlbaRewardRoll roll;
  if (GetAlbaPhase(state) != AlbaPhase::kCompleted) {
    return roll;
  }
  const AlbaActivityRewards* activity = table.GetActivity(state.activity_id);
  if (activity == nullptr) {
    return roll;
  }
  const int32_t hours = std::clamp(state.duration, 1, constants::kAlbaMaxHours);
  int32_t gather_tier = 0;
  if (state.activity_id == std::to_underlying(AlbaActivity::kGatherHerb)) {
    gather_tier =
        std::clamp(herbalism_level, kAlbaMinGatherTier, kAlbaMaxGatherTier);
  } else if (state.activity_id ==
             std::to_underlying(AlbaActivity::kGatherMine)) {
    gather_tier =
        std::clamp(mining_level, kAlbaMinGatherTier, kAlbaMaxGatherTier);
  }
  for (const AlbaGeneralReward& entry : activity->general) {
    const bool matches = gather_tier > 0
                             ? (gather_tier >= entry.min_profession_level &&
                                gather_tier <= entry.max_profession_level)
                             : (entry.hours == hours);
    if (!matches) {
      continue;
    }
    const int32_t count =
        entry.count_per_hour > 0 ? entry.count_per_hour * hours : entry.count;
    if (count > 0) {
      roll.items[roll.size++] = {.item_id = entry.item_id, .count = count};
    }
    break;
  }
  if (!state.special_reward || roll.size >= roll.items.size()) {
    return roll;
  }
  if (!activity->special_equips.empty()) {
    const auto index =
        static_cast<size_t>(rng.Next() % activity->special_equips.size());
    roll.items[roll.size++] = {.item_id = activity->special_equips[index],
                               .count = 1};
    return roll;
  }
  int64_t total_weight = 0;
  for (const AlbaSpecialReward& entry : activity->special) {
    if (entry.hours == 0 || entry.hours == hours) {
      total_weight += entry.weight;
    }
  }
  if (total_weight <= 0) {
    return roll;
  }
  auto pick =
      static_cast<int64_t>(rng.Next() % static_cast<uint64_t>(total_weight));
  for (const AlbaSpecialReward& entry : activity->special) {
    if (entry.hours != 0 && entry.hours != hours) {
      continue;
    }
    if (pick < entry.weight) {
      roll.items[roll.size++] = {.item_id = entry.item_id,
                                 .count = entry.count};
      break;
    }
    pick -= entry.weight;
  }
  return roll;
}

std::filesystem::path AlbaRewardPathFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_ALBA_REWARD_FILE",
                                       kAlbaRewardFile);
}

AlbaRewardLoadResult LoadAlbaRewardTable(const std::filesystem::path& path) {
  AlbaRewardLoadResult result;
  const std::string where = path.generic_string();
  AlbaReader reader(where, result.errors, result.warnings);
  std::error_code fs_error;
  if (!std::filesystem::is_regular_file(path, fs_error)) {
    reader.Error(0, "", "the alba reward file does not exist");
    return result;
  }
  const toml::parse_result parsed = toml::parse_file(where);
  if (!parsed) {
    reader.Error(parsed.error().source(), "", parsed.error().description());
    return result;
  }
  const toml::table& root = parsed.table();
  reader.CheckKeys(root, kAlbaRootKeys, "the file");
  const toml::node* activities_node = root.get("activity");
  if (activities_node == nullptr) {
    reader.Error(root, "activity", "activity is required");
    return result;
  }
  const toml::array* rows = activities_node->as_array();
  if (rows == nullptr) {
    reader.Error(*activities_node, "activity", "must be [[activity]] tables");
    return result;
  }
  std::array<AlbaActivityRewards, constants::kAlbaActivityCount> activities{};
  std::array<bool, constants::kAlbaActivityCount> seen{};
  for (const toml::node& node : *rows) {
    const toml::table* table = node.as_table();
    if (table == nullptr) {
      reader.Error(node, "activity", "each entry must be a table");
      continue;
    }
    reader.CheckKeys(*table, kAlbaActivityKeys, "[[activity]]");
    const std::optional<int64_t> id = reader.RequiredInt(
        *table, "id", 1, static_cast<int64_t>(constants::kAlbaActivityCount));
    if (!id) {
      continue;
    }
    const auto activity_id = static_cast<uint8_t>(*id);
    const size_t index = static_cast<size_t>(activity_id - 1);
    if (seen[index]) {
      reader.Error(*table, "id",
                   std::format("activity {} is listed twice", activity_id));
      continue;
    }
    seen[index] = true;
    AlbaActivityRewards& activity = activities[index];
    activity.activity_id = activity_id;
    ReadAlbaSpecialChance(reader, *table, activity.special_chance);
    ReadAlbaGeneralRewards(reader, *table, activity_id, activity.general);
    ReadAlbaSpecialRewards(reader, *table, activity.special);
    ReadAlbaSpecialEquips(reader, *table, activity.special_equips);
    ValidateAlbaSpecialCoverage(reader, *table, activity);
  }
  for (size_t i = 0; i < seen.size(); ++i) {
    if (!seen[i]) {
      reader.Error(root, "activity",
                   std::format("activity {} is missing", i + 1));
    }
  }
  if (result.errors.empty()) {
    result.info =
        std::make_shared<const AlbaRewardTable>(std::move(activities));
  }
  return result;
}

}  // namespace lonems::game::alba

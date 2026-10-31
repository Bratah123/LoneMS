#include "game/reward/reward.h"

#include <algorithm>
#include <array>
#include <charconv>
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
#include <utility>
#include <vector>

#include "game/constants/reward_constants.h"
#include "game/item/item.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/familiar_info.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/quest_info.h"
#include "wz/wz_package.h"

namespace lonems::game::reward {

namespace {

constexpr int64_t kInt32Max = std::numeric_limits<int32_t>::max();
constexpr int64_t kUint16Max = std::numeric_limits<uint16_t>::max();
// Mob.wz info/level never passes the client's character level cap
constexpr int64_t kMaxMobLevel = 300;
constexpr int64_t kPercent = 100;

using Cts = stat::CharacterTemporaryStat;

bool RollProb(const int64_t prob, util::Rng& rng) {
  return rng.NextInt(0, constants::kRewardProbMax - 1) < prob;
}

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
  const int64_t factor = std::clamp<int64_t>(kPercent + percent, 0, kInt32Max);
  return std::clamp<int64_t>(base, 0, kInt32Max) * factor / kPercent;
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
  const int64_t bonus_r =
      int64_t{rates.drop_bonus_r} +
      (ItemUpApplies(rates.item_up, entry.item_id, mob) ? rates.item_up.rate
                                                        : 0);
  const int64_t prob = std::min<int64_t>(
      constants::kRewardProbMax,
      AddPercent(int64_t{entry.prob} * rates.drop_rate, bonus_r));
  if (!RollProb(prob, rng)) {
    return;
  }
  out.rolls[out.size++] = RewardRoll{.item_id = entry.item_id,
                                     .count = rng.NextInt(entry.min, entry.max),
                                     .meso = 0,
                                     .quest_id = entry.quest_id,
                                     .period_minutes = entry.period_minutes};
}

std::string Path(const std::filesystem::path& path) {
  return path.generic_string();
}

class FileLoader {
 public:
  FileLoader(std::string path, std::vector<RewardLoadError>& errors)
      : path_(std::move(path)), errors_(errors) {}

  void Error(const toml::source_region& source, const std::string_view key,
             std::string message) {
    errors_.push_back({.path = path_,
                       .line = static_cast<int32_t>(source.begin.line),
                       .key = std::string(key),
                       .message = std::move(message)});
  }
  void Error(const toml::node& node, const std::string_view key,
             std::string message) {
    Error(node.source(), key, std::move(message));
  }

  [[nodiscard]] const std::string& path() const { return path_; }

  void CheckKeys(const toml::table& table,
                 const std::span<const std::string_view> allowed,
                 const std::string_view where) {
    for (auto&& [key, node] : table) {
      if (!std::ranges::contains(allowed, key.str())) {
        std::string valid;
        for (const std::string_view name : allowed) {
          valid += valid.empty() ? "" : ", ";
          valid += name;
        }
        Error(node, key.str(),
              std::format("unknown key in {} (valid: {})", where, valid));
      }
    }
  }

  std::optional<int64_t> Int(const toml::table& table,
                             const std::string_view key, const int64_t min,
                             const int64_t max, const bool required) {
    const toml::node* node = table.get(key);
    if (node == nullptr) {
      if (required) {
        Error(table, key, std::format("{} is required", key));
      }
      return std::nullopt;
    }
    const std::optional<int64_t> value = node->value_exact<int64_t>();
    if (!value) {
      Error(*node, key, "must be an integer");
      return std::nullopt;
    }
    if (*value < min || *value > max) {
      Error(*node, key,
            std::format("{} is out of range {}..{}", *value, min, max));
      return std::nullopt;
    }
    return value;
  }

 private:
  std::string path_;
  std::vector<RewardLoadError>& errors_;
};

constexpr std::array<std::string_view, 3> kMobKeys = {"id", "meso", "entries"};
constexpr std::array<std::string_view, 3> kMesoKeys = {"min", "max", "prob"};
constexpr std::array<std::string_view, 6> kEntryKeys = {
    "item", "min", "max", "prob", "quest", "period"};
constexpr std::array<std::string_view, 8> kGlobalKeys = {
    "item", "min_level", "max_level", "min", "max", "prob", "quest", "period"};
constexpr std::array<std::string_view, 1> kMobFileKeys = {"mob"};
constexpr std::array<std::string_view, 1> kGlobalFileKeys = {"global"};

std::optional<RewardEntry> LoadEntry(FileLoader& loader,
                                     const toml::table& row) {
  const std::optional<int64_t> item_id =
      loader.Int(row, "item", 1, kInt32Max, true);
  const std::optional<int64_t> min = loader.Int(row, "min", 1, kInt32Max, true);
  const std::optional<int64_t> max = loader.Int(row, "max", 1, kInt32Max, true);
  const std::optional<int64_t> prob =
      loader.Int(row, "prob", 1, constants::kRewardProbMax, true);
  const std::optional<int64_t> quest =
      loader.Int(row, "quest", 1, kUint16Max, false);
  const std::optional<int64_t> period =
      loader.Int(row, "period", 1, kInt32Max, false);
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
    loader.Error(node, "meso", "must be a table { min, max, prob }");
    return std::nullopt;
  }
  loader.CheckKeys(*table, kMesoKeys, "meso");
  const std::optional<int64_t> min =
      loader.Int(*table, "min", 1, kInt32Max, true);
  const std::optional<int64_t> max =
      loader.Int(*table, "max", 1, kInt32Max, true);
  const std::optional<int64_t> prob =
      loader.Int(*table, "prob", 0, constants::kRewardProbMax, true);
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
                    .prob = static_cast<int32_t>(*prob)};
}

void LoadMob(FileLoader& loader, const toml::table& table,
             std::vector<MobReward>& mobs, std::vector<RewardEntry>& entries,
             std::vector<int32_t>& lines) {
  loader.CheckKeys(table, kMobKeys, "[[mob]]");
  const std::optional<int64_t> id = loader.Int(table, "id", 1, kInt32Max, true);
  if (!id) {
    return;
  }
  if (wz::MobInfo::Get().GetMobTemplate(static_cast<int32_t>(*id)) == nullptr) {
    loader.Error(table, "id", std::format("mob {} is not in Mob.wz", *id));
    return;
  }
  MobReward mob{.mob_id = static_cast<int32_t>(*id),
                .meso = std::nullopt,
                .first_entry = static_cast<uint32_t>(entries.size()),
                .entry_count = 0};
  if (const toml::node* meso = table.get("meso")) {
    mob.meso = LoadMeso(loader, *meso);
  }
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
        if (std::optional<RewardEntry> loaded = LoadEntry(loader, *entry)) {
          entries.push_back(*loaded);
        }
      }
    }
  }
  mob.entry_count = static_cast<uint32_t>(entries.size() - mob.first_entry);
  if (mob.entry_count + 1 > constants::kMaxRewardsPerKill) {
    loader.Error(
        table, "entries",
        std::format("mob {} has {} entries, at most {} can drop", *id,
                    mob.entry_count, constants::kMaxRewardsPerKill - 1));
  }
  mobs.push_back(mob);
  lines.push_back(static_cast<int32_t>(table.source().begin.line));
}

void LoadGlobal(FileLoader& loader, const toml::table& table,
                std::vector<GlobalReward>& globals) {
  loader.CheckKeys(table, kGlobalKeys, "[[global]]");
  const std::optional<int64_t> min_level =
      loader.Int(table, "min_level", 1, kMaxMobLevel, true);
  const std::optional<int64_t> max_level =
      loader.Int(table, "max_level", 1, kMaxMobLevel, true);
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

// String.wz MonsterBook.img/<mob>/reward lists the items the book shows
void CompareWithMonsterBook(const RewardInfo& info,
                            std::vector<std::string>& warnings) {
  const wz::WzPackage* strings = wz::GameData::Get().package("String.wz");
  if (strings == nullptr || info.mobs().empty()) {
    return;
  }
  const wz::WzProperty book = strings->root()["MonsterBook.img"];
  struct MatchedBookMob {
    int32_t mob_id = 0;
    const MobReward* mob = nullptr;
    wz::WzProperty node;
  };
  std::vector<MatchedBookMob> matched;
  for (const wz::WzProperty mob_node : book) {
    const std::string_view text = mob_node.name();
    if (text.empty() || text.front() < '1' || text.front() > '9') {
      continue;
    }
    int32_t mob_id = 0;
    const auto [end, parse_err] =
        std::from_chars(text.data(), text.data() + text.size(), mob_id);
    if (parse_err != std::errc{} || end != text.data() + text.size()) {
      continue;
    }
    if (const MobReward* mob = info.GetMob(mob_id); mob != nullptr) {
      matched.push_back({.mob_id = mob_id, .mob = mob, .node = mob_node});
    }
  }
  std::ranges::stable_sort(matched, {}, &MatchedBookMob::mob_id);

  const wz::ItemInfo& item_info = wz::ItemInfo::Get();
  const wz::FamiliarInfo& familiar_info = wz::FamiliarInfo::Get();
  std::vector<int32_t> book_items;
  std::vector<int32_t> missing;
  std::vector<int32_t> extra;
  int32_t prev_mob_id = -1;
  for (const MatchedBookMob& match : matched) {
    if (match.mob_id == prev_mob_id) {
      continue;
    }
    prev_mob_id = match.mob_id;
    const wz::WzProperty rewards = match.node["reward"];
    if (!rewards.valid()) {
      continue;
    }
    const std::span<const RewardEntry> mob_entries = info.entries(*match.mob);
    book_items.clear();
    missing.clear();
    for (const wz::WzProperty reward : rewards) {
      const int32_t item_id = reward.GetInt();
      book_items.push_back(item_id);
      if (item_info.GetItem(item_id) == nullptr) {
        continue;
      }
      if (!std::ranges::contains(mob_entries, item_id, &RewardEntry::item_id)) {
        missing.push_back(item_id);
      }
    }
    extra.clear();
    for (const RewardEntry& entry : mob_entries) {
      const bool listed = std::ranges::contains(book_items, entry.item_id);
      // MonsterBook.img lists no familiar card and almost no monster card
      if (!listed && !item::IsMonsterCard(entry.item_id) &&
          familiar_info.GetFamiliarByCard(entry.item_id) == nullptr) {
        extra.push_back(entry.item_id);
      }
    }
    if (!missing.empty() || !extra.empty()) {
      warnings.push_back(std::format(
          "mob {} differs from MonsterBook.img: book only {}, table only {}",
          match.mob_id, missing, extra));
    }
  }
}

}  // namespace

RewardInfo::RewardInfo(std::vector<MobReward> mobs,
                       std::vector<RewardEntry> entries,
                       std::vector<GlobalReward> globals)
    : mobs_(std::move(mobs)),
      entries_(std::move(entries)),
      globals_(std::move(globals)) {
  std::ranges::sort(mobs_, {}, &MobReward::mob_id);
  mobs_.shrink_to_fit();
  entries_.shrink_to_fit();
  globals_.shrink_to_fit();
}

const MobReward* RewardInfo::GetMob(const int32_t mob_id) const {
  const auto found =
      std::ranges::lower_bound(mobs_, mob_id, {}, &MobReward::mob_id);
  return found == mobs_.end() || found->mob_id != mob_id ? nullptr : &*found;
}

std::optional<MesoReward> GetMesoRule(const wz::MobTemplate& mob) {
  if ((mob.boss() != 0 && !constants::kBossUsesMesoRule) || mob.level() <= 0) {
    return std::nullopt;
  }
  const int32_t min = std::max(1, mob.level() * constants::kMesoPerLevelMin /
                                      constants::kMesoPerLevelDivisor);
  const int32_t max = std::max(min, mob.level() * constants::kMesoPerLevelMax /
                                        constants::kMesoPerLevelDivisor);
  return MesoReward{.min = min, .max = max, .prob = constants::kMesoDropProb};
}

void Roll(const RewardInfo& info, const wz::MobTemplate& mob,
          const RewardRates& rates,
          const std::span<const uint16_t> active_quests, util::Rng& rng,
          RewardRollList& out) {
  out.size = 0;
  const MobReward* table = info.GetMob(mob.template_id());
  const std::optional<MesoReward> meso =
      table != nullptr && table->meso ? table->meso : GetMesoRule(mob);
  if (meso && meso->prob > 0 && RollProb(meso->prob, rng)) {
    const int64_t amount =
        AddPercent(int64_t{rng.NextInt(meso->min, meso->max)} * rates.meso_rate,
                   rates.meso_bonus_r);
    out.rolls[out.size++] = RewardRoll{
        .item_id = 0,
        .count = 0,
        .meso = static_cast<int32_t>(std::clamp<int64_t>(amount, 1, kInt32Max)),
        .quest_id = 0,
        .period_minutes = 0};
  }
  if (table != nullptr) {
    for (const RewardEntry& entry : info.entries(*table)) {
      RollEntry(entry, rates, mob, active_quests, rng, out);
    }
  }
  for (const GlobalReward& global : info.globals()) {
    if (mob.level() >= global.min_level && mob.level() <= global.max_level) {
      RollEntry(global.entry, rates, mob, active_quests, rng, out);
    }
  }
}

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
      .drop_r = drop_rate + secondary.item_up_by_item(),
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
    return util::ClampToInt32(rate > 0 ? clamped * rate / kPercent : 0);
  };
  return {.potion = part(bonus.potion_exp_r),
          .passive = part(bonus.passive_exp_r),
          .buff = part(bonus.buff_exp_r),
          .item_option = part(bonus.item_option_exp_r)};
}

std::string RewardLoadError::ToString() const {
  if (key.empty()) {
    return std::format("{}:{}: {}", path, line, message);
  }
  return std::format("{}:{}: {}: {}", path, line, key, message);
}

std::filesystem::path RewardRootFromEnvironment() {
  if (const char* reward = std::getenv("LONEMS_REWARD_DIR");
      reward != nullptr && *reward != '\0') {
    return reward;
  }
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / "reward";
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
  std::vector<std::filesystem::path> files;
  for (const auto& entry :
       std::filesystem::directory_iterator(mob_root, error)) {
    if (entry.is_regular_file() && entry.path().extension() == ".toml") {
      files.push_back(entry.path());
    }
  }
  std::ranges::sort(files);

  struct SeenMob {
    int32_t mob_id = 0;
    uint32_t path_index = 0;
    int32_t line = 0;
  };
  std::vector<MobReward> mobs;
  std::vector<RewardEntry> entries;
  std::vector<GlobalReward> globals;
  std::vector<std::string> file_paths;
  file_paths.reserve(files.size());
  std::vector<SeenMob> seen;
  std::vector<int32_t> lines;
  for (const std::filesystem::path& file : files) {
    FileLoader loader(Path(file), result.errors);
    toml::parse_result parsed = toml::parse_file(loader.path());
    if (!parsed) {
      loader.Error(parsed.error().source(), "",
                   std::string(parsed.error().description()));
      continue;
    }
    loader.CheckKeys(parsed.table(), kMobFileKeys, "a mob file");
    const toml::array* tables = TableArray(loader, parsed.table(), "mob");
    if (tables == nullptr) {
      continue;
    }
    const auto path_index = static_cast<uint32_t>(file_paths.size());
    file_paths.push_back(loader.path());
    lines.clear();
    const size_t first = mobs.size();
    for (const toml::node& node : *tables) {
      LoadMob(loader, *node.as_table(), mobs, entries, lines);
    }
    for (size_t i = first; i < mobs.size(); ++i) {
      seen.push_back({.mob_id = mobs[i].mob_id,
                      .path_index = path_index,
                      .line = lines[i - first]});
    }
  }
  const auto format_loc = [&](const SeenMob& item) {
    return std::format("{}:{}", file_paths[item.path_index], item.line);
  };
  std::ranges::sort(seen, [&](const SeenMob& a, const SeenMob& b) {
    if (a.mob_id != b.mob_id) {
      return a.mob_id < b.mob_id;
    }
    if (a.path_index == b.path_index && a.line == b.line) {
      return false;
    }
    return format_loc(a) < format_loc(b);
  });
  for (size_t i = 1; i < seen.size(); ++i) {
    if (seen[i].mob_id == seen[i - 1].mob_id) {
      result.errors.push_back(
          {.path = format_loc(seen[i]),
           .line = 0,
           .key = "id",
           .message = std::format("mob {} is already listed at {}",
                                  seen[i].mob_id, format_loc(seen[i - 1]))});
    }
  }

  const std::filesystem::path global_file = root / "global.toml";
  if (std::filesystem::is_regular_file(global_file, error)) {
    FileLoader loader(Path(global_file), result.errors);
    toml::parse_result parsed = toml::parse_file(Path(global_file));
    if (!parsed) {
      loader.Error(parsed.error().source(), "",
                   std::string(parsed.error().description()));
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

  if (!result.errors.empty()) {
    return result;
  }
  auto info = std::make_shared<const RewardInfo>(
      std::move(mobs), std::move(entries), std::move(globals));
  CompareWithMonsterBook(*info, result.warnings);
  result.info = std::move(info);
  return result;
}

}  // namespace lonems::game::reward

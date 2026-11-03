#include "wz/item_option_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// CItemOptionInfo::IterateItemOption 0x9717C0 reads Item/ItemOption.img
constexpr std::string_view kItemOptionImage = "ItemOption.img";
// CItemInfo::RegisterEquipItemInfo 0x979D20 reads at most 3 info/option nodes
constexpr uint32_t kMaxFixedOptions = 3;
constexpr int32_t kEquipItemType = 1;
constexpr int32_t kItemTypeDivisor = 1'000'000;
// BasicStat::ApplyNebuliteOption 0xD1E560: nebulite id is 3060000 + value
constexpr int32_t kNebuliteItemIdBase = 3'060'000;
// Install/0306.img holds every nebulite
constexpr int32_t kNebuliteItemCategory = 306;
constexpr int32_t kItemCategoryDivisor = 10'000;
constexpr std::string_view kSocketKey = "socket";
constexpr std::string_view kSocketOptionKey = "option";
constexpr std::string_view kSocketOptionStringKey = "optionString";
constexpr std::string_view kSocketOptionLevelKey = "level";
constexpr std::string_view kSocketOptionTypeKey = "optionType";
constexpr std::string_view kSocketStringKey = "string";
// get_nebulite_grade 0x6DA9A0: id / 1000 - 3060 is the grade
constexpr int32_t kNebuliteGradeBase = 3060;
constexpr int32_t kNebuliteGradeDivisor = 1000;
constexpr std::string_view kSkillOptionPath = "SkillOption.img/skill";
constexpr std::string_view kSkillOptionSkillKey = "skillId";
// GetItemSkillOption 0x937A20 returns nothing for an id outside 1..500
constexpr int32_t kFirstSkillOptionId = 1;
constexpr int32_t kLastSkillOptionId = 500;

std::optional<int32_t> ParseId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

using LevelKey = std::pair<std::string_view, ItemOptionLevelInt>;

#define LONEMS_ITEM_OPTION_KEY(name, accessor, key) \
  LevelKey{key, ItemOptionLevelInt::name},
constexpr auto kLevelKeys = [] {
  auto keys = std::to_array<LevelKey>(
      {LONEMS_ITEM_OPTION_LEVEL_INTS(LONEMS_ITEM_OPTION_KEY)});
  std::ranges::sort(keys, {}, &LevelKey::first);
  return keys;
}();
#undef LONEMS_ITEM_OPTION_KEY

// LoadLevelData 0x94BA10 reads "face" as a string, every other key as an int
constexpr std::string_view kFaceKey = "face";

std::optional<ItemOptionLevelInt> FindLevelKey(const std::string_view name) {
  const auto* const found =
      std::ranges::lower_bound(kLevelKeys, name, {}, &LevelKey::first);
  if (found == kLevelKeys.end() || found->first != name) {
    return std::nullopt;
  }
  return found->second;
}

struct Range {
  size_t offset = 0;
  size_t count = 0;
};

// ItemOption.img id / 10000 is the grade band, (id % 10000) / 1000 the kind
constexpr int32_t kOptionBandDivisor = 10'000;
constexpr int32_t kOptionKindDivisor = 1'000;
constexpr int32_t kMainOptionKind = 0;
constexpr int32_t kAdditionalOptionKind = 2;

// ItemOption.img info/optionType: the equip classes an option rolls on
enum class OptionType : int32_t {
  kAnyEquip = 0,
  kWeapon = 10,
  kAnyExceptWeapon = 11,
  kArmor = 20,
  kAccessory = 40,
  kCap = 51,
  kClothes = 52,
  kPants = 53,
  kGloves = 54,
  kShoes = 55,
};

[[nodiscard]] bool IsWeaponPart(const OptionPart part) {
  return part == OptionPart::kWeapon || part == OptionPart::kSecondary ||
         part == OptionPart::kEmblem;
}

[[nodiscard]] bool IsArmorPart(const OptionPart part) {
  switch (part) {
    case OptionPart::kSecondary:
    case OptionPart::kCap:
    case OptionPart::kClothes:
    case OptionPart::kLongcoat:
    case OptionPart::kPants:
    case OptionPart::kShoes:
    case OptionPart::kGloves:
    case OptionPart::kCape:
    case OptionPart::kBelt:
    case OptionPart::kShoulder:
      return true;
    default:
      return false;
  }
}

[[nodiscard]] size_t PotentialBucket(const int32_t band, const bool additional,
                                     const OptionPart part) {
  return ((static_cast<size_t>(band) * 2) + (additional ? 1 : 0)) *
             kOptionPartCount +
         static_cast<size_t>(part);
}

}  // namespace

bool IsOptionTypeForPart(const int32_t option_type, const OptionPart part) {
  switch (static_cast<OptionType>(option_type)) {
    case OptionType::kAnyEquip:
      return true;
    case OptionType::kWeapon:
      return IsWeaponPart(part);
    case OptionType::kAnyExceptWeapon:
      return !IsWeaponPart(part);
    case OptionType::kArmor:
      return IsArmorPart(part);
    case OptionType::kAccessory:
      return part == OptionPart::kAccessory;
    case OptionType::kCap:
      return part == OptionPart::kCap;
    case OptionType::kClothes:
      return part == OptionPart::kClothes || part == OptionPart::kLongcoat;
    case OptionType::kPants:
      return part == OptionPart::kPants || part == OptionPart::kLongcoat;
    case OptionType::kGloves:
      return part == OptionPart::kGloves;
    case OptionType::kShoes:
      return part == OptionPart::kShoes;
  }
  return false;
}

const ItemOptionLevelData* ItemOptionEntry::GetLevelData(
    const int32_t level) const {
  if (level < 0 || static_cast<size_t>(level) >= levels_.size()) {
    return nullptr;
  }
  return &levels_[static_cast<size_t>(level)];
}

ItemOptionInfo ItemOptionInfo::Load(const WzPackage& item_wz,
                                    const ItemInfo& items) {
  ItemOptionInfo info;
  const WzProperty image = item_wz.root()[kItemOptionImage];
  if (!image) {
    throw std::runtime_error("Item.wz has no ItemOption.img");
  }
  std::vector<Range> level_ranges;
  std::vector<Range> value_ranges;
  for (const WzProperty node : image) {
    const std::optional<int32_t> option_id = ParseId(node.name());
    if (!option_id) {
      continue;
    }
    ItemOptionEntry entry;
    entry.option_id_ = *option_id;
    entry.property_ = node;
    const WzProperty option_info = node["info"];
#define LONEMS_ITEM_OPTION_LOAD(accessor, key) \
  entry.accessor##_ = option_info.GetInt(key, 0);
    LONEMS_ITEM_OPTION_INFO_INTS(LONEMS_ITEM_OPTION_LOAD)
#undef LONEMS_ITEM_OPTION_LOAD
#define LONEMS_ITEM_OPTION_LOAD(accessor, key) \
  entry.accessor##_ = option_info[key].GetString();
    LONEMS_ITEM_OPTION_INFO_STRINGS(LONEMS_ITEM_OPTION_LOAD)
#undef LONEMS_ITEM_OPTION_LOAD

    // LoadItemOptionLevelData 0x95BB30 fills aLevelData[k - 1] from child k
    const WzProperty level_root = node["level"];
    const uint32_t level_count = level_root.child_count();
    level_ranges.push_back(
        {.offset = info.levels_.size(), .count = level_count});
    for (uint32_t k = 1; k <= level_count; ++k) {
      const WzProperty level = level_root[std::to_string(k)];
      ItemOptionLevelData data;
      const size_t first = info.values_.size();
      for (const WzProperty key : level) {
        if (key.name() == kFaceKey) {
          data.face_ = key.GetString();
          continue;
        }
        const std::optional<ItemOptionLevelInt> field =
            FindLevelKey(key.name());
        if (!field) {
          ++info.stats_.ignored_keys;
          continue;
        }
        info.values_.push_back({.field = *field, .value = key.GetInt(0)});
      }
      const std::ranges::subrange slice(
          info.values_.begin() + static_cast<std::ptrdiff_t>(first),
          info.values_.end());
      std::ranges::stable_sort(slice, {}, &ItemOptionValue::field);
      const auto removed =
          std::ranges::unique(slice, {}, &ItemOptionValue::field);
      info.values_.erase(removed.begin(), removed.end());
      value_ranges.push_back(
          {.offset = first, .count = info.values_.size() - first});
      info.levels_.push_back(data);
    }
    info.options_.push_back(entry);
  }

  info.values_.shrink_to_fit();
  info.levels_.shrink_to_fit();
  info.options_.shrink_to_fit();
  for (size_t i = 0; i < info.levels_.size(); ++i) {
    info.levels_[i].values_ = ItemOptionValues(
        std::span(info.values_)
            .subspan(value_ranges[i].offset, value_ranges[i].count));
  }
  for (size_t i = 0; i < info.options_.size(); ++i) {
    info.options_[i].levels_ =
        std::span(info.levels_)
            .subspan(level_ranges[i].offset, level_ranges[i].count);
  }
  std::ranges::sort(info.options_, {}, &ItemOptionEntry::option_id_);
  for (size_t i = 0; i + 1 < info.options_.size(); ++i) {
    if (info.options_[i].option_id_ == info.options_[i + 1].option_id_) {
      throw std::runtime_error(std::format("ItemOption.img option {} twice",
                                           info.options_[i].option_id_));
    }
  }
  info.option_ids_.reserve(info.options_.size());
  for (const ItemOptionEntry& option : info.options_) {
    info.option_ids_.push_back(option.option_id_);
  }
  info.stats_.options = info.options_.size();
  info.stats_.levels = info.levels_.size();
  info.stats_.values = info.values_.size();
  info.LoadEquipFixedOptions(items);
  info.LoadSocketOptions(items);
  info.LoadSkillOptions(item_wz);
  info.LoadPotentialOptions();
  return info;
}

void ItemOptionInfo::LoadPotentialOptions() {
  struct Entry {
    size_t bucket = 0;
    PotentialOptionCandidate candidate;
  };
  std::vector<Entry> entries;
  for (const ItemOptionEntry& option : options_) {
    const int32_t id = option.option_id();
    const int32_t band = id / kOptionBandDivisor;
    const int32_t kind = id % kOptionBandDivisor / kOptionKindDivisor;
    if (band < 0 || band >= kPotentialOptionBandCount ||
        (kind != kMainOptionKind && kind != kAdditionalOptionKind) ||
        option.option_block() != 0 || option.levels().empty()) {
      continue;
    }
    for (size_t part = 0; part < kOptionPartCount; ++part) {
      if (!IsOptionTypeForPart(option.option_type(),
                               static_cast<OptionPart>(part))) {
        continue;
      }
      entries.push_back(
          {.bucket = PotentialBucket(band, kind == kAdditionalOptionKind,
                                     static_cast<OptionPart>(part)),
           .candidate = {
               .option_id = static_cast<uint16_t>(id),
               .weight = static_cast<uint16_t>(std::clamp<int32_t>(
                   option.weight(), 0, std::numeric_limits<uint16_t>::max())),
               .req_level = option.req_level()}});
    }
  }
  std::ranges::sort(entries, [](const Entry& a, const Entry& b) {
    return a.bucket != b.bucket ? a.bucket < b.bucket
                                : a.candidate.req_level < b.candidate.req_level;
  });
  potential_candidates_.reserve(entries.size());
  for (const Entry& entry : entries) {
    CandidateRange& range = potential_buckets_[entry.bucket];
    if (range.count == 0) {
      range.offset = static_cast<uint32_t>(potential_candidates_.size());
    }
    ++range.count;
    potential_candidates_.push_back(entry.candidate);
  }
  stats_.potential_candidates = potential_candidates_.size();
}

std::span<const PotentialOptionCandidate> ItemOptionInfo::GetPotentialOptions(
    const int32_t band, const bool additional, const OptionPart part) const {
  if (band < 0 || band >= kPotentialOptionBandCount ||
      static_cast<size_t>(part) >= kOptionPartCount) {
    return {};
  }
  const CandidateRange& range =
      potential_buckets_[PotentialBucket(band, additional, part)];
  return std::span(potential_candidates_).subspan(range.offset, range.count);
}

void ItemOptionInfo::LoadSkillOptions(const WzPackage& item_wz) {
  for (const WzProperty node : item_wz.root().Resolve(kSkillOptionPath)) {
    const std::optional<int32_t> option_id = ParseId(node.name());
    if (!option_id) {
      continue;
    }
    skill_options_.push_back(
        {.option_id = *option_id,
         .skill_id = node.GetInt(kSkillOptionSkillKey, 0)});
  }
  std::ranges::sort(skill_options_, {}, &ItemSkillOption::option_id);
  skill_options_.shrink_to_fit();
  stats_.skill_options = skill_options_.size();
}

const ItemSkillOption* ItemOptionInfo::GetItemSkillOption(
    const int32_t option_id) const {
  if (option_id < kFirstSkillOptionId || option_id > kLastSkillOptionId) {
    return nullptr;
  }
  const auto found = std::ranges::lower_bound(skill_options_, option_id, {},
                                              &ItemSkillOption::option_id);
  return found != skill_options_.end() && found->option_id == option_id
             ? &*found
             : nullptr;
}

void ItemOptionInfo::LoadSocketOptions(const ItemInfo& items) {
  std::vector<Range> ranges;
  for (const ItemTemplate& item : items.items()) {
    if (item.item_id() / kItemCategoryDivisor != kNebuliteItemCategory) {
      continue;
    }
    const WzProperty socket = item.property()[kSocketKey];
    const WzProperty option_root = socket[kSocketOptionKey];
    if (!option_root) {
      continue;
    }
    const size_t first = socket_values_.size();
    const uint32_t count = option_root.child_count();
    for (uint32_t i = 0; i < count; ++i) {
      const WzProperty option = option_root[std::to_string(i)];
      const std::optional<ItemOptionLevelInt> field =
          FindLevelKey(option[kSocketOptionStringKey].GetString());
      if (!field) {
        ++stats_.ignored_keys;
        continue;
      }
      socket_values_.push_back(
          {.field = *field, .value = option.GetInt(kSocketOptionLevelKey, 0)});
    }
    const std::ranges::subrange slice(
        socket_values_.begin() + static_cast<std::ptrdiff_t>(first),
        socket_values_.end());
    std::ranges::stable_sort(slice, {}, &ItemOptionValue::field);
    const auto removed =
        std::ranges::unique(slice, {}, &ItemOptionValue::field);
    socket_values_.erase(removed.begin(), removed.end());
    ranges.push_back({.offset = first, .count = socket_values_.size() - first});
    socket_options_.push_back(
        {.item_id = item.item_id(),
         .option_type = socket.GetInt(kSocketOptionTypeKey, 0),
         .string = socket[kSocketStringKey].GetString(),
         .data = {}});
  }
  socket_values_.shrink_to_fit();
  socket_options_.shrink_to_fit();
  nebulite_ids_.reserve(socket_options_.size());
  for (size_t i = 0; i < socket_options_.size(); ++i) {
    socket_options_[i].data.values_ = ItemOptionValues(
        std::span(socket_values_).subspan(ranges[i].offset, ranges[i].count));
    const int32_t grade =
        socket_options_[i].item_id / kNebuliteGradeDivisor - kNebuliteGradeBase;
    if (grade < 0 || grade >= kNebuliteGradeCount) {
      continue;
    }
    CandidateRange& range = nebulite_grades_[static_cast<size_t>(grade)];
    if (range.count == 0) {
      range.offset = static_cast<uint32_t>(nebulite_ids_.size());
    }
    ++range.count;
    nebulite_ids_.push_back(socket_options_[i].item_id);
  }
  stats_.socket_options = socket_options_.size();
}

const SocketOption* ItemOptionInfo::GetNebulite(const int32_t item_id) const {
  const auto found = std::ranges::lower_bound(socket_options_, item_id, {},
                                              &SocketOption::item_id);
  return found != socket_options_.end() && found->item_id == item_id ? &*found
                                                                     : nullptr;
}

std::span<const int32_t> ItemOptionInfo::GetNebulites(
    const int32_t grade) const {
  if (grade < 0 || grade >= kNebuliteGradeCount) {
    return {};
  }
  const CandidateRange& range = nebulite_grades_[static_cast<size_t>(grade)];
  return std::span(nebulite_ids_).subspan(range.offset, range.count);
}

const ItemOptionLevelData* ItemOptionInfo::GetSocketOption(
    const int32_t socket) const {
  const SocketOption* found = GetNebulite(kNebuliteItemIdBase + socket);
  return found != nullptr ? &found->data : nullptr;
}

void ItemOptionInfo::LoadEquipFixedOptions(const ItemInfo& items) {
  std::vector<Range> ranges;
  for (const ItemTemplate& item : items.items()) {
    if (item.item_id() / kItemTypeDivisor != kEquipItemType) {
      continue;
    }
    const WzProperty item_info = item.info();
    const WzProperty option = item_info["option"];
    const int32_t fixed_option_level = item_info.GetInt("fixedOptionLevel", 0);
    if (!option && fixed_option_level == 0) {
      continue;
    }
    const size_t first = fixed_options_.size();
    const uint32_t count = std::min(option.child_count(), kMaxFixedOptions);
    for (uint32_t i = 0; i < count; ++i) {
      const WzProperty fixed = option[std::to_string(i)];
      fixed_options_.push_back({.option = fixed.GetInt("option", 0),
                                .level = fixed.GetInt("level", 0)});
    }
    ranges.push_back({.offset = first, .count = count});
    equip_fixed_options_.push_back({.item_id = item.item_id(),
                                    .fixed_option_level = fixed_option_level,
                                    .fixed_options = {}});
  }
  fixed_options_.shrink_to_fit();
  equip_fixed_options_.shrink_to_fit();
  for (size_t i = 0; i < equip_fixed_options_.size(); ++i) {
    equip_fixed_options_[i].fixed_options =
        std::span(fixed_options_).subspan(ranges[i].offset, ranges[i].count);
  }
}

const ItemOptionEntry* ItemOptionInfo::GetItemOption(
    const int32_t option_id) const {
  const auto found = std::ranges::lower_bound(option_ids_, option_id);
  if (found == option_ids_.end() || *found != option_id) {
    return nullptr;
  }
  return &options_[static_cast<size_t>(found - option_ids_.begin())];
}

const ItemOptionLevelData* ItemOptionInfo::GetItemOptionLevelData(
    const int32_t option_id, const int32_t level) const {
  const ItemOptionEntry* option = GetItemOption(option_id);
  return option != nullptr ? option->GetLevelData(level) : nullptr;
}

const EquipFixedOptions* ItemOptionInfo::GetEquipFixedOptions(
    const int32_t item_id) const {
  const auto found = std::ranges::lower_bound(equip_fixed_options_, item_id, {},
                                              &EquipFixedOptions::item_id);
  return found != equip_fixed_options_.end() && found->item_id == item_id
             ? &*found
             : nullptr;
}

const ItemOptionInfo& ItemOptionInfo::Get() {
  return GameData::Get().item_option_info();
}

}  // namespace lonems::wz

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
// sub_D1E560 0xD1E560 looks a socket value up as nebulite 3060000 + value
constexpr int32_t kNebuliteItemIdBase = 3'060'000;
// Install/0306.img holds every nebulite
constexpr std::string_view kNebuliteImagePath = "Install/0306.img";
constexpr int32_t kNebuliteItemCategory = 306;
constexpr int32_t kItemCategoryDivisor = 10'000;
constexpr std::string_view kSocketKey = "socket";
constexpr std::string_view kSocketOptionKey = "option";
constexpr std::string_view kSocketOptionStringKey = "optionString";
constexpr std::string_view kSocketOptionLevelKey = "level";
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

std::string_view IndexName(const uint32_t index, std::array<char, 12>& buffer) {
  const auto [end, error] =
      std::to_chars(buffer.data(), buffer.data() + buffer.size(), index);
  return error == std::errc{}
             ? std::string_view(buffer.data(),
                                static_cast<size_t>(end - buffer.data()))
             : std::string_view{};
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

}  // namespace

ItemOptionInfo ItemOptionInfo::Load(const WzPackage& item_wz,
                                    const ItemInfo& items) {
  ItemOptionInfo info;
  const WzProperty image = item_wz.root()[kItemOptionImage];
  if (!image) {
    throw std::runtime_error("Item.wz has no ItemOption.img");
  }
  std::vector<Range> level_ranges;
  std::vector<Range> value_ranges;
  std::array<char, 12> name{};
  for (const WzProperty node : image) {
    const std::optional<int32_t> option_id = ParseId(node.name());
    if (!option_id) {
      continue;
    }
    ItemOptionEntry entry;
    entry.option_id_ = *option_id;
    uint32_t seen_info = 0;
    for (const WzProperty child : node["info"]) {
      const std::string_view key = child.name();
      if (key == "reqLevel") {
        if ((seen_info & 1U) == 0U) {
          seen_info |= 1U;
          entry.req_level_ = child.GetInt(0);
        }
      } else if (key == "optionType") {
        if ((seen_info & 2U) == 0U) {
          seen_info |= 2U;
          entry.option_type_ = child.GetInt(0);
        }
      } else if (key == "weight") {
        if ((seen_info & 4U) == 0U) {
          seen_info |= 4U;
          entry.weight_ = child.GetInt(0);
        }
      } else if (key == "optionBlock") {
        if ((seen_info & 8U) == 0U) {
          seen_info |= 8U;
          entry.option_block_ = child.GetInt(0);
        }
      } else if (key == "string") {
        if ((seen_info & 16U) == 0U) {
          seen_info |= 16U;
          entry.string_ = WzInternedString::FromPackageString(child.GetString());
        }
      }
    }

    // LoadItemOptionLevelData 0x95BB30 fills aLevelData[k - 1] from child k
    const WzProperty level_root = node["level"];
    const uint32_t level_count = level_root.child_count();
    level_ranges.push_back(
        {.offset = info.levels_.size(), .count = level_count});
    for (uint32_t k = 1; k <= level_count; ++k) {
      const WzProperty level = level_root[IndexName(k, name)];
      ItemOptionLevelData data;
      const size_t first = info.values_.size();
      for (const WzProperty key : level) {
        if (key.name() == kFaceKey) {
          data.face_ = WzInternedString::FromPackageString(key.GetString());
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
  if (!info.options_.empty()) {
    if (info.options_.size() >= std::numeric_limits<uint16_t>::max()) {
      throw std::runtime_error(
          "ItemOptionInfo count overflowed uint16 hash index");
    }
    size_t cap = 16;
    uint8_t log2_cap = 4;
    while (cap < info.options_.size() * 3) {
      cap <<= 1;
      ++log2_cap;
    }
    info.option_hash_.assign(cap, 0);
    info.option_hash_mask_ = cap - 1;
    info.option_hash_shift_ = static_cast<uint8_t>(32U - log2_cap);
    for (size_t i = 0; i < info.options_.size(); ++i) {
      size_t slot = (static_cast<uint32_t>(info.options_[i].option_id_) *
                     0x9E3779B1U) >>
                    info.option_hash_shift_;
      while (info.option_hash_[slot] != 0) {
        slot = (slot + 1U) & info.option_hash_mask_;
      }
      info.option_hash_[slot] = static_cast<uint16_t>(i + 1U);
    }
  }
  info.stats_.options = info.options_.size();
  info.stats_.levels = info.levels_.size();
  info.stats_.values = info.values_.size();
  info.LoadEquipFixedOptions(items);
  info.LoadSocketOptions(item_wz, items);
  info.LoadSkillOptions(item_wz);
  return info;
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

void ItemOptionInfo::LoadSocketOptions(const WzPackage& item_wz,
                                       const ItemInfo& items) {
  struct NebuliteNode {
    int32_t item_id = 0;
    WzProperty node;
  };
  std::vector<NebuliteNode> nebulites;
  for (const WzProperty node : item_wz.root().Resolve(kNebuliteImagePath)) {
    const std::optional<int32_t> item_id = ParseId(node.name());
    if (!item_id || *item_id / kItemCategoryDivisor != kNebuliteItemCategory ||
        items.GetItem(*item_id) == nullptr) {
      continue;
    }
    nebulites.push_back({.item_id = *item_id, .node = node});
  }
  std::ranges::sort(nebulites, {}, &NebuliteNode::item_id);

  std::vector<Range> ranges;
  std::array<char, 12> name{};
  for (const NebuliteNode& nebulite : nebulites) {
    const WzProperty option_root =
        nebulite.node[kSocketKey][kSocketOptionKey];
    if (!option_root) {
      continue;
    }
    const size_t first = socket_values_.size();
    const uint32_t count = option_root.child_count();
    for (uint32_t i = 0; i < count; ++i) {
      const WzProperty option = option_root[IndexName(i, name)];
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
    socket_options_.push_back({.item_id = nebulite.item_id, .data = {}});
  }
  socket_values_.shrink_to_fit();
  socket_options_.shrink_to_fit();
  for (size_t i = 0; i < socket_options_.size(); ++i) {
    socket_options_[i].data.values_ = ItemOptionValues(
        std::span(socket_values_).subspan(ranges[i].offset, ranges[i].count));
  }
  stats_.socket_options = socket_options_.size();
}

const ItemOptionLevelData* ItemOptionInfo::GetSocketOption(
    const int32_t socket) const {
  const int32_t item_id = kNebuliteItemIdBase + socket;
  const auto found = std::ranges::lower_bound(socket_options_, item_id, {},
                                              &SocketOption::item_id);
  return found != socket_options_.end() && found->item_id == item_id
             ? &found->data
             : nullptr;
}

void ItemOptionInfo::LoadEquipFixedOptions(const ItemInfo& items) {
  const std::span<const EquipFixedOptions> source = items.equip_fixed_options();
  size_t total_fixed = 0;
  for (const EquipFixedOptions& entry : source) {
    total_fixed += entry.fixed_options.size();
  }
  fixed_options_.reserve(total_fixed);
  equip_fixed_options_.reserve(source.size());
  for (const EquipFixedOptions& entry : source) {
    const size_t first = fixed_options_.size();
    fixed_options_.insert(fixed_options_.end(), entry.fixed_options.begin(),
                          entry.fixed_options.end());
    equip_fixed_options_.push_back(
        {.item_id = entry.item_id,
         .fixed_option_level = entry.fixed_option_level,
         .fixed_options =
             std::span(fixed_options_)
                 .subspan(first, entry.fixed_options.size())});
  }
  fixed_options_.shrink_to_fit();
  equip_fixed_options_.shrink_to_fit();
  if (!equip_fixed_options_.empty()) {
    if (equip_fixed_options_.size() >= std::numeric_limits<uint16_t>::max()) {
      throw std::runtime_error(
          "ItemOptionInfo fixed option count overflowed uint16 hash index");
    }
    size_t cap = 16;
    uint8_t log2_cap = 4;
    while (cap < equip_fixed_options_.size() * 4) {
      cap <<= 1;
      ++log2_cap;
    }
    fixed_option_hash_.assign(cap, 0);
    fixed_option_hash_mask_ = cap - 1;
    fixed_option_hash_shift_ = static_cast<uint8_t>(32U - log2_cap);
    for (size_t i = 0; i < equip_fixed_options_.size(); ++i) {
      size_t slot = (static_cast<uint32_t>(equip_fixed_options_[i].item_id) *
                     0x9E3779B1U) >>
                    fixed_option_hash_shift_;
      while (fixed_option_hash_[slot] != 0) {
        slot = (slot + 1U) & fixed_option_hash_mask_;
      }
      fixed_option_hash_[slot] = static_cast<uint16_t>(i + 1U);
    }
  }
}

const ItemOptionInfo& ItemOptionInfo::Get() {
  return GameData::Get().item_option_info();
}

}  // namespace lonems::wz

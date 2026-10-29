#include "wz/item_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "util/ascii.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

std::optional<int32_t> ParseId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

std::optional<int32_t> ParseImageId(std::string_view name) {
  if (!name.ends_with(".img")) {
    return std::nullopt;
  }
  name.remove_suffix(4);
  return ParseId(name);
}

// The client reads bundled items from Item/<folder>/<id / 10000>.img/<id>,
// picking the folder from the item type (id / 1000000)
std::string_view BundleFolder(const int32_t item_id) {
  switch (item_id / 1000000) {
    case 2:
      return "Consume";
    case 3:
      return "Install";
    case 4:
      return "Etc";
    case 5:
      return "Cash";
    case 9:
      return "Special";
    default:
      return {};
  }
}

// The Character.wz folder the client reads an equip from, by id / 10000
std::string_view EquipFolder(const int32_t item_id) {
  const int32_t prefix = item_id / 10000;
  if (prefix == 2) {
    return "Face";
  }
  if (prefix == 3) {
    return "Hair";
  }
  if (prefix == 996) {
    return "Familiar";
  }
  if (prefix == 100) {
    return "Cap";
  }
  if ((prefix >= 101 && prefix <= 103) ||
      (prefix >= 112 && prefix <= 119 && prefix != 117)) {
    return "Accessory";
  }
  switch (prefix) {
    case 104:
      return "Coat";
    case 105:
      return "Longcoat";
    case 106:
      return "Pants";
    case 107:
      return "Shoes";
    case 108:
      return "Glove";
    case 109:
      return "Shield";
    case 110:
      return "Cape";
    case 111:
      return "Ring";
    case 117:
      return "MonsterBook";
    case 120:
      return "Totem";
    case 168:
      return "Bits";
    default:
      break;
  }
  if (prefix >= 161 && prefix <= 165) {
    return "Mechanic";
  }
  if (prefix == 166 || prefix == 167) {
    return "Android";
  }
  if (prefix >= 121 && prefix <= 170) {
    return "Weapon";
  }
  if (prefix >= 180 && prefix <= 183) {
    return "PetEquip";
  }
  if (prefix >= 184 && prefix <= 189) {
    return "MonsterBattle";
  }
  if (prefix >= 194 && prefix <= 197) {
    return "Dragon";
  }
  if (prefix >= 190 && prefix <= 199) {
    return "TamingMob";
  }
  return {};
}

template <typename Field>
class KeyTable {
 public:
  template <size_t N>
  explicit KeyTable(
      const std::array<std::pair<std::string_view, Field>, N>& keys)
      : keys_(keys.begin(), keys.end()) {
    std::ranges::sort(keys_, {}, &std::pair<std::string_view, Field>::first);
  }

  [[nodiscard]] std::optional<Field> Find(const std::string_view key) const {
    const auto found = std::ranges::lower_bound(
        keys_, key, {}, &std::pair<std::string_view, Field>::first);
    if (found == keys_.end() || found->first != key) {
      return std::nullopt;
    }
    return found->second;
  }

 private:
  std::vector<std::pair<std::string_view, Field>> keys_;
};

#define LONEMS_ITEM_KEY_ENTRY(name, accessor, key) \
  std::pair<std::string_view, Field>{key, Field::name},

template <typename Field>
using Keys = KeyTable<Field>;

const Keys<ItemInfoInt>& InfoIntKeys() {
  using Field = ItemInfoInt;
  static const Keys<Field> keys(
      std::array{LONEMS_ITEM_INFO_INTS(LONEMS_ITEM_KEY_ENTRY)});
  return keys;
}

const Keys<ItemInfoDouble>& InfoDoubleKeys() {
  using Field = ItemInfoDouble;
  static const Keys<Field> keys(
      std::array{LONEMS_ITEM_INFO_DOUBLES(LONEMS_ITEM_KEY_ENTRY)});
  return keys;
}

const Keys<ItemInfoString>& InfoStringKeys() {
  using Field = ItemInfoString;
  static const Keys<Field> keys(
      std::array{LONEMS_ITEM_INFO_STRINGS(LONEMS_ITEM_KEY_ENTRY)});
  return keys;
}

const Keys<ItemSpecInt>& SpecIntKeys() {
  using Field = ItemSpecInt;
  static const Keys<Field> keys(
      std::array{LONEMS_ITEM_SPEC_INTS(LONEMS_ITEM_KEY_ENTRY)});
  return keys;
}

const Keys<ItemSpecString>& SpecStringKeys() {
  using Field = ItemSpecString;
  static const Keys<Field> keys(
      std::array{LONEMS_ITEM_SPEC_STRINGS(LONEMS_ITEM_KEY_ENTRY)});
  return keys;
}

#undef LONEMS_ITEM_KEY_ENTRY

bool IsNumberNode(WzProperty node) {
  const WzNodeType type = node.type();
  return type == WzNodeType::kInt || type == WzNodeType::kDouble ||
         type == WzNodeType::kString;
}

bool IsStringNode(WzProperty node) {
  const WzNodeType type = node.type();
  return type == WzNodeType::kString || type == WzNodeType::kUol;
}

struct Range {
  size_t offset = 0;
  size_t count = 0;
};

// Sorts one item's values by field. Duplicate names read the same node
template <typename Field, typename Value>
Range Finish(std::vector<ItemValue<Field, Value>>& values, const size_t first) {
  auto slice = std::span(values).subspan(first);
  std::ranges::stable_sort(slice, {}, &ItemValue<Field, Value>::field);
  const auto [new_end, old_end] =
      std::ranges::unique(slice, {}, &ItemValue<Field, Value>::field);
  const std::ptrdiff_t kept = new_end - slice.begin();
  values.erase(values.begin() + static_cast<std::ptrdiff_t>(first) + kept,
               values.end());
  return {.offset = first, .count = values.size() - first};
}

template <typename Field, typename Value>
ItemValues<Field, Value> Slice(
    const std::vector<ItemValue<Field, Value>>& values, const Range& range) {
  return ItemValues<Field, Value>(
      std::span(values).subspan(range.offset, range.count));
}

struct ItemRanges {
  Range info_ints;
  Range info_doubles;
  Range info_strings;
  Range spec_ints;
  Range spec_strings;
};

}  // namespace

class ItemInfo::Builder {
 public:
  explicit Builder(ItemInfo& info) : info_(info) {}

  void Add(const int32_t item_id, const std::string_view category,
           WzProperty node) {
    ItemTemplate item;
    item.item_id_ = item_id;
    item.category_ = category;
    item.property_ = node;
    ItemRanges range;
    const size_t info_int = info_.info_ints_.size();
    const size_t info_double = info_.info_doubles_.size();
    const size_t info_string = info_.info_strings_.size();
    const WzProperty info_dir = node["info"];
    for (const WzProperty raw : info_dir) {
      const std::string_view key = raw.name();
      const WzProperty value = info_dir[key];
      if (const auto field = InfoIntKeys().Find(key)) {
        if (IsNumberNode(value)) {
          info_.info_ints_.push_back(
              {.field = *field, .value = value.GetInt(0)});
        }
      } else if (const auto field = InfoDoubleKeys().Find(key)) {
        if (IsNumberNode(value)) {
          info_.info_doubles_.push_back(
              {.field = *field, .value = value.GetDouble(0)});
        }
      } else if (const auto field = InfoStringKeys().Find(key)) {
        if (IsStringNode(value)) {
          info_.info_strings_.push_back(
              {.field = *field, .value = value.GetString()});
        }
      }
    }
    const size_t spec_int = info_.spec_ints_.size();
    const size_t spec_string = info_.spec_strings_.size();
    const WzProperty spec_dir = node["spec"];
    for (const WzProperty raw : spec_dir) {
      const std::string_view key = raw.name();
      const WzProperty value = spec_dir[key];
      if (const auto field = SpecIntKeys().Find(key)) {
        if (IsNumberNode(value)) {
          info_.spec_ints_.push_back(
              {.field = *field, .value = value.GetInt(0)});
        }
      } else if (const auto field = SpecStringKeys().Find(key)) {
        if (IsStringNode(value)) {
          info_.spec_strings_.push_back(
              {.field = *field, .value = value.GetString()});
        }
      }
    }
    range.info_ints = Finish(info_.info_ints_, info_int);
    range.info_doubles = Finish(info_.info_doubles_, info_double);
    range.info_strings = Finish(info_.info_strings_, info_string);
    range.spec_ints = Finish(info_.spec_ints_, spec_int);
    range.spec_strings = Finish(info_.spec_strings_, spec_string);
    ranges_.push_back(range);
    info_.items_.push_back(item);
  }

  void Finalize() {
    info_.items_.shrink_to_fit();
    info_.info_ints_.shrink_to_fit();
    info_.info_doubles_.shrink_to_fit();
    info_.info_strings_.shrink_to_fit();
    info_.spec_ints_.shrink_to_fit();
    info_.spec_strings_.shrink_to_fit();
    for (size_t i = 0; i < info_.items_.size(); ++i) {
      ItemTemplate& item = info_.items_[i];
      const ItemRanges& range = ranges_[i];
      item.info_ints_ = Slice(info_.info_ints_, range.info_ints);
      item.info_doubles_ = Slice(info_.info_doubles_, range.info_doubles);
      item.info_strings_ = Slice(info_.info_strings_, range.info_strings);
      item.spec_ints_ = Slice(info_.spec_ints_, range.spec_ints);
      item.spec_strings_ = Slice(info_.spec_strings_, range.spec_strings);
    }
    std::ranges::sort(info_.items_, {}, &ItemTemplate::item_id_);
    for (size_t i = 0; i + 1 < info_.items_.size(); ++i) {
      if (info_.items_[i].item_id_ == info_.items_[i + 1].item_id_) {
        throw std::runtime_error(std::format(
            "item {} appears in both {} and {}", info_.items_[i].item_id_,
            info_.items_[i].category_, info_.items_[i + 1].category_));
      }
    }
  }

 private:
  ItemInfo& info_;
  std::vector<ItemRanges> ranges_;
};

ItemInfo ItemInfo::Load(const WzPackage& item_wz, const WzPackage& character_wz,
                        const WzPackage& etc_wz) {
  ItemInfo info;
  Builder builder(info);
  for (const WzProperty folder : item_wz.root()) {
    if (folder.type() != WzNodeType::kDirectory ||
        folder.name().ends_with(".img")) {
      continue;
    }
    const bool pet = folder.name() == "Pet";
    for (const WzProperty image : folder) {
      if (pet) {
        if (const std::optional<int32_t> id = ParseImageId(image.name())) {
          builder.Add(*id, folder.name(), image);
        }
        continue;
      }
      const std::optional<int32_t> bundle = ParseImageId(image.name());
      if (!bundle) {
        continue;
      }
      for (const WzProperty item : image) {
        const std::optional<int32_t> id = ParseId(item.name());
        if (id && *id / 10000 == *bundle &&
            BundleFolder(*id) == folder.name()) {
          builder.Add(*id, folder.name(), item);
        }
      }
    }
  }
  for (const WzProperty folder : character_wz.root()) {
    if (folder.type() != WzNodeType::kDirectory ||
        folder.name().ends_with(".img")) {
      continue;
    }
    for (const WzProperty image : folder) {
      const std::optional<int32_t> id = ParseImageId(image.name());
      if (id && EquipFolder(*id) == folder.name()) {
        builder.Add(*id, folder.name(), image);
      }
    }
  }
  builder.Finalize();
  info.LoadSetItemInfo(etc_wz.root()["SetItemInfo.img"]);
  info.LoadEquipAdditions();
  return info;
}

namespace {

// RegisterEquipItemInfo 0x979D20: pet equips whose image lists the pets
constexpr int32_t kPetEquipCategory = 180;
constexpr int32_t kPetEquipSuitIndexLimit = 100;
constexpr int32_t kPetEquipSuitRangeBase = 1'800'000;
constexpr int32_t kPetEquipSuitRangeFirst = 2300;
constexpr int32_t kPetEquipSuitRangeEnd = 3000;
constexpr int32_t kPetItemCategory = 500;
// sub_5B2590: the suit bitset holds 19 words
constexpr int32_t kPetEquipSuitBits = 608;

bool HasPetEquipSuits(const int32_t item_id) {
  const int32_t offset = item_id - kPetEquipSuitRangeBase;
  return item_id / 10000 == kPetEquipCategory &&
         (item_id % 1000 < kPetEquipSuitIndexLimit ||
          (offset >= kPetEquipSuitRangeFirst &&
           offset < kPetEquipSuitRangeEnd));
}

// Util::String2DayOfWeek 0xD93970
std::optional<int32_t> DayOfWeekFromName(const std::string_view name) {
  static constexpr std::array<std::pair<std::string_view, std::string_view>, 7>
      kDays = {{{"Sunday", "sunday"},
                {"Monday", "monday"},
                {"Tuesday", "tuesday"},
                {"Wednesday", "wednesday"},
                {"Thursday", "thursday"},
                {"Friday", "friday"},
                {"Saturday", "saturday"}}};
  for (size_t day = 0; day < kDays.size(); ++day) {
    if (name == kDays[day].first || name == kDays[day].second) {
      return static_cast<int32_t>(day);
    }
  }
  return std::nullopt;
}

std::string_view IndexName(const int32_t index, std::array<char, 12>& buffer) {
  const auto [end, error] =
      std::to_chars(buffer.data(), buffer.data() + buffer.size(), index);
  return error == std::errc{}
             ? std::string_view(buffer.data(),
                                static_cast<size_t>(end - buffer.data()))
             : std::string_view{};
}

}  // namespace

void ItemInfo::LoadEquipAdditions() {
  std::vector<std::pair<size_t, size_t>> job_ranges;
  std::vector<std::optional<size_t>> stat_inc_conditions;
  // The info/addition blocks that reach CalcDamage or the stats
  constexpr std::array<std::string_view, 7> kDamageAdditionBlocks = {
      "critical",    "boss",  "elemboost", "elemBoost",
      "mobcategory", "skill", "statinc"};
  for (const ItemTemplate& item : items_) {
    const WzProperty info_dir = item.info();
    for (const WzProperty block : info_dir["addition"]) {
      if (std::ranges::contains(kDamageAdditionBlocks, block.name())) {
        damage_addition_items_.push_back(item.item_id());
        break;
      }
    }
    const WzProperty stat_inc = info_dir["addition"]["statinc"];
    if (stat_inc.valid()) {
      StatIncAddition addition;
      addition.item_id = item.item_id();
#define LONEMS_STAT_INC_LOAD(accessor, key) \
  addition.accessor = stat_inc.GetInt(key, 0);
      LONEMS_STAT_INC_FIELDS(LONEMS_STAT_INC_LOAD)
#undef LONEMS_STAT_INC_LOAD
      std::optional<size_t> condition_index;
      if (const WzProperty con = stat_inc["con"]; con.valid()) {
        EquipAdditionCondition condition;
        condition.level = con.GetInt("level", 0);
        const size_t job_start = addition_jobs_.size();
        const WzProperty jobs = con["job"];
        if (const int32_t single = jobs.GetInt(-1); single >= 0) {
          addition_jobs_.push_back(single);
        } else if (jobs.valid()) {
          std::array<char, 12> name{};
          for (int32_t index = 0;; ++index) {
            const int32_t job = jobs.GetInt(IndexName(index, name), -1);
            if (job < 0) {
              break;
            }
            addition_jobs_.push_back(job);
          }
        }
        job_ranges.emplace_back(job_start, addition_jobs_.size() - job_start);
        const WzProperty week_days = con["weekDay"];
        std::array<char, 12> name{};
        for (int32_t index = 0; week_days.valid(); ++index) {
          const std::string_view day =
              week_days[IndexName(index, name)].GetString();
          if (day.empty()) {
            break;
          }
          if (const std::optional<int32_t> number = DayOfWeekFromName(day)) {
            condition.week_days |= static_cast<uint8_t>(1U << *number);
          }
        }
        condition.str = con.GetInt("STR", 0);
        condition.dex = con.GetInt("DEX", 0);
        condition.int_ = con.GetInt("INT", 0);
        condition.luk = con.GetInt("LUK", 0);
        condition.craft = con.GetInt("craft", 0);
        condition.item_quality =
            con.GetInt("itemQuality", kNoItemQualityCondition);
        condition_index = addition_conditions_.size();
        addition_conditions_.push_back(condition);
      }
      stat_inc_conditions.push_back(condition_index);
      stat_inc_additions_.push_back(addition);
    }
    if (const WzProperty variable = info_dir["variableStat"];
        variable.valid()) {
      VariableStat stat;
      stat.item_id = item.item_id();
#define LONEMS_VARIABLE_STAT_LOAD(accessor, key) \
  stat.accessor = static_cast<float>(variable[key].GetDouble(0));
      LONEMS_VARIABLE_STAT_FIELDS(LONEMS_VARIABLE_STAT_LOAD)
#undef LONEMS_VARIABLE_STAT_LOAD
      variable_stats_.push_back(stat);
    }
    if (HasPetEquipSuits(item.item_id())) {
      for (const WzProperty child : item.property()) {
        const std::string_view name = child.name();
        if (util::EqualsIgnoreCase(name, "info") ||
            util::EqualsIgnoreCase(name, "weekly")) {
          continue;
        }
        const std::optional<int32_t> pet = ParseId(name);
        if (pet && *pet / 10000 == kPetItemCategory &&
            *pet % 1000 < kPetEquipSuitBits) {
          pet_equip_suits_.push_back(
              {.equip_item_id = item.item_id(), .pet_index = *pet % 1000});
        }
      }
    }
  }
  addition_jobs_.shrink_to_fit();
  addition_conditions_.shrink_to_fit();
  stat_inc_additions_.shrink_to_fit();
  variable_stats_.shrink_to_fit();
  damage_addition_items_.shrink_to_fit();
  for (size_t i = 0; i < addition_conditions_.size(); ++i) {
    addition_conditions_[i].jobs =
        std::span(addition_jobs_)
            .subspan(job_ranges[i].first, job_ranges[i].second);
  }
  for (size_t i = 0; i < stat_inc_additions_.size(); ++i) {
    if (const std::optional<size_t> index = stat_inc_conditions[i]) {
      stat_inc_additions_[i].condition = &addition_conditions_[*index];
    }
  }
  std::ranges::sort(pet_equip_suits_, {}, [](const PetEquipSuit& suit) {
    return std::pair(suit.equip_item_id, suit.pet_index);
  });
  pet_equip_suits_.shrink_to_fit();
}

const StatIncAddition* ItemInfo::GetStatIncAddition(
    const int32_t item_id) const {
  const auto found = std::ranges::lower_bound(stat_inc_additions_, item_id, {},
                                              &StatIncAddition::item_id);
  return found != stat_inc_additions_.end() && found->item_id == item_id
             ? &*found
             : nullptr;
}

bool ItemInfo::HasDamageAddition(const int32_t item_id) const {
  return std::ranges::binary_search(damage_addition_items_, item_id);
}

const VariableStat* ItemInfo::GetVariableStat(const int32_t item_id) const {
  const auto found = std::ranges::lower_bound(variable_stats_, item_id, {},
                                              &VariableStat::item_id);
  return found != variable_stats_.end() && found->item_id == item_id ? &*found
                                                                     : nullptr;
}

bool ItemInfo::IsItemSuitedForPet(const int32_t equip_item_id,
                                  const int32_t pet_item_id) const {
  if (equip_item_id / 10000 != kPetEquipCategory ||
      pet_item_id / 10000 != kPetItemCategory) {
    return false;
  }
  const std::pair key(equip_item_id, pet_item_id % 1000);
  return std::ranges::binary_search(
      pet_equip_suits_, key, {}, [](const PetEquipSuit& suit) {
        return std::pair(suit.equip_item_id, suit.pet_index);
      });
}

void ItemInfo::LoadSetItemInfo(WzProperty set_item_info_img) {
  using Range = std::pair<size_t, size_t>;
  std::vector<std::pair<Range, Range>> set_ranges;
  std::vector<Range> part_ranges;
  std::vector<std::pair<Range, Range>> effect_ranges;
  for (const WzProperty set : set_item_info_img) {
    const std::optional<int32_t> set_id = ParseId(set.name());
    if (!set_id) {
      continue;
    }
    const size_t part_start = set_item_parts_.size();
    for (const WzProperty part : set["ItemID"]) {
      const std::optional<int32_t> part_id = ParseId(part.name());
      if (!part_id) {
        continue;
      }
      const size_t id_start = set_item_ids_.size();
      if (part.type() == WzNodeType::kDirectory) {
        for (const WzProperty item : part) {
          if (ParseId(item.name())) {
            set_item_ids_.push_back(item.GetInt(0));
          }
        }
      } else {
        set_item_ids_.push_back(part.GetInt(0));
      }
      part_ranges.emplace_back(id_start, set_item_ids_.size() - id_start);
      set_item_parts_.push_back(
          {.part = *part_id,
           .item_ids = {},
           .type_name = part["typeName"].GetString(),
           .represent_name = part["representName"].GetString()});
    }
    const size_t effect_start = set_item_effects_.size();
    for (const WzProperty level : set["Effect"]) {
      const std::optional<int32_t> count = ParseId(level.name());
      if (!count) {
        continue;
      }
      SetItemEffect effect;
      effect.count = *count;
#define LONEMS_SET_ITEM_LOAD(accessor, key) \
  effect.accessor = level.GetInt(key, 0);
      LONEMS_SET_ITEM_EFFECT_INTS(LONEMS_SET_ITEM_LOAD)
#undef LONEMS_SET_ITEM_LOAD
      effect.property = level;
      effect.option_to_mob = level["OptionToMob"].valid();
      const size_t option_start = set_item_options_.size();
      for (const WzProperty option : level["Option"]) {
        set_item_options_.push_back({.option = option.GetInt("option", 0),
                                     .level = option.GetInt("level", 0)});
      }
      const size_t skill_start = set_item_active_skills_.size();
      for (const WzProperty skill : level["activeSkill"]) {
        set_item_active_skills_.push_back(
            {.id = skill.GetInt("id", 0), .level = skill.GetInt("level", 0)});
      }
      effect_ranges.emplace_back(
          Range{option_start, set_item_options_.size() - option_start},
          Range{skill_start, set_item_active_skills_.size() - skill_start});
      set_item_effects_.push_back(effect);
    }
    set_ranges.emplace_back(
        Range{part_start, set_item_parts_.size() - part_start},
        Range{effect_start, set_item_effects_.size() - effect_start});
    set_items_.push_back({.set_item_id = *set_id,
                          .set_item_name = set["setItemName"].GetString(),
                          .complete_count = set.GetInt("completeCount", 0),
                          .parts = set.GetInt("parts", 0),
                          .expand_tool_tip = set.GetInt("expandToolTip", 0),
                          .effect_link = set["effectLink"].GetString(),
                          .items = {},
                          .effects = {},
                          .property = set});
  }
  for (size_t i = 0; i < set_item_parts_.size(); ++i) {
    set_item_parts_[i].item_ids =
        std::span(set_item_ids_)
            .subspan(part_ranges[i].first, part_ranges[i].second);
  }
  for (size_t i = 0; i < set_item_effects_.size(); ++i) {
    const auto& [options, skills] = effect_ranges[i];
    set_item_effects_[i].options =
        std::span(set_item_options_).subspan(options.first, options.second);
    set_item_effects_[i].active_skills =
        std::span(set_item_active_skills_).subspan(skills.first, skills.second);
  }
  for (size_t i = 0; i < set_items_.size(); ++i) {
    const auto& [parts, effects] = set_ranges[i];
    set_items_[i].items =
        std::span(set_item_parts_).subspan(parts.first, parts.second);
    set_items_[i].effects =
        std::span(set_item_effects_).subspan(effects.first, effects.second);
  }
  std::ranges::sort(set_items_, {}, &SetItemInfo::set_item_id);
}

const SetItemInfo* ItemInfo::GetSetItemInfo(const int32_t set_item_id) const {
  const auto found = std::ranges::lower_bound(set_items_, set_item_id, {},
                                              &SetItemInfo::set_item_id);
  return found != set_items_.end() && found->set_item_id == set_item_id
             ? &*found
             : nullptr;
}

const ItemTemplate* ItemInfo::GetItem(const int32_t item_id) const {
  const auto found =
      std::ranges::lower_bound(items_, item_id, {}, &ItemTemplate::item_id_);
  return found != items_.end() && found->item_id_ == item_id ? &*found
                                                             : nullptr;
}

const ItemInfo& ItemInfo::Get() { return GameData::Get().item_info(); }

}  // namespace lonems::wz

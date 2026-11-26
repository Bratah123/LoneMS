#include "wz/item_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/new_character.h"
#include "game/constants/profession/item_pot_constants.h"
#include "game/item/item.h"
#include "game/item/item_mixer.h"
#include "util/ascii.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/string_info.h"
#include "wz/wz_loader.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// get_cashslot_item_type 0x55A1D0 case 553: CP 172 type 72 opens its reward
constexpr int32_t kRewardBoxBundle = 553;
// Item.wz reward/<n>/type 1 lines give meso, not item
constexpr int32_t kItemRewardMesoType = 1;

// Five 553 boxes store a reward id as 2432485 then a literal backslash r n
int32_t GetLeadingInt(const WzProperty value) {
  if (value.type() != WzNodeType::kString) {
    return value.GetInt(0);
  }
  return util::ParseInt32Prefix(value.GetString());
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

enum class ItemInfoFieldKind : uint8_t { kInt, kDouble, kString };
enum class ItemSpecFieldKind : uint8_t { kInt, kString };

struct ItemInfoKeyEntry {
  std::string_view key;
  ItemInfoFieldKind kind = ItemInfoFieldKind::kInt;
  uint16_t field = 0;
};

struct ItemSpecKeyEntry {
  std::string_view key;
  ItemSpecFieldKind kind = ItemSpecFieldKind::kInt;
  uint16_t field = 0;
};

const std::vector<ItemInfoKeyEntry>& InfoKeys() {
  static const std::vector<ItemInfoKeyEntry> keys = [] {
    std::vector<ItemInfoKeyEntry> entries;
#define LONEMS_ITEM_INFO_INT_KEY(name, accessor, wz_key) \
  entries.push_back({.key = wz_key,                      \
                     .kind = ItemInfoFieldKind::kInt,    \
                     .field = std::to_underlying(ItemInfoInt::name)});
    LONEMS_ITEM_INFO_INTS(LONEMS_ITEM_INFO_INT_KEY)
#undef LONEMS_ITEM_INFO_INT_KEY
#define LONEMS_ITEM_INFO_DOUBLE_KEY(name, accessor, wz_key) \
  entries.push_back({.key = wz_key,                         \
                     .kind = ItemInfoFieldKind::kDouble,    \
                     .field = std::to_underlying(ItemInfoDouble::name)});
    LONEMS_ITEM_INFO_DOUBLES(LONEMS_ITEM_INFO_DOUBLE_KEY)
#undef LONEMS_ITEM_INFO_DOUBLE_KEY
#define LONEMS_ITEM_INFO_STRING_KEY(name, accessor, wz_key) \
  entries.push_back({.key = wz_key,                         \
                     .kind = ItemInfoFieldKind::kString,    \
                     .field = std::to_underlying(ItemInfoString::name)});
    LONEMS_ITEM_INFO_STRINGS(LONEMS_ITEM_INFO_STRING_KEY)
#undef LONEMS_ITEM_INFO_STRING_KEY
    std::ranges::stable_sort(entries, {}, &ItemInfoKeyEntry::key);
    const auto [last, end] =
        std::ranges::unique(entries, {}, &ItemInfoKeyEntry::key);
    entries.erase(last, end);
    return entries;
  }();
  return keys;
}

const std::vector<ItemSpecKeyEntry>& SpecKeys() {
  static const std::vector<ItemSpecKeyEntry> keys = [] {
    std::vector<ItemSpecKeyEntry> entries;
#define LONEMS_ITEM_SPEC_INT_KEY(name, accessor, wz_key) \
  entries.push_back({.key = wz_key,                      \
                     .kind = ItemSpecFieldKind::kInt,    \
                     .field = std::to_underlying(ItemSpecInt::name)});
    LONEMS_ITEM_SPEC_INTS(LONEMS_ITEM_SPEC_INT_KEY)
#undef LONEMS_ITEM_SPEC_INT_KEY
#define LONEMS_ITEM_SPEC_STRING_KEY(name, accessor, wz_key) \
  entries.push_back({.key = wz_key,                         \
                     .kind = ItemSpecFieldKind::kString,    \
                     .field = std::to_underlying(ItemSpecString::name)});
    LONEMS_ITEM_SPEC_STRINGS(LONEMS_ITEM_SPEC_STRING_KEY)
#undef LONEMS_ITEM_SPEC_STRING_KEY
    std::ranges::stable_sort(entries, {}, &ItemSpecKeyEntry::key);
    const auto [last, end] =
        std::ranges::unique(entries, {}, &ItemSpecKeyEntry::key);
    entries.erase(last, end);
    return entries;
  }();
  return keys;
}

bool IsNumberNode(WzProperty node) {
  const WzNodeType type = node.type();
  return type == WzNodeType::kInt || type == WzNodeType::kDouble ||
         type == WzNodeType::kString;
}

bool IsStringNode(WzProperty node) {
  const WzNodeType type = node.type();
  return type == WzNodeType::kString || type == WzNodeType::kUol;
}

// Sorts one item's values by field. Duplicate names read the same node
template <typename Field, typename Value>
Range Finish(std::vector<ItemValue<Field, Value>>& values, const size_t first) {
  const auto slice = std::span(values).subspan(first);
  std::ranges::stable_sort(slice, {}, &ItemValue<Field, Value>::field);
  const auto [new_end, old_end] =
      std::ranges::unique(slice, {}, &ItemValue<Field, Value>::field);
  const std::ptrdiff_t kept = new_end - slice.begin();
  values.erase(values.begin() + static_cast<std::ptrdiff_t>(first) + kept,
               values.end());
  return {.offset = first, .count = values.size() - first};
}

template <typename Field, typename Value>
ItemValues<Field, Value> SliceItemValues(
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

EquipItem MakeEquipItem(const ItemTemplate& item) {
  return {
      .item_id = item.item_id(),
      .req_level = item.req_level(),
      .req_str = item.req_str(),
      .req_dex = item.req_dex(),
      .req_int = item.req_int(),
      .req_luk = item.req_luk(),
      .req_pop = item.req_pop(),
      .req_job = item.req_job(),
      .req_job2 = item.req_job2(),
      .req_spec_job = item.req_spec_job(),
      .req_race = item.req_race(),
      .durability = item.durability(),
      .grade = item.grade(),
      .android_key = item.android_key(),
      .set_item_id = item.set_item_id(),
      .joker_to_set_item = item.joker_to_set_item(),
      .no_potential_fieldtype = item.no_potential_fieldtype(),
      .tuc = item.tuc(),
      .cash = item.cash() != 0,
      .superior_eqp = item.superior_eqp() != 0,
      .has_no_potential_fieldtype =
          item.info_ints().Has(ItemInfoInt::kNoPotentialFieldtype),
  };
}

class ItemInfo::Builder {
 public:
  explicit Builder(ItemInfo& info)
      : info_(info),
        info_keys_(InfoKeys()),
        spec_keys_(SpecKeys()),
        seen_info_(info_keys_.size(), 0),
        seen_spec_(spec_keys_.size(), 0) {}

  void Add(const int32_t item_id, const std::string_view category,
           WzProperty node) {
    ItemTemplate item;
    item.item_id_ = item_id;
    item.category_ = category;
    item.property_ = node;
    ItemRanges range;
    const uint32_t stamp = ++stamp_;
    const size_t info_int = info_.info_ints_.size();
    const size_t info_double = info_.info_doubles_.size();
    const size_t info_string = info_.info_strings_.size();
    const WzProperty info_dir = node["info"];
    for (const WzProperty raw : info_dir) {
      const ItemInfoKeyEntry* entry =
          util::FindSorted(info_keys_, raw.name(), &ItemInfoKeyEntry::key);
      if (entry == nullptr) {
        continue;
      }
      const auto index = static_cast<size_t>(entry - info_keys_.data());
      if (seen_info_[index] == stamp) {
        continue;
      }
      seen_info_[index] = stamp;
      switch (entry->kind) {
        case ItemInfoFieldKind::kInt:
          if (IsNumberNode(raw)) {
            info_.info_ints_.push_back(
                {.field = static_cast<ItemInfoInt>(entry->field),
                 .value = raw.GetInt(0)});
          }
          break;
        case ItemInfoFieldKind::kDouble:
          if (IsNumberNode(raw)) {
            info_.info_doubles_.push_back(
                {.field = static_cast<ItemInfoDouble>(entry->field),
                 .value = raw.GetDouble(0)});
          }
          break;
        case ItemInfoFieldKind::kString:
          if (IsStringNode(raw)) {
            info_.info_strings_.push_back(
                {.field = static_cast<ItemInfoString>(entry->field),
                 .value = raw.GetString()});
          }
          break;
      }
    }
    // CItemInfo::GetSlotIncDelta 0x953C40 reads it beside info, not in it
    if (const WzProperty delta = node["delta"]; IsNumberNode(delta)) {
      info_.info_ints_.push_back(
          {.field = ItemInfoInt::kDelta, .value = delta.GetInt(0)});
    }
    const size_t spec_int = info_.spec_ints_.size();
    const size_t spec_string = info_.spec_strings_.size();
    const WzProperty spec_dir = node["spec"];
    for (const WzProperty raw : spec_dir) {
      if (raw.type() == WzNodeType::kDirectory) {
        item.has_spec_dir_ = true;
      }
      const ItemSpecKeyEntry* entry =
          util::FindSorted(spec_keys_, raw.name(), &ItemSpecKeyEntry::key);
      if (entry == nullptr) {
        continue;
      }
      const auto index = static_cast<size_t>(entry - spec_keys_.data());
      if (seen_spec_[index] == stamp) {
        continue;
      }
      seen_spec_[index] = stamp;
      if (entry->kind == ItemSpecFieldKind::kInt) {
        if (IsNumberNode(raw)) {
          info_.spec_ints_.push_back(
              {.field = static_cast<ItemSpecInt>(entry->field),
               .value = raw.GetInt(0)});
        }
      } else if (IsStringNode(raw)) {
        info_.spec_strings_.push_back(
            {.field = static_cast<ItemSpecString>(entry->field),
             .value = raw.GetString()});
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
      item.info_ints_ = SliceItemValues(info_.info_ints_, range.info_ints);
      item.info_doubles_ =
          SliceItemValues(info_.info_doubles_, range.info_doubles);
      item.info_strings_ =
          SliceItemValues(info_.info_strings_, range.info_strings);
      item.spec_ints_ = SliceItemValues(info_.spec_ints_, range.spec_ints);
      item.spec_strings_ =
          SliceItemValues(info_.spec_strings_, range.spec_strings);
    }
    std::ranges::sort(info_.items_, {}, &ItemTemplate::item_id_);
    for (size_t i = 0; i + 1 < info_.items_.size(); ++i) {
      if (info_.items_[i].item_id_ == info_.items_[i + 1].item_id_) {
        throw std::runtime_error(std::format(
            "item {} appears in both {} and {}", info_.items_[i].item_id_,
            info_.items_[i].category_, info_.items_[i + 1].category_));
      }
    }
    info_.item_index_.Build(info_.items_, &ItemTemplate::item_id_);
    const auto is_equip = [](const ItemTemplate& item) {
      return item.item_id_ / kItemTypeDivisor == kEquipItemType;
    };
    info_.equip_items_.reserve(
        static_cast<size_t>(std::ranges::count_if(info_.items_, is_equip)));
    for (ItemTemplate& item : info_.items_) {
      if (is_equip(item)) {
        item.equip_index_ = static_cast<uint32_t>(info_.equip_items_.size());
        info_.equip_items_.push_back(MakeEquipItem(item));
      }
    }
  }

 private:
  ItemInfo& info_;
  const std::vector<ItemInfoKeyEntry>& info_keys_;
  const std::vector<ItemSpecKeyEntry>& spec_keys_;
  std::vector<uint32_t> seen_info_;
  std::vector<uint32_t> seen_spec_;
  uint32_t stamp_ = 0;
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
        const std::optional<int32_t> id = util::ParseInt32(item.name());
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
  info.LoadItemRewards();
  info.LoadGrowthOptions();
  info.LoadDamageByEquipUpgrade(etc_wz.root()["DamageByEquipUpgrade.img"]);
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
// CItemInfo::EQUIPITEM::TestPetSuitBit 0x5B2590: the suit bitset holds 19 words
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

namespace {

// Additional::ELEMBOOST Init 0x6C64E0: the elemVol letters by element index
constexpr std::string_view kElemBoostLetters = "PIFLSHDUG";

ElemBoostAddition ParseElemBoost(const std::string_view elem_vol) {
  ElemBoostAddition boost;
  if (elem_vol.empty()) {
    return boost;
  }
  const size_t element = kElemBoostLetters.find(elem_vol.front());
  if (element == std::string_view::npos) {
    return boost;
  }
  boost.element = static_cast<int32_t>(element);
  boost.value = util::ParseInt32Prefix(elem_vol.substr(1));
  return boost;
}

struct AdditionConditionBuilder {
  std::vector<EquipAdditionCondition>& conditions;
  std::vector<int32_t>& jobs;
  std::vector<std::pair<size_t, size_t>>& job_ranges;

  // Additional::CONDITION::Load 0x95EEC0. It reads level only, never lv
  std::optional<size_t> Load(const WzProperty block, const int32_t item_id) {
    const WzProperty con = block["con"];
    if (!con.valid()) {
      return std::nullopt;
    }
    EquipAdditionCondition condition;
    condition.level = con.GetInt("level", 0);
    const size_t job_start = jobs.size();
    const WzProperty job_list = con["job"];
    if (const int32_t single = job_list.GetInt(-1); single >= 0) {
      jobs.push_back(single);
    } else if (job_list.valid()) {
      std::array<char, 12> name{};
      for (int32_t index = 0;; ++index) {
        const int32_t job = job_list.GetInt(IndexName(index, name), -1);
        if (job < 0) {
          break;
        }
        jobs.push_back(job);
      }
    }
    job_ranges.emplace_back(job_start, jobs.size() - job_start);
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
    condition.item_quality = con.GetInt("itemQuality", kNoItemQualityCondition);
    if (condition.item_quality >= kNoItemQualityCondition + 1) {
      util::LogError(
          "[Item] {} addition/{} has itemQuality {}, which needs "
          "CItemInfo::CalcEquipItemQuality 0x98D800 (not ported)",
          item_id, block.name(), condition.item_quality);
    }
    conditions.push_back(condition);
    return conditions.size() - 1;
  }
};

// The condition index of each block of one EquipAddition, in member order
struct EquipAdditionConditions {
  std::array<std::optional<size_t>, 7> blocks;
};

}  // namespace

void ItemInfo::LoadEquipAdditions() {
  std::vector<std::pair<size_t, size_t>> job_ranges;
  std::vector<EquipAdditionConditions> condition_indices;
  AdditionConditionBuilder builder{.conditions = addition_conditions_,
                                   .jobs = addition_jobs_,
                                   .job_ranges = job_ranges};
  for (const ItemTemplate& item : items_) {
    const WzProperty info_dir = item.info();
    const WzProperty addition_dir = info_dir["addition"];
    if (addition_dir.valid()) {
      EquipAddition addition;
      addition.item_id = item.item_id();
      EquipAdditionConditions conditions;
      bool any = false;
      if (const WzProperty block = addition_dir["skill"]; block.valid()) {
        addition.skill = SkillAddition{.skill_id = block.GetInt("id", 0),
                                       .level = block.GetInt("level", 0)};
        conditions.blocks[0] = builder.Load(block, item.item_id());
        any = true;
      }
      if (const WzProperty block = addition_dir["mobcategory"]; block.valid()) {
        addition.mob_category =
            MobCategoryAddition{.category = block.GetInt("category", 0),
                                .damage = block.GetInt("damage", 0)};
        conditions.blocks[1] = builder.Load(block, item.item_id());
        any = true;
      }
      if (const WzProperty block = addition_dir["elemboost"]; block.valid()) {
        addition.elem_boost = ParseElemBoost(block["elemVol"].GetString());
        conditions.blocks[2] = builder.Load(block, item.item_id());
        any = true;
      }
      if (const WzProperty block = addition_dir["critical"]; block.valid()) {
        addition.critical =
            CriticalAddition{.prob = block.GetInt("prob", 0),
                             .damage = block.GetInt("damage", 0)};
        conditions.blocks[3] = builder.Load(block, item.item_id());
        any = true;
      }
      if (const WzProperty block = addition_dir["boss"]; block.valid()) {
        addition.boss = BossAddition{.prob = block.GetInt("prob", 0),
                                     .damage = block.GetInt("damage", 0)};
        conditions.blocks[4] = builder.Load(block, item.item_id());
        any = true;
      }
      if (const WzProperty block = addition_dir["statinc"]; block.valid()) {
        StatIncAddition stat_inc;
#define LONEMS_STAT_INC_LOAD(accessor, key) \
  stat_inc.accessor = block.GetInt(key, 0);
        LONEMS_STAT_INC_FIELDS(LONEMS_STAT_INC_LOAD)
#undef LONEMS_STAT_INC_LOAD
        addition.stat_inc = stat_inc;
        conditions.blocks[5] = builder.Load(block, item.item_id());
        any = true;
      }
      if (const WzProperty block = addition_dir["knockback"]; block.valid()) {
        addition.knockback = KnockbackAddition{.prob = block.GetInt("prob", 0)};
        conditions.blocks[6] = builder.Load(block, item.item_id());
        any = true;
      }
      for (const WzProperty block : addition_dir) {
        if (block.name() == "elemBoost") {
          addition.unread_elem_boost = true;
          any = true;
        }
      }
      if (any) {
        equip_additions_.push_back(addition);
        condition_indices.push_back(conditions);
      }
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
        const std::optional<int32_t> pet = util::ParseInt32(name);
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
  equip_additions_.shrink_to_fit();
  variable_stats_.shrink_to_fit();
  for (size_t i = 0; i < addition_conditions_.size(); ++i) {
    addition_conditions_[i].jobs =
        std::span(addition_jobs_)
            .subspan(job_ranges[i].first, job_ranges[i].second);
  }
  const auto condition_at = [&](const std::optional<size_t> index) {
    return index ? &addition_conditions_[*index] : nullptr;
  };
  for (size_t i = 0; i < equip_additions_.size(); ++i) {
    EquipAddition& addition = equip_additions_[i];
    const auto& blocks = condition_indices[i].blocks;
    if (addition.skill) {
      addition.skill->condition = condition_at(blocks[0]);
    }
    if (addition.mob_category) {
      addition.mob_category->condition = condition_at(blocks[1]);
    }
    if (addition.elem_boost) {
      addition.elem_boost->condition = condition_at(blocks[2]);
    }
    if (addition.critical) {
      addition.critical->condition = condition_at(blocks[3]);
    }
    if (addition.boss) {
      addition.boss->condition = condition_at(blocks[4]);
    }
    if (addition.stat_inc) {
      addition.stat_inc->condition = condition_at(blocks[5]);
    }
    if (addition.knockback) {
      addition.knockback->condition = condition_at(blocks[6]);
    }
  }
  std::ranges::sort(pet_equip_suits_, {}, [](const PetEquipSuit& suit) {
    return std::pair(suit.equip_item_id, suit.pet_index);
  });
  pet_equip_suits_.shrink_to_fit();
}

namespace {

// RegisterGrowthOption 0x976DB0: inc<key>, inc<key>Min, inc<key>Max
constexpr std::array<std::string_view, 18> kGrowthStatKeys = {
    "MHP", "MMP", "STR", "DEX", "INT",   "LUK",   "PAD",  "PDD", "MAD",
    "MDD", "AD",  "ACC", "EVA", "Craft", "Speed", "Jump", "BDR", "IMDR"};
// 0x976F59 reads type with this default
constexpr int32_t kDefaultGrowthType = 1;
// 0x977318: a level with a point makes the option this type
constexpr int32_t kPointGrowthType = 2;
// 0x977326: an absent inc key reads -1, which means unset
constexpr int32_t kUnsetGrowthStat = -1;

struct GrowthRange {
  size_t offset = 0;
  size_t count = 0;
};

struct GrowthLevelRanges {
  GrowthRange inc_stats;
  GrowthRange abilities;
};

struct GrowthAbilityRanges {
  GrowthRange skills;
  GrowthRange equipment_skills;
};

struct GrowthOptionRanges {
  GrowthRange pool;
  GrowthRange levels;
};

struct PendingGrowthAbility {
  int32_t level = 0;
  int32_t level_up_type = 0;
  GrowthAbilityRanges ranges;
};

template <typename T>
std::span<const T> GrowthSubspan(const std::vector<T>& values,
                                 const GrowthRange range) {
  return std::span(values).subspan(range.offset, range.count);
}

GrowthRange LoadGrowthSkills(const WzProperty list,
                             std::vector<GrowthSkill>& skills) {
  const size_t offset = skills.size();
  for (const WzProperty row : list) {
    skills.push_back(
        {.skill_id = row.GetInt("id", 0), .level = row.GetInt("level", 0)});
  }
  return {.offset = offset, .count = skills.size() - offset};
}

}  // namespace

void ItemInfo::LoadGrowthOptions() {
  std::vector<GrowthOptionRanges> option_ranges;
  std::vector<GrowthLevelRanges> level_ranges;
  std::vector<GrowthAbilityRanges> ability_ranges;
  std::vector<PendingGrowthAbility> pending;
  std::array<char, 12> name{};
  for (const ItemTemplate& item : items_) {
    if (item.item_id() / 1'000'000 != 1) {
      continue;
    }
    const WzProperty level_dir = item.info()["level"];
    if (!level_dir.valid()) {
      continue;
    }
    GrowthOption option;
    option.item_id = item.item_id();
    option.fix_level = level_dir.GetInt("fixLevel", 0) != 0;
    option.type = level_dir.GetInt("type", kDefaultGrowthType);
    GrowthOptionRanges ranges;
    ranges.levels.offset = growth_levels_.size();
    const WzProperty info_dir = level_dir["info"];
    for (int32_t level = 1;; ++level) {
      const WzProperty row = info_dir[IndexName(level, name)];
      if (!row.valid()) {
        break;
      }
      GrowthLevelInfo info;
      info.exp_rate = row.GetInt("exp", 0);
      info.exp_point = row.GetInt("point", 0);
      info.exp_dec_point = row.GetInt("decPoint", 0);
      if (info.exp_point != 0) {
        option.level_up_by_point = true;
        option.type = kPointGrowthType;
      }
      GrowthLevelRanges level_range;
      level_range.inc_stats.offset = growth_inc_stats_.size();
      for (size_t stat = 0; stat < kGrowthStatKeys.size(); ++stat) {
        const std::string key = std::format("inc{}", kGrowthStatKeys[stat]);
        const int32_t fixed = row.GetInt(key, kUnsetGrowthStat);
        const int32_t min =
            row.GetInt(std::format("{}Min", key), kUnsetGrowthStat);
        const int32_t max =
            row.GetInt(std::format("{}Max", key), kUnsetGrowthStat);
        GrowthIncStat inc{.stat = static_cast<GrowthStat>(stat)};
        if (fixed >= 0) {
          inc.min = fixed;
          inc.max = fixed;
        } else if (min >= 0 && max >= 0) {
          if (max < min) {
            util::LogError(
                "[Item] {} info/level/info/{} {} max {} below min {}",
                item.item_id(), level, key, max, min);
            continue;
          }
          inc.min = min;
          inc.max = max;
        } else {
          continue;
        }
        if (inc.max != 0) {
          growth_inc_stats_.push_back(inc);
        }
      }
      level_range.inc_stats.count =
          growth_inc_stats_.size() - level_range.inc_stats.offset;
      growth_levels_.push_back(info);
      level_ranges.push_back(level_range);
    }
    ranges.levels.count = growth_levels_.size() - ranges.levels.offset;
    const int32_t level_count = static_cast<int32_t>(ranges.levels.count);
    if (level_count == 0 && !option.fix_level) {
      continue;
    }
    ranges.pool.offset = growth_level_up_type_pool_.size();
    pending.clear();
    const WzProperty case_dir = level_dir["case"];
    const auto case_count = static_cast<int32_t>(case_dir.child_count());
    for (int32_t type = 0; type < case_count; ++type) {
      const WzProperty ability_case = case_dir[IndexName(type, name)];
      if (!ability_case.valid()) {
        continue;
      }
      for (int32_t i = ability_case.GetInt("prob", 0); i > 0; --i) {
        growth_level_up_type_pool_.push_back(type);
      }
      for (const WzProperty ability : ability_case) {
        const std::optional<int32_t> level = util::ParseInt32(ability.name());
        if (!level || *level < 1 || *level > level_count) {
          continue;
        }
        pending.push_back(
            {.level = *level,
             .level_up_type = type,
             .ranges = {
                 .skills = LoadGrowthSkills(ability["Skill"], growth_skills_),
                 .equipment_skills = LoadGrowthSkills(ability["EquipmentSkill"],
                                                      growth_skills_)}});
      }
    }
    ranges.pool.count = growth_level_up_type_pool_.size() - ranges.pool.offset;
    std::ranges::sort(pending, {}, [](const PendingGrowthAbility& ability) {
      return std::pair(ability.level, ability.level_up_type);
    });
    for (const PendingGrowthAbility& ability : pending) {
      GrowthRange& abilities =
          level_ranges[ranges.levels.offset +
                       static_cast<size_t>(ability.level - 1)]
              .abilities;
      if (abilities.count == 0) {
        abilities.offset = growth_abilities_.size();
      }
      ++abilities.count;
      growth_abilities_.push_back({.level_up_type = ability.level_up_type,
                                   .skills = {},
                                   .equipment_skills = {}});
      ability_ranges.push_back(ability.ranges);
    }
    growth_options_.push_back(option);
    option_ranges.push_back(ranges);
  }
  growth_options_.shrink_to_fit();
  growth_levels_.shrink_to_fit();
  growth_inc_stats_.shrink_to_fit();
  growth_abilities_.shrink_to_fit();
  growth_skills_.shrink_to_fit();
  growth_level_up_type_pool_.shrink_to_fit();
  for (size_t i = 0; i < growth_abilities_.size(); ++i) {
    growth_abilities_[i].skills =
        GrowthSubspan(growth_skills_, ability_ranges[i].skills);
    growth_abilities_[i].equipment_skills =
        GrowthSubspan(growth_skills_, ability_ranges[i].equipment_skills);
  }
  for (size_t i = 0; i < growth_levels_.size(); ++i) {
    growth_levels_[i].inc_stats =
        GrowthSubspan(growth_inc_stats_, level_ranges[i].inc_stats);
    growth_levels_[i].abilities =
        GrowthSubspan(growth_abilities_, level_ranges[i].abilities);
  }
  for (size_t i = 0; i < growth_options_.size(); ++i) {
    growth_options_[i].level_up_type_pool =
        GrowthSubspan(growth_level_up_type_pool_, option_ranges[i].pool);
    growth_options_[i].levels =
        GrowthSubspan(growth_levels_, option_ranges[i].levels);
  }
}

const GrowthOption* ItemInfo::GetGrowthOption(const int32_t item_id) const {
  return util::FindSorted(growth_options_, item_id, &GrowthOption::item_id);
}

const EquipAddition* ItemInfo::GetEquipAddition(const int32_t item_id) const {
  return util::FindSorted(equip_additions_, item_id, &EquipAddition::item_id);
}

const VariableStat* ItemInfo::GetVariableStat(const int32_t item_id) const {
  return util::FindSorted(variable_stats_, item_id, &VariableStat::item_id);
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

namespace {

// CItemInfo::LoadDamageByEquipUpgrade 0x975B10: type, arg1 .. arg4, default 0
EquipUpgradeFormula ReadEquipUpgradeFormula(const WzProperty block) {
  if (!block.valid()) {
    return {};
  }
  return EquipUpgradeFormula{.type = block.GetInt("type", 0),
                             .arg1 = block.GetInt("arg1", 0),
                             .arg2 = block.GetInt("arg2", 0),
                             .arg3 = block.GetInt("arg3", 0),
                             .arg4 = block.GetInt("arg4", 0)};
}

// CItemInfo::LoadDamageByEquipUpgrade 0x975B10: children 0 .. n - 1, skips a 0
template <typename Visit>
void ForEachListedId(const WzProperty list, Visit visit) {
  std::array<char, 12> buffer{};
  const auto count = static_cast<int32_t>(list.child_count());
  for (int32_t index = 0; index < count; ++index) {
    const int32_t id = list[IndexName(index, buffer)].GetInt(0);
    if (id != 0) {
      visit(id);
    }
  }
}

}  // namespace

void ItemInfo::LoadDamageByEquipUpgrade(
    const WzProperty damage_by_equip_upgrade_img) {
  for (const WzProperty group : damage_by_equip_upgrade_img) {
    if (damage_by_equip_upgrades_.size() == kMaxDamageByEquipUpgradeGroups) {
      util::LogError(
          "[Item] DamageByEquipUpgrade has more than {} groups, {} and the "
          "rest are left out",
          kMaxDamageByEquipUpgradeGroups, group.name());
      break;
    }
    const auto index = static_cast<uint8_t>(damage_by_equip_upgrades_.size());
    damage_by_equip_upgrades_.push_back(DamageByEquipUpgrade{
        .name = group.name(),
        .attack = ReadEquipUpgradeFormula(group["attack"]),
        .defend = ReadEquipUpgradeFormula(group["defend"])});
    ForEachListedId(group["equip"], [&](const int32_t item_id) {
      equip_upgrade_items_.push_back(
          EquipUpgradeItem{.item_id = item_id, .group = index});
    });
    ForEachListedId(group["monster"], [&](const int32_t mob_id) {
      equip_upgrade_mobs_.push_back(
          EquipUpgradeMob{.mob_id = mob_id, .group = index});
    });
  }
  std::ranges::sort(equip_upgrade_items_, {}, [](const EquipUpgradeItem& item) {
    return std::pair(item.item_id, item.group);
  });
  std::ranges::stable_sort(equip_upgrade_mobs_, {}, &EquipUpgradeMob::mob_id);
  // CItemInfo::LoadDamageByEquipUpgrade 0x975B10 throws on a mob in two groups
  const auto [first, last] =
      std::ranges::unique(equip_upgrade_mobs_, {}, &EquipUpgradeMob::mob_id);
  if (first != last) {
    util::LogError(
        "[Item] DamageByEquipUpgrade lists {} mobs in two groups, the first "
        "group is kept",
        last - first);
    equip_upgrade_mobs_.erase(first, last);
  }
  damage_by_equip_upgrades_.shrink_to_fit();
  equip_upgrade_items_.shrink_to_fit();
  equip_upgrade_mobs_.shrink_to_fit();
}

std::optional<uint8_t> ItemInfo::FindDamageByEquipUpgrade(
    const int32_t mob_id) const {
  const auto found = std::ranges::lower_bound(equip_upgrade_mobs_, mob_id, {},
                                              &EquipUpgradeMob::mob_id);
  if (found == equip_upgrade_mobs_.end() || found->mob_id != mob_id) {
    return std::nullopt;
  }
  return found->group;
}

std::span<const EquipUpgradeItem> ItemInfo::GetEquipUpgradeItems(
    const int32_t item_id) const {
  const auto [first, last] = std::ranges::equal_range(
      equip_upgrade_items_, item_id, {}, &EquipUpgradeItem::item_id);
  return {first, last};
}

std::span<const ItemMesoReward> ItemInfo::GetItemMesoRewards(
    const int32_t item_id) const {
  const ItemMesoRewardList* found = util::FindSorted(
      item_meso_reward_lists_, item_id, &ItemMesoRewardList::item_id);
  return found != nullptr ? found->rewards : std::span<const ItemMesoReward>{};
}

std::span<const ItemReward> ItemInfo::GetItemRewards(
    const int32_t item_id) const {
  const auto found = std::ranges::lower_bound(item_reward_lists_, item_id, {},
                                              &ItemRewardList::item_id);
  return found != item_reward_lists_.end() && found->item_id == item_id
             ? found->rewards
             : std::span<const ItemReward>{};
}

void ItemInfo::LoadItemRewards() {
  std::vector<std::pair<size_t, size_t>> ranges;
  std::vector<std::pair<size_t, size_t>> meso_ranges;
  for (const ItemTemplate& item : items_) {
    const WzProperty reward_dir = item.property()["reward"];
    if ((item.item_id() / 10000 != kRewardBoxBundle &&
         item.item_id() != game::item::kMysteryMasteryBook &&
         !game::constants::profession::IsItemPotRewardPouch(item.item_id())) ||
        !reward_dir.valid()) {
      continue;
    }
    const size_t first = item_rewards_.size();
    const size_t first_meso = item_meso_rewards_.size();
    for (const WzProperty line : reward_dir) {
      if (line.GetInt("type", 0) == kItemRewardMesoType) {
        const ItemMesoReward meso{.meso = line.GetInt("meso", 0),
                                  .prob = line.GetInt("prob", 0),
                                  .world_msg = line["worldMsg"].GetString()};
        if (meso.meso <= 0 || meso.prob <= 0) {
          util::LogWarn("[WZ] item {} meso reward {} skipped: {} at prob {}",
                        item.item_id(), line.name(), meso.meso, meso.prob);
          continue;
        }
        item_meso_rewards_.push_back(meso);
        continue;
      }
      const ItemReward reward{.item_id = GetLeadingInt(line["item"]),
                              .count = line.GetInt("count", 1),
                              .prob = line.GetInt("prob", 0),
                              .period = line.GetInt("period", 0),
                              .effect = line["Effect"].GetString(),
                              .variable = line.GetInt("variable", 0)};
      if (reward.item_id > 0 && GetItem(reward.item_id) == nullptr) {
        util::LogInfo(
            "[WZ] item {} reward {} skipped: item {} is not in Item.wz",
            item.item_id(), line.name(), reward.item_id);
        continue;
      }
      if (reward.item_id <= 0 || reward.count <= 0 || reward.prob < 0 ||
          !line["prob"].valid() || reward.period < 0) {
        util::LogWarn(
            "[WZ] item {} reward {} skipped: item {} count {} prob {}",
            item.item_id(), line.name(), reward.item_id, reward.count,
            reward.prob);
        continue;
      }
      if (reward.prob > 0) {
        item_rewards_.push_back(reward);
      }
    }
    if (item_rewards_.size() > first) {
      item_reward_lists_.push_back({.item_id = item.item_id(), .rewards = {}});
      ranges.emplace_back(first, item_rewards_.size() - first);
    }
    if (item_meso_rewards_.size() > first_meso) {
      item_meso_reward_lists_.push_back(
          {.item_id = item.item_id(), .rewards = {}});
      meso_ranges.emplace_back(first_meso,
                               item_meso_rewards_.size() - first_meso);
    }
  }
  item_rewards_.shrink_to_fit();
  item_reward_lists_.shrink_to_fit();
  item_meso_rewards_.shrink_to_fit();
  item_meso_reward_lists_.shrink_to_fit();
  for (size_t i = 0; i < item_reward_lists_.size(); ++i) {
    item_reward_lists_[i].rewards =
        std::span(item_rewards_).subspan(ranges[i].first, ranges[i].second);
  }
  for (size_t i = 0; i < item_meso_reward_lists_.size(); ++i) {
    item_meso_reward_lists_[i].rewards =
        std::span(item_meso_rewards_)
            .subspan(meso_ranges[i].first, meso_ranges[i].second);
  }
  std::ranges::sort(item_reward_lists_, {}, &ItemRewardList::item_id);
  std::ranges::sort(item_meso_reward_lists_, {}, &ItemMesoRewardList::item_id);
}

namespace {

// SETITEMEFFECT holds its stat fields as shorts
int32_t NarrowSetEffectField(const int32_t set_id, const int32_t count,
                             const std::string_view key,
                             const WzProperty effect) {
  const int32_t value = effect.GetInt(key, 0);
  const auto narrowed = static_cast<int16_t>(value);
  if (narrowed != value) {
    util::LogError(
        "[Item] set {} effect {} {} = {} does not fit the "
        "client's short, using {}",
        set_id, count, key, value, narrowed);
  }
  return narrowed;
}

}  // namespace

void ItemInfo::LoadSetItemInfo(WzProperty set_item_info_img) {
  using Range = std::pair<size_t, size_t>;
  std::vector<std::pair<Range, Range>> set_ranges;
  std::vector<Range> part_ranges;
  struct EffectRanges {
    Range options;
    Range skills;
    Range mob_damages;
  };
  std::vector<EffectRanges> effect_ranges;
  for (const WzProperty set : set_item_info_img) {
    const std::optional<int32_t> set_id = util::ParseInt32(set.name());
    if (!set_id) {
      continue;
    }
    const size_t part_start = set_item_parts_.size();
    for (const WzProperty part : set["ItemID"]) {
      const std::optional<int32_t> part_id = util::ParseInt32(part.name());
      if (!part_id) {
        continue;
      }
      const size_t id_start = set_item_ids_.size();
      if (part.type() == WzNodeType::kDirectory) {
        for (const WzProperty item : part) {
          if (util::ParseInt32(item.name())) {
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
      const std::optional<int32_t> count = util::ParseInt32(level.name());
      if (!count) {
        continue;
      }
      SetItemEffect effect;
      effect.count = *count;
#define LONEMS_SET_ITEM_LOAD(accessor, key) \
  effect.accessor = NarrowSetEffectField(*set_id, *count, key, level);
      LONEMS_SET_ITEM_EFFECT_INTS(LONEMS_SET_ITEM_LOAD)
#undef LONEMS_SET_ITEM_LOAD
      effect.property = level;
      const size_t mob_damage_start = set_item_mob_damages_.size();
      for (const WzProperty to_mob : level["OptionToMob"]) {
        const int32_t damage_r = to_mob.GetInt("damR", 0);
        if (damage_r == 0 || to_mob["mobName"].GetString().empty()) {
          continue;
        }
        for (const WzProperty mob : to_mob["mob"]) {
          if (const int32_t mob_id = mob.GetInt(0); mob_id != 0) {
            set_item_mob_damages_.push_back(
                {.mob_id = mob_id, .damage_r = damage_r});
          }
        }
      }
      const size_t option_start = set_item_options_.size();
      for (const WzProperty option : level["Option"]) {
        const std::optional<int32_t> slot = util::ParseInt32(option.name());
        if (!slot || *slot < kSetItemOptionSlotFirst ||
            *slot > kSetItemOptionSlotLast) {
          util::LogError(
              "[Item] set {} effect {} has Option/{}, past the "
              "slots ValidateSkillBonus reads",
              *set_id, *count, option.name());
          continue;
        }
        set_item_options_.push_back({.slot = *slot,
                                     .option = option.GetInt("option", 0),
                                     .level = option.GetInt("level", 0)});
      }
      const size_t skill_start = set_item_active_skills_.size();
      for (const WzProperty skill : level["activeSkill"]) {
        set_item_active_skills_.push_back(
            {.id = skill.GetInt("id", 0), .level = skill.GetInt("level", 0)});
        set_item_active_skill_ids_.push_back(skill.GetInt("id", 0));
      }
      effect_ranges.push_back(
          {.options = {option_start, set_item_options_.size() - option_start},
           .skills = {skill_start,
                      set_item_active_skills_.size() - skill_start},
           .mob_damages = {mob_damage_start,
                           set_item_mob_damages_.size() - mob_damage_start}});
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
  set_item_mob_damages_.shrink_to_fit();
  for (size_t i = 0; i < set_item_effects_.size(); ++i) {
    const EffectRanges& ranges = effect_ranges[i];
    set_item_effects_[i].options =
        std::span(set_item_options_)
            .subspan(ranges.options.first, ranges.options.second);
    set_item_effects_[i].active_skills =
        std::span(set_item_active_skills_)
            .subspan(ranges.skills.first, ranges.skills.second);
    set_item_effects_[i].option_to_mob =
        std::span(set_item_mob_damages_)
            .subspan(ranges.mob_damages.first, ranges.mob_damages.second);
  }
  std::ranges::sort(set_item_active_skill_ids_);
  const auto [unique_end, last] =
      std::ranges::unique(set_item_active_skill_ids_);
  set_item_active_skill_ids_.erase(unique_end, last);
  std::erase(set_item_active_skill_ids_, 0);
  set_item_active_skill_ids_.shrink_to_fit();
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
  return util::FindSorted(set_items_, set_item_id, &SetItemInfo::set_item_id);
}

const ItemTemplate* ItemInfo::GetItem(const int32_t item_id) const {
  return item_index_.Lookup(items_, item_id);
}

void ItemInfo::LoadEquipGenderPairs(const StringInfo& strings) {
  using game::character::Gender;
  using StyleKey =
      std::tuple<std::string_view, int32_t, int32_t, int32_t, int32_t, int32_t,
                 int32_t, int32_t, int32_t, int32_t>;
  std::map<StyleKey, std::array<int32_t, 2>> styles;
  constexpr std::array<std::string_view, 4> kGenderSuffixes = {
      " (M)", " (F)", " for Men", " for Women"};
  for (const auto& equip : equip_items_) {
    const Gender gender = game::character::GetGenderFromId(equip.item_id);
    if (gender == Gender::kNone) {
      continue;
    }
    auto name = strings.GetItemName(equip.item_id);
    for (const auto suffix : kGenderSuffixes) {
      if (name.ends_with(suffix)) {
        name.remove_suffix(suffix.size());
        break;
      }
    }
    const auto* item = GetItem(equip.item_id);
    if (name.empty() || item == nullptr) {
      continue;
    }
    const StyleKey key{name,
                       game::item::ItemSubType(equip.item_id),
                       item->cash(),
                       item->req_level(),
                       item->req_job(),
                       item->set_item_id(),
                       item->trade_block(),
                       item->equip_trade_block(),
                       item->trade_available(),
                       item->only_()};
    auto& id = styles[key].at(gender == Gender::kMale ? 0 : 1);
    id = id == 0 ? equip.item_id : -1;
  }
  equip_gender_pairs_.clear();
  for (const auto& [style, ids] : styles) {
    if (ids.front() > 0 && ids.back() > 0) {
      equip_gender_pairs_.emplace_back(ids.front(), ids.back());
      equip_gender_pairs_.emplace_back(ids.back(), ids.front());
    }
  }
  std::ranges::sort(equip_gender_pairs_);
}

const ItemTemplate* ItemInfo::GetOtherGenderEquip(const int32_t item_id) const {
  const auto* pair = util::FindSorted(equip_gender_pairs_, item_id,
                                      &std::pair<int32_t, int32_t>::first);
  return pair != nullptr ? GetItem(pair->second) : nullptr;
}

const ItemInfo& ItemInfo::Get() { return GameData::Get().item_info(); }

}  // namespace lonems::wz

#include "wz/item_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "util/ascii.h"
#include "util/log.h"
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

constexpr uint8_t kCatNone = 0;
constexpr uint8_t kCatConsume = 1;
constexpr uint8_t kCatInstall = 2;
constexpr uint8_t kCatEtc = 3;
constexpr uint8_t kCatCash = 4;
constexpr uint8_t kCatSpecial = 5;
constexpr uint8_t kCatPet = 6;
constexpr uint8_t kCatFace = 7;
constexpr uint8_t kCatHair = 8;
constexpr uint8_t kCatFamiliar = 9;
constexpr uint8_t kCatCap = 10;
constexpr uint8_t kCatAccessory = 11;
constexpr uint8_t kCatCoat = 12;
constexpr uint8_t kCatLongcoat = 13;
constexpr uint8_t kCatPants = 14;
constexpr uint8_t kCatShoes = 15;
constexpr uint8_t kCatGlove = 16;
constexpr uint8_t kCatShield = 17;
constexpr uint8_t kCatCape = 18;
constexpr uint8_t kCatRing = 19;
constexpr uint8_t kCatMonsterBook = 20;
constexpr uint8_t kCatTotem = 21;
constexpr uint8_t kCatBits = 22;
constexpr uint8_t kCatMechanic = 23;
constexpr uint8_t kCatAndroid = 24;
constexpr uint8_t kCatWeapon = 25;
constexpr uint8_t kCatPetEquip = 26;
constexpr uint8_t kCatMonsterBattle = 27;
constexpr uint8_t kCatDragon = 28;
constexpr uint8_t kCatTamingMob = 29;

static_assert(detail::kItemCategoryNames[kCatConsume] == "Consume");
static_assert(detail::kItemCategoryNames[kCatPet] == "Pet");
static_assert(detail::kItemCategoryNames[kCatWeapon] == "Weapon");
static_assert(detail::kItemCategoryNames[kCatTamingMob] == "TamingMob");

// The client reads bundled items from Item/<folder>/<id / 10000>.img/<id>,
// picking the folder from the item type (id / 1000000)
uint8_t BundleCategory(const int32_t item_id) {
  switch (item_id / 1000000) {
    case 2:
      return kCatConsume;
    case 3:
      return kCatInstall;
    case 4:
      return kCatEtc;
    case 5:
      return kCatCash;
    case 9:
      return kCatSpecial;
    default:
      return kCatNone;
  }
}

// The Character.wz folder the client reads an equip from, by id / 10000
uint8_t EquipCategory(const int32_t item_id) {
  const int32_t prefix = item_id / 10000;
  if (prefix == 2) {
    return kCatFace;
  }
  if (prefix == 3) {
    return kCatHair;
  }
  if (prefix == 996) {
    return kCatFamiliar;
  }
  if (prefix == 100) {
    return kCatCap;
  }
  if ((prefix >= 101 && prefix <= 103) ||
      (prefix >= 112 && prefix <= 119 && prefix != 117)) {
    return kCatAccessory;
  }
  switch (prefix) {
    case 104:
      return kCatCoat;
    case 105:
      return kCatLongcoat;
    case 106:
      return kCatPants;
    case 107:
      return kCatShoes;
    case 108:
      return kCatGlove;
    case 109:
      return kCatShield;
    case 110:
      return kCatCape;
    case 111:
      return kCatRing;
    case 117:
      return kCatMonsterBook;
    case 120:
      return kCatTotem;
    case 168:
      return kCatBits;
    default:
      break;
  }
  if (prefix >= 161 && prefix <= 165) {
    return kCatMechanic;
  }
  if (prefix == 166 || prefix == 167) {
    return kCatAndroid;
  }
  if (prefix >= 121 && prefix <= 170) {
    return kCatWeapon;
  }
  if (prefix >= 180 && prefix <= 183) {
    return kCatPetEquip;
  }
  if (prefix >= 184 && prefix <= 189) {
    return kCatMonsterBattle;
  }
  if (prefix >= 194 && prefix <= 197) {
    return kCatDragon;
  }
  if (prefix >= 190 && prefix <= 199) {
    return kCatTamingMob;
  }
  return kCatNone;
}

// RegisterEquipItemInfo 0x979D20: pet equips whose image lists the pets
constexpr int32_t kPetEquipCategory = 180;
constexpr int32_t kPetEquipSuitIndexLimit = 100;
constexpr int32_t kPetEquipSuitRangeBase = 1'800'000;
constexpr int32_t kPetEquipSuitRangeFirst = 2300;
constexpr int32_t kPetEquipSuitRangeEnd = 3000;
constexpr int32_t kPetItemCategory = 500;
// sub_5B2590: the suit bitset holds 19 words
constexpr int32_t kPetEquipSuitBits = 608;
// CItemInfo::RegisterEquipItemInfo 0x979D20 reads at most 3 info/option nodes
constexpr uint32_t kMaxFixedOptions = 3;
// spec/con type: 0 is a field range (sMap, eMap)
constexpr int32_t kSpecConditionFieldRange = 0;
// spec/reward/type 1 gives meso, type 0 has no traced effect
constexpr int32_t kFamiliarRewardMeso = 1;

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

enum class InfoKind : uint8_t {
  kInt,
  kDouble,
  kString,
  kLevelIntAndDir,
  kRandEffect,
  kEpic,
  kOption,
  kFixedOptionLevel,
  kAddition,
  kVariableStat,
};

struct InfoDispatch {
  std::string_view key;
  uint16_t field = 0;
  uint16_t bit = 0;
  InfoKind kind = InfoKind::kInt;
};

enum class SpecKind : uint8_t {
  kInt,
  kString,
  kReward,
  kFamiliar,
};

struct SpecDispatch {
  std::string_view key;
  uint16_t field = 0;
  uint16_t bit = 0;
  SpecKind kind = SpecKind::kInt;
};

template <typename Entry, size_t N>
consteval std::array<Entry, N> SortDispatch(std::array<Entry, N> entries) {
  for (size_t i = 1; i < N; ++i) {
    const Entry current = entries[i];
    size_t j = i;
    while (j > 0 && current.key < entries[j - 1].key) {
      entries[j] = entries[j - 1];
      --j;
    }
    entries[j] = current;
  }
  for (size_t i = 0; i < N; ++i) {
    entries[i].bit = static_cast<uint16_t>(i);
    if (i > 0 && entries[i - 1].key == entries[i].key) {
      throw std::logic_error("duplicate item dispatch key");
    }
  }
  return entries;
}

#define LONEMS_INFO_INT_ENTRY(name, accessor, key_str)                         \
  InfoDispatch{                                                                \
      .key = key_str,                                                          \
      .field = static_cast<uint16_t>(ItemInfoInt::name),                       \
      .kind = ItemInfoInt::name == ItemInfoInt::kLevel                         \
                  ? InfoKind::kLevelIntAndDir                                  \
                  : InfoKind::kInt,                                            \
  },
#define LONEMS_INFO_DOUBLE_ENTRY(name, accessor, key_str)                      \
  InfoDispatch{                                                                \
      .key = key_str,                                                          \
      .field = static_cast<uint16_t>(ItemInfoDouble::name),                    \
      .kind = InfoKind::kDouble,                                               \
  },
#define LONEMS_INFO_STRING_ENTRY(name, accessor, key_str)                      \
  InfoDispatch{                                                                \
      .key = key_str,                                                          \
      .field = static_cast<uint16_t>(ItemInfoString::name),                    \
      .kind = InfoKind::kString,                                               \
  },

constexpr auto kInfoDispatch = SortDispatch(std::to_array<InfoDispatch>({
    LONEMS_ITEM_INFO_INTS(LONEMS_INFO_INT_ENTRY)
    LONEMS_ITEM_INFO_DOUBLES(LONEMS_INFO_DOUBLE_ENTRY)
    LONEMS_ITEM_INFO_STRINGS(LONEMS_INFO_STRING_ENTRY)
    {.key = "randEffect", .kind = InfoKind::kRandEffect},
    {.key = "epic", .kind = InfoKind::kEpic},
    {.key = "option", .kind = InfoKind::kOption},
    {.key = "fixedOptionLevel", .kind = InfoKind::kFixedOptionLevel},
    {.key = "addition", .kind = InfoKind::kAddition},
    {.key = "variableStat", .kind = InfoKind::kVariableStat},
}));
constexpr size_t kInfoSeenWords = (kInfoDispatch.size() + 63U) / 64U;

#undef LONEMS_INFO_INT_ENTRY
#undef LONEMS_INFO_DOUBLE_ENTRY
#undef LONEMS_INFO_STRING_ENTRY

#define LONEMS_SPEC_INT_ENTRY(name, accessor, key_str)                         \
  SpecDispatch{                                                                \
      .key = key_str,                                                          \
      .field = static_cast<uint16_t>(ItemSpecInt::name),                       \
      .kind = SpecKind::kInt,                                                  \
  },
#define LONEMS_SPEC_STRING_ENTRY(name, accessor, key_str)                      \
  SpecDispatch{                                                                \
      .key = key_str,                                                          \
      .field = static_cast<uint16_t>(ItemSpecString::name),                    \
      .kind = SpecKind::kString,                                               \
  },

constexpr auto kSpecDispatch = SortDispatch(std::to_array<SpecDispatch>({
    LONEMS_ITEM_SPEC_INTS(LONEMS_SPEC_INT_ENTRY)
    LONEMS_ITEM_SPEC_STRINGS(LONEMS_SPEC_STRING_ENTRY)
    {.key = "reward", .kind = SpecKind::kReward},
    {.key = "familiar", .kind = SpecKind::kFamiliar},
}));
constexpr size_t kSpecSeenWords = (kSpecDispatch.size() + 63U) / 64U;

#undef LONEMS_SPEC_INT_ENTRY
#undef LONEMS_SPEC_STRING_ENTRY

template <typename Entry, size_t N>
const Entry* FindDispatch(const std::array<Entry, N>& table,
                          const std::string_view key) noexcept {
  size_t lo = 0;
  size_t hi = N;
  while (lo < hi) {
    const size_t mid = lo + ((hi - lo) >> 1U);
    if (table[mid].key < key) {
      lo = mid + 1U;
    } else {
      hi = mid;
    }
  }
  return lo < N && table[lo].key == key ? &table[lo] : nullptr;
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

// Sorts one item's sparse values by field
template <typename Field, typename Value>
void SortSlice(std::vector<Field>& keys, std::vector<Value>& values,
               const size_t first) {
  for (size_t i = first + 1; i < keys.size(); ++i) {
    const Field key = keys[i];
    const Value value = values[i];
    size_t j = i;
    while (j > first && key < keys[j - 1]) {
      keys[j] = keys[j - 1];
      values[j] = values[j - 1];
      --j;
    }
    keys[j] = key;
    values[j] = value;
  }
}

template <typename T>
std::span<const T> FindSpanRange(
    const std::span<const detail::ItemSpanRange> ranges,
    const std::span<const T> values, const int32_t item_id) noexcept {
  const auto found = std::ranges::lower_bound(
      ranges, item_id, {}, &detail::ItemSpanRange::item_id);
  if (found == ranges.end() || found->item_id != item_id) {
    return {};
  }
  return values.subspan(found->offset, found->count);
}

// An item's type is id / 1000000, and 1 is an equip
constexpr int32_t kItemTypeDivisor = 1'000'000;
constexpr int32_t kEquipItemType = 1;

template <typename To, typename From>
To CheckedNarrow(const From value, const char* what) {
  if (!std::in_range<To>(value)) {
    throw std::runtime_error(
        std::format("ItemInfo {} overflowed narrowed width ({})", what, value));
  }
  return static_cast<To>(value);
}

template <typename Entry>
void BuildIdHash(const std::span<const Entry> entries,
                 std::vector<uint16_t>& table, size_t& mask, uint8_t& shift,
                 const char* what) {
  if (entries.empty()) {
    return;
  }
  if (entries.size() >= std::numeric_limits<uint16_t>::max()) {
    throw std::runtime_error(
        std::format("ItemInfo {} count overflowed uint16 hash index", what));
  }
  size_t cap = 16;
  uint8_t log2_cap = 4;
  while (cap < entries.size() * 4) {
    cap <<= 1;
    ++log2_cap;
  }
  table.assign(cap, 0);
  mask = cap - 1;
  shift = static_cast<uint8_t>(32U - log2_cap);
  for (size_t i = 0; i < entries.size(); ++i) {
    size_t slot =
        (static_cast<uint32_t>(entries[i].item_id) * 0x9E3779B1U) >> shift;
    while (table[slot] != 0) {
      slot = (slot + 1U) & mask;
    }
    table[slot] = static_cast<uint16_t>(i + 1U);
  }
}

}  // namespace

struct ItemInfo::PendingAdditionNodes {
  int32_t item_id = 0;
  WzProperty item_node;
  WzProperty addition_dir;
  WzProperty variable_dir;
};

struct ItemInfo::PendingGrowthNode {
  int32_t item_id = 0;
  WzProperty level_dir;
};

std::span<const ItemEpicSkill> ItemTemplate::epic_skills() const noexcept {
  if (storage_ == nullptr) {
    return {};
  }
  return FindSpanRange<ItemEpicSkill>(storage_->epic_skill_ranges,
                                      storage_->epic_skills, item_id_);
}

std::span<const ItemSpecCondition> ItemTemplate::spec_conditions()
    const noexcept {
  if (storage_ == nullptr) {
    return {};
  }
  return FindSpanRange<ItemSpecCondition>(storage_->spec_condition_ranges,
                                          storage_->spec_conditions, item_id_);
}

const ItemFamiliarPassiveSpec* ItemInfo::GetFamiliarPassiveSpec(
    const int32_t item_id) const noexcept {
  if (storage_ == nullptr) {
    return nullptr;
  }
  const auto& specs = storage_->familiar_passive_specs;
  const auto found = std::ranges::lower_bound(
      specs, item_id, {}, &ItemFamiliarPassiveSpec::item_id);
  return found != specs.end() && found->item_id == item_id ? &*found : nullptr;
}

EquipItem MakeEquipItem(const ItemTemplate& item) {
  return {
      .item_id = item.item_id(),
      .durability = item.durability(),
      .android_key = item.android_key(),
      .req_level = CheckedNarrow<int16_t>(item.req_level(), "req_level"),
      .req_str = CheckedNarrow<int16_t>(item.req_str(), "req_str"),
      .req_dex = CheckedNarrow<int16_t>(item.req_dex(), "req_dex"),
      .req_int = CheckedNarrow<int16_t>(item.req_int(), "req_int"),
      .req_luk = CheckedNarrow<int16_t>(item.req_luk(), "req_luk"),
      .req_pop = CheckedNarrow<int16_t>(item.req_pop(), "req_pop"),
      .req_job = CheckedNarrow<int16_t>(item.req_job(), "req_job"),
      .req_job2 = CheckedNarrow<int16_t>(item.req_job2(), "req_job2"),
      .req_spec_job =
          CheckedNarrow<int16_t>(item.req_spec_job(), "req_spec_job"),
      .set_item_id = CheckedNarrow<int16_t>(item.set_item_id(), "set_item_id"),
      .req_race = CheckedNarrow<uint8_t>(item.req_race(), "req_race"),
      .reduce_req = CheckedNarrow<uint8_t>(item.reduce_req(), "reduce_req"),
      .cube_ex_base_option_level = CheckedNarrow<uint8_t>(
          item.cube_ex_base_option_level(), "cube_ex_base_option_level"),
      .grade = CheckedNarrow<int8_t>(item.grade(), "grade"),
      .joker_to_set_item =
          CheckedNarrow<int8_t>(item.joker_to_set_item(), "joker_to_set_item"),
      .no_potential_fieldtype = CheckedNarrow<int8_t>(
          item.no_potential_fieldtype(), "no_potential_fieldtype"),
      .inc_mh_pr = CheckedNarrow<int8_t>(item.inc_mh_pr(), "inc_mh_pr"),
      .inc_mm_pr = CheckedNarrow<int8_t>(item.inc_mm_pr(), "inc_mm_pr"),
      .cash = item.cash() != 0,
      .has_no_potential_fieldtype =
          item.info_ints().Has(ItemInfoInt::kNoPotentialFieldtype),
  };
}

class ItemInfo::Builder {
 public:
  explicit Builder(ItemInfo& info)
      : info_(info), storage_(*info.storage_) {}

  void Add(const int32_t item_id, const uint8_t category, WzProperty node) {
    ItemTemplate item;
    item.storage_ = &storage_;
    item.item_id_ = item_id;
    item.category_ = category;

    const bool is_equip = item_id / kItemTypeDivisor == kEquipItemType;
    const size_t info_int = storage_.info_int_keys.size();
    const size_t info_double = storage_.info_double_keys.size();
    const size_t info_string = storage_.info_string_keys.size();

    WzProperty addition_dir;
    WzProperty variable_dir;
    WzProperty level_dir;
    WzProperty option_dir;
    int32_t fixed_option_level = 0;

    std::array<uint64_t, kInfoSeenWords> seen_info{};
    const WzProperty info_dir = node["info"];
    for (const WzProperty raw : info_dir) {
      const InfoDispatch* d = FindDispatch(kInfoDispatch, raw.name());
      if (d == nullptr) {
        continue;
      }
      const uint64_t mask = uint64_t{1} << (d->bit & 63U);
      uint64_t& word = seen_info[d->bit >> 6U];
      if ((word & mask) != 0U) {
        continue;
      }
      word |= mask;

      switch (d->kind) {
        case InfoKind::kLevelIntAndDir:
          level_dir = raw;
          [[fallthrough]];
        case InfoKind::kInt:
          if (IsNumberNode(raw)) {
            const auto field = static_cast<ItemInfoInt>(d->field);
            const int32_t value = raw.GetInt(0);
            storage_.info_int_keys.push_back(field);
            storage_.info_int_values.push_back(value);
            if (field == ItemInfoInt::kSlotMax) {
              item.slot_max_ = CheckedNarrow<int16_t>(value, "slot_max");
            } else if (field == ItemInfoInt::kPrice) {
              item.price_ = value;
            }
          }
          break;
        case InfoKind::kDouble:
          if (IsNumberNode(raw)) {
            storage_.info_double_keys.push_back(
                static_cast<ItemInfoDouble>(d->field));
            storage_.info_double_values.push_back(raw.GetDouble(0));
          }
          break;
        case InfoKind::kString:
          if (IsStringNode(raw)) {
            storage_.info_string_keys.push_back(
                static_cast<ItemInfoString>(d->field));
            storage_.info_string_values.push_back(
                WzInternedString::FromPackageString(raw.GetString()));
          }
          break;
        case InfoKind::kRandEffect: {
          int32_t count = 0;
          std::array<char, 12> name{};
          while (raw[IndexName(count, name)]) {
            ++count;
          }
          item.rand_effect_count_ =
              CheckedNarrow<uint8_t>(count, "rand_effect_count");
          break;
        }
        case InfoKind::kEpic: {
          const size_t first = storage_.epic_skills.size();
          for (const WzProperty skill : raw["Skill"]) {
            storage_.epic_skills.push_back({.skill_id = skill.GetInt("id", 0),
                                            .level = skill.GetInt("level", 0)});
          }
          if (storage_.epic_skills.size() > first) {
            storage_.epic_skill_ranges.push_back(
                {.item_id = item_id,
                 .offset = static_cast<uint32_t>(first),
                 .count =
                     static_cast<uint32_t>(storage_.epic_skills.size() - first)});
          }
          break;
        }
        case InfoKind::kOption:
          option_dir = raw;
          break;
        case InfoKind::kFixedOptionLevel:
          fixed_option_level = raw.GetInt(0);
          break;
        case InfoKind::kAddition:
          addition_dir = raw;
          break;
        case InfoKind::kVariableStat:
          variable_dir = raw;
          break;
      }
    }
    // CItemInfo::GetSlotIncDelta 0x953C40 reads it beside info, not in it
    if (const WzProperty delta = node["delta"];
        IsNumberNode(delta) &&
        !std::ranges::contains(
            std::span(storage_.info_int_keys).subspan(info_int),
            ItemInfoInt::kDelta)) {
      storage_.info_int_keys.push_back(ItemInfoInt::kDelta);
      storage_.info_int_values.push_back(delta.GetInt(0));
    }

    const size_t spec_int = storage_.spec_int_keys.size();
    const size_t spec_string = storage_.spec_string_keys.size();
    const size_t spec_cond_first = storage_.spec_conditions.size();
    WzProperty reward_dir;
    WzProperty familiar_dir;

    std::array<uint64_t, kSpecSeenWords> seen_spec{};
    const WzProperty spec_dir = node["spec"];
    for (const WzProperty raw : spec_dir) {
      if (raw.type() == WzNodeType::kDirectory) {
        if (raw.name() != "con") {
          storage_.spec_conditions.push_back(
              {.unmapped_key = raw.name(), .first_field = 0, .last_field = 0});
        } else {
          for (const WzProperty condition : raw) {
            if (condition.GetInt("type", -1) != kSpecConditionFieldRange) {
              storage_.spec_conditions.push_back(
                  {.unmapped_key = "con", .first_field = 0, .last_field = 0});
            } else {
              const int32_t first = condition.GetInt("sMap", 0);
              storage_.spec_conditions.push_back(
                  {.unmapped_key = {},
                   .first_field = first,
                   .last_field = condition.GetInt("eMap", first)});
            }
          }
        }
      }
      const SpecDispatch* d = FindDispatch(kSpecDispatch, raw.name());
      if (d == nullptr) {
        continue;
      }
      const uint64_t mask = uint64_t{1} << (d->bit & 63U);
      uint64_t& word = seen_spec[d->bit >> 6U];
      if ((word & mask) != 0U) {
        continue;
      }
      word |= mask;

      switch (d->kind) {
        case SpecKind::kInt:
          if (IsNumberNode(raw)) {
            storage_.spec_int_keys.push_back(static_cast<ItemSpecInt>(d->field));
            storage_.spec_int_values.push_back(raw.GetInt(0));
          }
          break;
        case SpecKind::kString:
          if (IsStringNode(raw)) {
            storage_.spec_string_keys.push_back(
                static_cast<ItemSpecString>(d->field));
            storage_.spec_string_values.push_back(
                WzInternedString::FromPackageString(raw.GetString()));
          }
          break;
        case SpecKind::kReward:
          reward_dir = raw;
          break;
        case SpecKind::kFamiliar:
          familiar_dir = raw;
          break;
      }
    }
    if (storage_.spec_conditions.size() > spec_cond_first) {
      storage_.spec_condition_ranges.push_back(
          {.item_id = item_id,
           .offset = static_cast<uint32_t>(spec_cond_first),
           .count = static_cast<uint32_t>(storage_.spec_conditions.size() -
                                          spec_cond_first)});
    }
    if (reward_dir.valid() || familiar_dir.valid()) {
      const size_t target_first = storage_.familiar_fatigue_targets.size();
      for (const WzProperty target : familiar_dir["targetList"]) {
        storage_.familiar_fatigue_targets.push_back(
            static_cast<uint32_t>(target.GetInt(0)));
      }
      pending_familiar_passives_.push_back(
          {.item_id = item_id,
           .reward_meso = reward_dir.GetInt("type", 0) == kFamiliarRewardMeso
                              ? reward_dir.GetInt("meso", 0)
                              : 0,
           .dec_fatigue = familiar_dir.GetInt("decFatigue", 0),
           .target_offset = static_cast<uint32_t>(target_first),
           .target_count = static_cast<uint32_t>(
               storage_.familiar_fatigue_targets.size() - target_first)});
    }
    if (is_equip && (option_dir.valid() || fixed_option_level != 0)) {
      PendingFixedOption pending{.item_id = item_id,
                                 .fixed_option_level = fixed_option_level};
      pending.count = std::min(option_dir.child_count(), kMaxFixedOptions);
      std::array<char, 12> name{};
      for (uint32_t i = 0; i < pending.count; ++i) {
        const WzProperty fixed =
            option_dir[IndexName(static_cast<int32_t>(i), name)];
        pending.options[i] = {.option = fixed.GetInt("option", 0),
                              .level = fixed.GetInt("level", 0)};
      }
      pending_fixed_options_.push_back(pending);
    }
    const bool has_suits = HasPetEquipSuits(item_id);
    if (addition_dir.valid() || variable_dir.valid() || has_suits) {
      pending_additions_.push_back(
          {.item_id = item_id,
           .item_node = has_suits ? node : WzProperty{},
           .addition_dir = addition_dir,
           .variable_dir = variable_dir});
    }
    if (is_equip && level_dir.valid()) {
      pending_growth_.push_back({.item_id = item_id, .level_dir = level_dir});
    }

    SortSlice(storage_.info_int_keys, storage_.info_int_values, info_int);
    SortSlice(storage_.info_double_keys, storage_.info_double_values,
              info_double);
    SortSlice(storage_.info_string_keys, storage_.info_string_values,
              info_string);
    SortSlice(storage_.spec_int_keys, storage_.spec_int_values, spec_int);
    SortSlice(storage_.spec_string_keys, storage_.spec_string_values,
              spec_string);

    item.info_int_offset_ = CheckedNarrow<uint32_t>(info_int, "info_int_off");
    item.info_int_count_ = CheckedNarrow<uint8_t>(
        storage_.info_int_keys.size() - info_int, "info_int_count");
    item.info_double_offset_ =
        CheckedNarrow<uint16_t>(info_double, "info_double_off");
    item.info_double_count_ = CheckedNarrow<uint8_t>(
        storage_.info_double_keys.size() - info_double, "info_double_count");
    item.info_string_offset_ =
        CheckedNarrow<uint16_t>(info_string, "info_string_off");
    item.info_string_count_ = CheckedNarrow<uint8_t>(
        storage_.info_string_keys.size() - info_string, "info_string_count");
    item.spec_int_offset_ = CheckedNarrow<uint16_t>(spec_int, "spec_int_off");
    item.spec_int_count_ = CheckedNarrow<uint8_t>(
        storage_.spec_int_keys.size() - spec_int, "spec_int_count");
    item.spec_string_offset_ =
        CheckedNarrow<uint16_t>(spec_string, "spec_string_off");
    item.spec_string_count_ = CheckedNarrow<uint8_t>(
        storage_.spec_string_keys.size() - spec_string, "spec_string_count");

    info_.items_.push_back(item);
  }

  void Finalize() {
    info_.items_.shrink_to_fit();
    storage_.info_int_keys.shrink_to_fit();
    storage_.info_int_values.shrink_to_fit();
    storage_.info_double_keys.shrink_to_fit();
    storage_.info_double_values.shrink_to_fit();
    storage_.info_string_keys.shrink_to_fit();
    storage_.info_string_values.shrink_to_fit();
    storage_.spec_int_keys.shrink_to_fit();
    storage_.spec_int_values.shrink_to_fit();
    storage_.spec_string_keys.shrink_to_fit();
    storage_.spec_string_values.shrink_to_fit();

    std::ranges::sort(storage_.epic_skill_ranges, {},
                      &detail::ItemSpanRange::item_id);
    storage_.epic_skills.shrink_to_fit();
    storage_.epic_skill_ranges.shrink_to_fit();

    std::ranges::sort(storage_.spec_condition_ranges, {},
                      &detail::ItemSpanRange::item_id);
    storage_.spec_conditions.shrink_to_fit();
    storage_.spec_condition_ranges.shrink_to_fit();

    storage_.familiar_fatigue_targets.shrink_to_fit();
    std::ranges::sort(pending_familiar_passives_, {},
                      &PendingFamiliarPassive::item_id);
    storage_.familiar_passive_specs.reserve(pending_familiar_passives_.size());
    for (const PendingFamiliarPassive& passive : pending_familiar_passives_) {
      storage_.familiar_passive_specs.push_back(
          {.item_id = passive.item_id,
           .reward_meso = passive.reward_meso,
           .dec_fatigue = passive.dec_fatigue,
           .fatigue_targets =
               std::span(storage_.familiar_fatigue_targets)
                   .subspan(passive.target_offset, passive.target_count)});
    }
    storage_.familiar_passive_specs.shrink_to_fit();

    std::ranges::sort(pending_fixed_options_, {}, &PendingFixedOption::item_id);
    size_t total_fixed = 0;
    for (const PendingFixedOption& entry : pending_fixed_options_) {
      total_fixed += entry.count;
    }
    storage_.fixed_options.reserve(total_fixed);
    storage_.equip_fixed_options.reserve(pending_fixed_options_.size());
    for (const PendingFixedOption& entry : pending_fixed_options_) {
      const size_t first = storage_.fixed_options.size();
      for (uint32_t i = 0; i < entry.count; ++i) {
        storage_.fixed_options.push_back(entry.options[i]);
      }
      storage_.equip_fixed_options.push_back(
          {.item_id = entry.item_id,
           .fixed_option_level = entry.fixed_option_level,
           .fixed_options =
               std::span(storage_.fixed_options).subspan(first, entry.count)});
    }

    std::ranges::sort(info_.items_, {}, &ItemTemplate::item_id_);
    for (size_t i = 0; i + 1 < info_.items_.size(); ++i) {
      if (info_.items_[i].item_id_ == info_.items_[i + 1].item_id_) {
        throw std::runtime_error(std::format(
            "item {} appears in both {} and {}", info_.items_[i].item_id_,
            info_.items_[i].category(), info_.items_[i + 1].category()));
      }
    }
    if (!info_.items_.empty()) {
      if (info_.items_.size() >= kEmptyHashSlot) {
        throw std::runtime_error(
            "ItemInfo item count overflowed uint16 hash index");
      }
      size_t cap = 16;
      uint8_t log2_cap = 4;
      while (cap < info_.items_.size() * 2) {
        cap <<= 1;
        ++log2_cap;
      }
      info_.item_hash_.assign(cap, kEmptyHashSlot);
      info_.item_hash_mask_ = cap - 1;
      info_.item_hash_shift_ = static_cast<uint8_t>(32U - log2_cap);
      for (size_t i = 0; i < info_.items_.size(); ++i) {
        size_t slot = (static_cast<uint32_t>(info_.items_[i].item_id_) *
                       0x9E3779B1U) >>
                      info_.item_hash_shift_;
        while (info_.item_hash_[slot] != kEmptyHashSlot) {
          slot = (slot + 1) & info_.item_hash_mask_;
        }
        info_.item_hash_[slot] = static_cast<uint16_t>(i);
      }
    }

    const auto is_equip = [](const ItemTemplate& item) {
      return item.item_id_ / kItemTypeDivisor == kEquipItemType;
    };
    const auto equip_count =
        static_cast<size_t>(std::ranges::count_if(info_.items_, is_equip));
    if (equip_count >= detail::kNoEquipIndex) {
      throw std::runtime_error(
          "ItemInfo equip count overflowed uint16 equip_index");
    }
    storage_.equip_items.reserve(equip_count);
    for (ItemTemplate& item : info_.items_) {
      if (is_equip(item)) {
        storage_.equip_items.push_back(MakeEquipItem(item));
        item.equip_index_ =
            static_cast<uint16_t>(storage_.equip_items.size() - 1);
      }
    }
    storage_.equip_items.shrink_to_fit();

    std::ranges::sort(pending_additions_, {}, &PendingAdditionNodes::item_id);
    std::ranges::sort(pending_growth_, {}, &PendingGrowthNode::item_id);
  }

  [[nodiscard]] std::span<const PendingAdditionNodes> pending_additions()
      const noexcept {
    return pending_additions_;
  }
  [[nodiscard]] std::span<const PendingGrowthNode> pending_growth()
      const noexcept {
    return pending_growth_;
  }

 private:
  struct PendingFixedOption {
    int32_t item_id = 0;
    int32_t fixed_option_level = 0;
    uint32_t count = 0;
    std::array<ItemFixedOption, kMaxFixedOptions> options{};
  };

  struct PendingFamiliarPassive {
    int32_t item_id = 0;
    int32_t reward_meso = 0;
    int32_t dec_fatigue = 0;
    uint32_t target_offset = 0;
    uint32_t target_count = 0;
  };

  ItemInfo& info_;
  detail::ItemStorage& storage_;
  std::vector<PendingFixedOption> pending_fixed_options_;
  std::vector<PendingFamiliarPassive> pending_familiar_passives_;
  std::vector<PendingAdditionNodes> pending_additions_;
  std::vector<PendingGrowthNode> pending_growth_;
};

ItemInfo ItemInfo::Load(const WzPackage& item_wz, const WzPackage& character_wz,
                        const WzPackage& etc_wz) {
  ItemInfo info;
  info.storage_ = std::make_unique<detail::ItemStorage>();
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
          builder.Add(*id, kCatPet, image);
        }
        continue;
      }
      const std::optional<int32_t> bundle = ParseImageId(image.name());
      if (!bundle) {
        continue;
      }
      for (const WzProperty item : image) {
        const std::optional<int32_t> id = ParseId(item.name());
        if (!id || *id / 10000 != *bundle) {
          continue;
        }
        const uint8_t cat = BundleCategory(*id);
        if (cat != kCatNone && detail::kItemCategoryNames[cat] == folder.name()) {
          builder.Add(*id, cat, item);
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
      if (!id) {
        continue;
      }
      const uint8_t cat = EquipCategory(*id);
      if (cat != kCatNone && detail::kItemCategoryNames[cat] == folder.name()) {
        builder.Add(*id, cat, image);
      }
    }
  }
  builder.Finalize();
  info.LoadSetItemInfo(etc_wz.root()["SetItemInfo.img"]);
  info.LoadEquipAdditions(builder.pending_additions());
  info.LoadGrowthOptions(builder.pending_growth());
  info.LoadDamageByEquipUpgrade(etc_wz.root()["DamageByEquipUpgrade.img"]);
  return info;
}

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
  const std::string_view digits = elem_vol.substr(1);
  int32_t value = 0;
  std::from_chars(digits.data(), digits.data() + digits.size(), value);
  boost.value = value;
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

void ItemInfo::LoadEquipAdditions(
    const std::span<const PendingAdditionNodes> nodes) {
  std::vector<std::pair<size_t, size_t>> job_ranges;
  std::vector<EquipAdditionConditions> condition_indices;
  AdditionConditionBuilder builder{.conditions = addition_conditions_,
                                   .jobs = addition_jobs_,
                                   .job_ranges = job_ranges};
  for (const PendingAdditionNodes& pending : nodes) {
    const int32_t item_id = pending.item_id;
    const WzProperty addition_dir = pending.addition_dir;
    if (addition_dir.valid()) {
      EquipAddition addition;
      addition.item_id = item_id;
      EquipAdditionConditions conditions;
      bool any = false;
      if (const WzProperty block = addition_dir["skill"]; block.valid()) {
        addition.skill = SkillAddition{.skill_id = block.GetInt("id", 0),
                                       .level = block.GetInt("level", 0)};
        conditions.blocks[0] = builder.Load(block, item_id);
        any = true;
      }
      if (const WzProperty block = addition_dir["mobcategory"]; block.valid()) {
        addition.mob_category =
            MobCategoryAddition{.category = block.GetInt("category", 0),
                                .damage = block.GetInt("damage", 0)};
        conditions.blocks[1] = builder.Load(block, item_id);
        any = true;
      }
      if (const WzProperty block = addition_dir["elemboost"]; block.valid()) {
        addition.elem_boost = ParseElemBoost(block["elemVol"].GetString());
        conditions.blocks[2] = builder.Load(block, item_id);
        any = true;
      }
      if (const WzProperty block = addition_dir["critical"]; block.valid()) {
        addition.critical =
            CriticalAddition{.prob = block.GetInt("prob", 0),
                             .damage = block.GetInt("damage", 0)};
        conditions.blocks[3] = builder.Load(block, item_id);
        any = true;
      }
      if (const WzProperty block = addition_dir["boss"]; block.valid()) {
        addition.boss = BossAddition{.prob = block.GetInt("prob", 0),
                                     .damage = block.GetInt("damage", 0)};
        conditions.blocks[4] = builder.Load(block, item_id);
        any = true;
      }
      if (const WzProperty block = addition_dir["statinc"]; block.valid()) {
        StatIncAddition stat_inc;
#define LONEMS_STAT_INC_LOAD(accessor, key) \
  stat_inc.accessor = block.GetInt(key, 0);
        LONEMS_STAT_INC_FIELDS(LONEMS_STAT_INC_LOAD)
#undef LONEMS_STAT_INC_LOAD
        addition.stat_inc = stat_inc;
        conditions.blocks[5] = builder.Load(block, item_id);
        any = true;
      }
      if (const WzProperty block = addition_dir["knockback"]; block.valid()) {
        addition.knockback = KnockbackAddition{.prob = block.GetInt("prob", 0)};
        conditions.blocks[6] = builder.Load(block, item_id);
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
    if (const WzProperty variable = pending.variable_dir; variable.valid()) {
      VariableStat stat;
      stat.item_id = item_id;
#define LONEMS_VARIABLE_STAT_LOAD(accessor, key) \
  stat.accessor = static_cast<float>(variable[key].GetDouble(0));
      LONEMS_VARIABLE_STAT_FIELDS(LONEMS_VARIABLE_STAT_LOAD)
#undef LONEMS_VARIABLE_STAT_LOAD
      variable_stats_.push_back(stat);
    }
    if (pending.item_node.valid()) {
      for (const WzProperty child : pending.item_node) {
        const std::string_view name = child.name();
        if (util::EqualsIgnoreCase(name, "info") ||
            util::EqualsIgnoreCase(name, "weekly")) {
          continue;
        }
        const std::optional<int32_t> pet = ParseId(name);
        if (pet && *pet / 10000 == kPetItemCategory &&
            *pet % 1000 < kPetEquipSuitBits) {
          pet_equip_suits_.push_back(
              {.equip_item_id = item_id, .pet_index = *pet % 1000});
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
  BuildIdHash<EquipAddition>(equip_additions_, equip_addition_hash_,
                             equip_addition_hash_mask_,
                             equip_addition_hash_shift_, "EquipAddition");
  BuildIdHash<VariableStat>(variable_stats_, variable_stat_hash_,
                            variable_stat_hash_mask_, variable_stat_hash_shift_,
                            "VariableStat");
}

namespace {

// RegisterGrowthOption 0x976DB0: inc<key>, inc<key>Min, inc<key>Max
struct GrowthStatNames {
  std::string_view key;
  std::string_view min_key;
  std::string_view max_key;
};

#define LONEMS_GROWTH_KEY(stat) {"inc" stat, "inc" stat "Min", "inc" stat "Max"}
constexpr std::array<GrowthStatNames, 18> kGrowthStatKeys = {{
    LONEMS_GROWTH_KEY("MHP"),   LONEMS_GROWTH_KEY("MMP"),
    LONEMS_GROWTH_KEY("STR"),   LONEMS_GROWTH_KEY("DEX"),
    LONEMS_GROWTH_KEY("INT"),   LONEMS_GROWTH_KEY("LUK"),
    LONEMS_GROWTH_KEY("PAD"),   LONEMS_GROWTH_KEY("PDD"),
    LONEMS_GROWTH_KEY("MAD"),   LONEMS_GROWTH_KEY("MDD"),
    LONEMS_GROWTH_KEY("AD"),    LONEMS_GROWTH_KEY("ACC"),
    LONEMS_GROWTH_KEY("EVA"),   LONEMS_GROWTH_KEY("Craft"),
    LONEMS_GROWTH_KEY("Speed"), LONEMS_GROWTH_KEY("Jump"),
    LONEMS_GROWTH_KEY("BDR"),   LONEMS_GROWTH_KEY("IMDR"),
}};
#undef LONEMS_GROWTH_KEY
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

void ItemInfo::LoadGrowthOptions(
    const std::span<const PendingGrowthNode> nodes) {
  std::vector<GrowthOptionRanges> option_ranges;
  std::vector<GrowthLevelRanges> level_ranges;
  std::vector<GrowthAbilityRanges> ability_ranges;
  std::vector<PendingGrowthAbility> pending;
  std::array<char, 12> name{};
  for (const PendingGrowthNode& growth_node : nodes) {
    const int32_t item_id = growth_node.item_id;
    const WzProperty level_dir = growth_node.level_dir;
    GrowthOption option;
    option.item_id = item_id;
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
        const GrowthStatNames& names = kGrowthStatKeys[stat];
        const int32_t fixed = row.GetInt(names.key, kUnsetGrowthStat);
        const int32_t min = row.GetInt(names.min_key, kUnsetGrowthStat);
        const int32_t max = row.GetInt(names.max_key, kUnsetGrowthStat);
        GrowthIncStat inc{.stat = static_cast<GrowthStat>(stat)};
        if (fixed >= 0) {
          inc.min = fixed;
          inc.max = fixed;
        } else if (min >= 0 && max >= 0) {
          if (max < min) {
            util::LogError(
                "[Item] {} info/level/info/{} {} max {} below min {}",
                item_id, level, names.key, max, min);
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
        const std::optional<int32_t> level = ParseId(ability.name());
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
  const auto found = std::ranges::lower_bound(growth_options_, item_id, {},
                                              &GrowthOption::item_id);
  return found != growth_options_.end() && found->item_id == item_id ? &*found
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

namespace {

// sub_975B10 reads type, arg1 .. arg4 with get_int32 0 when the block exists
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

// sub_975B10 reads children "0" .. "n - 1" for n children and skips a 0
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
  // sub_975B10 throws on a mob a second group lists, so none does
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

  size_t upgrade_runs = 0;
  for (size_t i = 0; i < equip_upgrade_items_.size();) {
    const int32_t item_id = equip_upgrade_items_[i].item_id;
    while (i < equip_upgrade_items_.size() &&
           equip_upgrade_items_[i].item_id == item_id) {
      ++i;
    }
    ++upgrade_runs;
  }
  if (upgrade_runs > 0) {
    size_t cap = 16;
    uint8_t log2_cap = 4;
    while (cap < upgrade_runs * 4) {
      cap <<= 1;
      ++log2_cap;
    }
    equip_upgrade_hash_.assign(cap, {});
    equip_upgrade_hash_mask_ = cap - 1;
    equip_upgrade_hash_shift_ = static_cast<uint8_t>(32U - log2_cap);
    for (size_t i = 0; i < equip_upgrade_items_.size();) {
      const int32_t item_id = equip_upgrade_items_[i].item_id;
      size_t j = i + 1;
      while (j < equip_upgrade_items_.size() &&
             equip_upgrade_items_[j].item_id == item_id) {
        ++j;
      }
      size_t slot = (static_cast<uint32_t>(item_id) * 0x9E3779B1U) >>
                    equip_upgrade_hash_shift_;
      while (equip_upgrade_hash_[slot].count != 0) {
        slot = (slot + 1U) & equip_upgrade_hash_mask_;
      }
      equip_upgrade_hash_[slot] = {
          .offset = CheckedNarrow<uint16_t>(i, "equip_upgrade offset"),
          .count = CheckedNarrow<uint16_t>(j - i, "equip_upgrade count")};
      i = j;
    }
  }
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
  effect.accessor = NarrowSetEffectField(*set_id, *count, key, level);
      LONEMS_SET_ITEM_EFFECT_INTS(LONEMS_SET_ITEM_LOAD)
#undef LONEMS_SET_ITEM_LOAD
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
        const std::optional<int32_t> slot = ParseId(option.name());
        if (!slot || *slot < kSetItemOptionSlotFirst ||
            *slot > kSetItemOptionSlotLast) {
          util::LogError(
              "[Item] set {} effect {} has Option/{}, past the "
              "slots sub_14CF8F0 reads",
              *set_id, *count, option.name());
          continue;
        }
        set_item_options_.push_back({.slot = *slot,
                                     .option = option.GetInt("option", 0),
                                     .level = option.GetInt("level", 0)});
      }
      const size_t skill_start = set_item_active_skills_.size();
      for (const WzProperty skill : level["activeSkill"]) {
        const int32_t skill_id = skill.GetInt("id", 0);
        set_item_active_skills_.push_back(
            {.id = skill_id, .level = skill.GetInt("level", 0)});
        set_item_active_skill_ids_.push_back(skill_id);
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
                          .effects = {}});
  }
  set_item_ids_.shrink_to_fit();
  set_item_parts_.shrink_to_fit();
  set_item_options_.shrink_to_fit();
  set_item_active_skills_.shrink_to_fit();
  set_item_mob_damages_.shrink_to_fit();
  set_item_effects_.shrink_to_fit();
  set_items_.shrink_to_fit();
  for (size_t i = 0; i < set_item_parts_.size(); ++i) {
    set_item_parts_[i].item_ids =
        std::span(set_item_ids_)
            .subspan(part_ranges[i].first, part_ranges[i].second);
  }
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
  const auto found = std::ranges::lower_bound(set_items_, set_item_id, {},
                                              &SetItemInfo::set_item_id);
  return found != set_items_.end() && found->set_item_id == set_item_id
             ? &*found
             : nullptr;
}

const ItemInfo& ItemInfo::Get() { return GameData::Get().item_info(); }

}  // namespace lonems::wz

#include "wz/skill_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "wz/game_data.h"
#include "wz/skill_formula.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

template <typename Entry, size_t N>
consteval std::array<Entry, N> SortByKey(std::array<Entry, N> entries) {
  for (size_t i = 1; i < N; ++i) {
    Entry current = entries[i];
    size_t j = i;
    while (j > 0 && current.key < entries[j - 1].key) {
      entries[j] = entries[j - 1];
      --j;
    }
    entries[j] = current;
  }
  return entries;
}

template <typename Entry, size_t N>
const Entry* FindDispatch(const std::array<Entry, N>& table,
                          const std::string_view key) {
  const auto it = std::ranges::lower_bound(table, key, {}, &Entry::key);
  return it != table.end() && it->key == key ? &*it : nullptr;
}

struct SkillFieldKeyEntry {
  std::string_view key;
  SkillField field;
};

#define LONEMS_SKILL_FIELD_KEY(name, accessor, key) \
  SkillFieldKeyEntry{key, SkillField::name},
constexpr auto kSkillFieldKeys =
    SortByKey(std::array{LONEMS_SKILL_FIELDS(LONEMS_SKILL_FIELD_KEY)});
#undef LONEMS_SKILL_FIELD_KEY

static_assert(kSkillFieldKeys.size() == kSkillFieldCount);

std::optional<SkillField> FindField(const std::string_view key) {
  if (const auto* entry = FindDispatch(kSkillFieldKeys, key)) {
    return entry->field;
  }
  return std::nullopt;
}

std::optional<std::pair<SkillField, SkillField>> FindVectorFields(
    const std::string_view key) {
  if (key == "lt") {
    return std::pair{SkillField::kLtX, SkillField::kLtY};
  }
  if (key == "rb") {
    return std::pair{SkillField::kRbX, SkillField::kRbY};
  }
  if (key == "lt2") {
    return std::pair{SkillField::kLt2X, SkillField::kLt2Y};
  }
  if (key == "rb2") {
    return std::pair{SkillField::kRb2X, SkillField::kRb2Y};
  }
  if (key == "lt3") {
    return std::pair{SkillField::kLt3X, SkillField::kLt3Y};
  }
  if (key == "rb3") {
    return std::pair{SkillField::kRb3X, SkillField::kRb3Y};
  }
  if (key == "lt4") {
    return std::pair{SkillField::kLt4X, SkillField::kLt4Y};
  }
  if (key == "rb4") {
    return std::pair{SkillField::kRb4X, SkillField::kRb4Y};
  }
  return std::nullopt;
}

std::optional<int32_t> ParseId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

// get_element_attribute 0xC69070 on the first elemAttr letter
uint8_t ParseSkillElement(const std::string_view text) {
  if (text.empty()) {
    return 0;
  }
  switch (text.front()) {
    case 'I':
    case 'i':
      return 1;
    case 'F':
    case 'f':
      return 2;
    case 'L':
    case 'l':
      return 3;
    case 'S':
    case 's':
      return 4;
    case 'H':
    case 'h':
      return 5;
    case 'D':
    case 'd':
      return 6;
    case 'U':
    case 'u':
      return 7;
    case 'G':
    case 'g':
      return 8;
    default:
      return 0;
  }
}

struct AdditionPsdDispatchEntry {
  std::string_view key;
  uint8_t bit;
  int32_t AdditionPsdOffset::* member;
};

constexpr auto kAdditionPsdDispatch = [] consteval {
  enum class Index : uint8_t {
#define LONEMS_ADDITION_PSD_INDEX(name, wz_key) kIdx_##name,
    LONEMS_ADDITION_PSD_FIELDS(LONEMS_ADDITION_PSD_INDEX)
#undef LONEMS_ADDITION_PSD_INDEX
  };
  return SortByKey(std::array{
#define LONEMS_ADDITION_PSD_ENTRY(name, wz_key)   \
  AdditionPsdDispatchEntry{                       \
      .key = wz_key,                              \
      .bit = static_cast<uint8_t>(Index::kIdx_##name), \
      .member = &AdditionPsdOffset::name},
      LONEMS_ADDITION_PSD_FIELDS(LONEMS_ADDITION_PSD_ENTRY)
#undef LONEMS_ADDITION_PSD_ENTRY
  });
}();

// Each numeric child of psdSkill or psdWT, as (offset, count) into out
std::pair<size_t, size_t> LoadAdditionPsd(const WzProperty list,
                                          std::vector<AdditionPsdOffset>& out) {
  const size_t start = out.size();
  for (const WzProperty child : list) {
    const std::optional<int32_t> key = ParseId(child.name());
    if (!key) {
      continue;
    }
    AdditionPsdOffset offset;
    offset.key = *key;
    uint32_t seen = 0;
    for (const WzProperty prop : child) {
      const auto* entry = FindDispatch(kAdditionPsdDispatch, prop.name());
      if (entry == nullptr) {
        continue;
      }
      const uint32_t mask = uint32_t{1} << entry->bit;
      if ((seen & mask) != 0U) {
        continue;
      }
      seen |= mask;
      offset.*entry->member = prop.GetInt(0);
    }
    out.push_back(offset);
  }
  return {start, out.size() - start};
}

// TargetMob child names as a sorted set (0xCD26DC), (offset, count) into out
std::pair<size_t, size_t> LoadTargetMobs(const WzProperty list,
                                         std::vector<int32_t>& out) {
  const size_t start = out.size();
  for (const WzProperty child : list) {
    if (const std::optional<int32_t> id = ParseId(child.name())) {
      out.push_back(*id);
    }
  }
  const std::ptrdiff_t first = static_cast<std::ptrdiff_t>(start);
  std::sort(out.begin() + first, out.end());
  out.erase(std::unique(out.begin() + first, out.end()), out.end());
  return {start, out.size() - start};
}

constexpr std::array<std::string_view, 6> kNonStatSkillKeys = {
    "action", "ball", "hit", "hs", "maxLevel", "mob"};

struct IgnoredKey {
  std::string_view base;
  int8_t component = -1;
  bool operator==(const IgnoredKey&) const = default;
  auto operator<=>(const IgnoredKey&) const = default;
};

struct FieldSource {
  SkillField field = SkillField::kCount;
  std::string_view key;
  int8_t component = -1;
};

struct CommonSource {
  enum class Kind : uint8_t { kNone, kConst, kFormula };
  Kind kind = Kind::kNone;
  bool seen = false;
  int32_t const_value = 0;
  std::string_view formula;
};

int32_t ConvertSkillNumber(const SkillField field, const double number) {
  return field == SkillField::kTMilli
             ? static_cast<int32_t>(std::lround(number * 1000))
             : static_cast<int32_t>(number);
}

int32_t EvaluateFormulaOrLog(const std::string_view formula,
                             const FieldSource& source, const int32_t level,
                             const int32_t skill_id, SkillInfoStats& stats) {
  const std::optional<double> number = EvaluateSkillFormula(formula, level);
  if (!number) {
    if (level == 1 && stats.formula_error_samples.size() < 8) {
      stats.formula_error_samples.push_back(
          std::format("{} {}=\"{}\"", skill_id, source.key, formula));
    }
    ++stats.formula_errors;
    return 0;
  }
  return ConvertSkillNumber(source.field, *number);
}

int32_t EvaluateExplicitProperty(const WzProperty value,
                                 const FieldSource& source, const int32_t level,
                                 const int32_t skill_id,
                                 SkillInfoStats& stats) {
  if (!value) {
    return 0;
  }
  if (source.component >= 0) {
    const WzVector vector = value.GetVector();
    return source.component == 0 ? vector.x : vector.y;
  }
  if (value.type() == WzNodeType::kInt || value.type() == WzNodeType::kDouble) {
    return ConvertSkillNumber(source.field, value.GetDouble());
  }
  if (value.type() == WzNodeType::kString) {
    return EvaluateFormulaOrLog(value.GetString(), source, level, skill_id,
                                stats);
  }
  return 0;
}

class SlotTableInterner {
 public:
  explicit SlotTableInterner(std::vector<detail::SkillSlotTable>& tables)
      : tables_(tables), buckets_(8192, kEmptyBucket) {
    detail::SkillSlotTable empty;
    empty.fill(kNoSkillFieldSlot);
    tables_.push_back(empty);
  }

  uint16_t Intern(const std::span<const FieldSource> fields,
                  const detail::SkillSlotTable& slots) {
    if (fields.empty()) {
      return 0;
    }
    if ((tables_.size() + 1) * 2 >= buckets_.size()) {
      Grow();
    }
    const uint64_t hash = HashFields(fields);
    const size_t mask = buckets_.size() - 1;
    size_t pos = static_cast<size_t>(hash) & mask;
    while (buckets_[pos] != kEmptyBucket) {
      const uint16_t existing = buckets_[pos];
      if (tables_[existing] == slots) {
        return existing;
      }
      pos = (pos + 1) & mask;
    }
    if (tables_.size() >= kEmptyBucket) {
      throw std::runtime_error("SkillInfo slot table count overflowed uint16");
    }
    const auto index = static_cast<uint16_t>(tables_.size());
    tables_.push_back(slots);
    buckets_[pos] = index;
    return index;
  }

 private:
  static constexpr uint16_t kEmptyBucket = std::numeric_limits<uint16_t>::max();

  static uint64_t HashFields(const std::span<const FieldSource> fields) {
    uint64_t hash = 14695981039346656037ULL;
    for (const FieldSource& src : fields) {
      hash ^= static_cast<uint16_t>(src.field);
      hash *= 1099511628211ULL;
    }
    return hash ^ (hash >> 32);
  }

  static uint64_t HashTable(const detail::SkillSlotTable& slots) {
    std::array<uint16_t, kNoSkillFieldSlot> ordered{};
    size_t count = 0;
    for (size_t f = 0; f < kSkillFieldCount; ++f) {
      const uint8_t slot = slots[f];
      if (slot != kNoSkillFieldSlot) {
        ordered[slot] = static_cast<uint16_t>(f);
        count = std::max(count, static_cast<size_t>(slot) + 1);
      }
    }
    uint64_t hash = 14695981039346656037ULL;
    for (size_t i = 0; i < count; ++i) {
      hash ^= ordered[i];
      hash *= 1099511628211ULL;
    }
    return hash ^ (hash >> 32);
  }

  void Grow() {
    buckets_.assign(buckets_.size() * 2, kEmptyBucket);
    const size_t mask = buckets_.size() - 1;
    for (size_t i = 1; i < tables_.size(); ++i) {
      size_t pos = static_cast<size_t>(HashTable(tables_[i])) & mask;
      while (buckets_[pos] != kEmptyBucket) {
        pos = (pos + 1) & mask;
      }
      buckets_[pos] = static_cast<uint16_t>(i);
    }
  }

  std::vector<detail::SkillSlotTable>& tables_;
  std::vector<uint16_t> buckets_;
};

enum class SkillTopTag : uint8_t {
  kMasterLevel,
  kInvisible,
  kPsd,
  kHyper,
  kSkillType,
  kElemAttr,
  kReqLev,
  kDisable,
  kFixLevel,
  kSetItemReason,
  kSetItemPartsCount,
  kPetPassive,
  kInfo2,
  kGrowthInfo,
  kExceedInfo,
  kMobCode,
  kVehicleId,
  kTargetMob,
  kReq,
  kPsdSkill,
  kPsdWt,
  kFinalAttack,
  kCommon,
  kLevel,
  kCombatOrders,
};

struct SkillTopDispatchEntry {
  std::string_view key;
  SkillTopTag tag;
};

constexpr auto kSkillTopDispatch = SortByKey(std::array{
    SkillTopDispatchEntry{.key = "TargetMob", .tag = SkillTopTag::kTargetMob},
    SkillTopDispatchEntry{.key = "combatOrders",
                          .tag = SkillTopTag::kCombatOrders},
    SkillTopDispatchEntry{.key = "common", .tag = SkillTopTag::kCommon},
    SkillTopDispatchEntry{.key = "disable", .tag = SkillTopTag::kDisable},
    SkillTopDispatchEntry{.key = "elemAttr", .tag = SkillTopTag::kElemAttr},
    SkillTopDispatchEntry{.key = "exceedInfo", .tag = SkillTopTag::kExceedInfo},
    SkillTopDispatchEntry{.key = "finalAttack",
                          .tag = SkillTopTag::kFinalAttack},
    SkillTopDispatchEntry{.key = "fixLevel", .tag = SkillTopTag::kFixLevel},
    SkillTopDispatchEntry{.key = "growthInfo", .tag = SkillTopTag::kGrowthInfo},
    SkillTopDispatchEntry{.key = "hyper", .tag = SkillTopTag::kHyper},
    SkillTopDispatchEntry{.key = "info2", .tag = SkillTopTag::kInfo2},
    SkillTopDispatchEntry{.key = "invisible", .tag = SkillTopTag::kInvisible},
    SkillTopDispatchEntry{.key = "level", .tag = SkillTopTag::kLevel},
    SkillTopDispatchEntry{.key = "masterLevel",
                          .tag = SkillTopTag::kMasterLevel},
    SkillTopDispatchEntry{.key = "mobCode", .tag = SkillTopTag::kMobCode},
    SkillTopDispatchEntry{.key = "petPassive", .tag = SkillTopTag::kPetPassive},
    SkillTopDispatchEntry{.key = "psd", .tag = SkillTopTag::kPsd},
    SkillTopDispatchEntry{.key = "psdSkill", .tag = SkillTopTag::kPsdSkill},
    SkillTopDispatchEntry{.key = "psdWT", .tag = SkillTopTag::kPsdWt},
    SkillTopDispatchEntry{.key = "req", .tag = SkillTopTag::kReq},
    SkillTopDispatchEntry{.key = "reqLev", .tag = SkillTopTag::kReqLev},
    SkillTopDispatchEntry{.key = "setItemPartsCount",
                          .tag = SkillTopTag::kSetItemPartsCount},
    SkillTopDispatchEntry{.key = "setItemReason",
                          .tag = SkillTopTag::kSetItemReason},
    SkillTopDispatchEntry{.key = "skillType", .tag = SkillTopTag::kSkillType},
    SkillTopDispatchEntry{.key = "vehicleID", .tag = SkillTopTag::kVehicleId},
});

struct PendingRare {
  ReqUserLevel req_user_level;
  int32_t mob_code = 0;
  int32_t vehicle_id = 0;
  int32_t set_item_reason = 0;
  int32_t set_item_parts_count = 0;
  std::pair<size_t, size_t> requirements;
  std::pair<size_t, size_t> final_attacks;
  std::pair<size_t, size_t> psd;
  std::pair<size_t, size_t> weapon_psd;
  std::pair<size_t, size_t> target_mobs;

  [[nodiscard]] bool empty() const {
    return req_user_level.level == 0 && req_user_level.next_level == 0.0F &&
           req_user_level.req_amount == 0 &&
           req_user_level.req_tier_point == 0 && mob_code == 0 &&
           vehicle_id == 0 && set_item_reason == 0 &&
           set_item_parts_count == 0 && requirements.second == 0 &&
           final_attacks.second == 0 && psd.second == 0 &&
           weapon_psd.second == 0 && target_mobs.second == 0;
  }
};

struct MobSkillDispatchEntry {
  enum class Kind : uint8_t {
    kInt,
    kSummonEffect,
    kFieldScript,
    kString,
    kLt,
    kRb,
    kAddDam,
  };
  std::string_view key;
  uint8_t bit;
  Kind kind;
  int32_t MobSkillLevelData::* int_member;
  std::string_view MobSkillLevelData::* str_member;
};

constexpr auto kMobSkillDispatch = [] consteval {
  enum class BitIndex : uint8_t {
#define LONEMS_MOB_INT_BIT(accessor, wz_key) kMobBit_int_##accessor,
    LONEMS_MOB_SKILL_LEVEL_INTS(LONEMS_MOB_INT_BIT)
#undef LONEMS_MOB_INT_BIT
#define LONEMS_MOB_STR_BIT(accessor, wz_key) kMobBit_str_##accessor,
        LONEMS_MOB_SKILL_LEVEL_STRINGS(LONEMS_MOB_STR_BIT)
#undef LONEMS_MOB_STR_BIT
            kMobBitLt,
    kMobBitRb,
    kMobBitAddDam,
    kMobBitFieldScript,
    kMobBitCount
  };
  static_assert(static_cast<uint8_t>(BitIndex::kMobBitCount) <= 64);

  auto entries = std::array{
#define LONEMS_MOB_INT_ENTRY(accessor, wz_key)                    \
  MobSkillDispatchEntry{                                          \
      .key = wz_key,                                              \
      .bit = static_cast<uint8_t>(BitIndex::kMobBit_int_##accessor), \
      .kind = std::string_view{wz_key} == "summonEffect"          \
                  ? MobSkillDispatchEntry::Kind::kSummonEffect    \
                  : MobSkillDispatchEntry::Kind::kInt,            \
      .int_member = &MobSkillLevelData::accessor,                 \
      .str_member = nullptr},
      LONEMS_MOB_SKILL_LEVEL_INTS(LONEMS_MOB_INT_ENTRY)
#undef LONEMS_MOB_INT_ENTRY
#define LONEMS_MOB_STR_ENTRY(accessor, wz_key)                    \
  MobSkillDispatchEntry{                                          \
      .key = wz_key,                                              \
      .bit = static_cast<uint8_t>(BitIndex::kMobBit_str_##accessor), \
      .kind = MobSkillDispatchEntry::Kind::kString,               \
      .int_member = nullptr,                                      \
      .str_member = &MobSkillLevelData::accessor},
          LONEMS_MOB_SKILL_LEVEL_STRINGS(LONEMS_MOB_STR_ENTRY)
#undef LONEMS_MOB_STR_ENTRY
              MobSkillDispatchEntry{
                  .key = "lt",
                  .bit = static_cast<uint8_t>(BitIndex::kMobBitLt),
                  .kind = MobSkillDispatchEntry::Kind::kLt,
                  .int_member = nullptr,
                  .str_member = nullptr},
      MobSkillDispatchEntry{
          .key = "rb",
          .bit = static_cast<uint8_t>(BitIndex::kMobBitRb),
          .kind = MobSkillDispatchEntry::Kind::kRb,
          .int_member = nullptr,
          .str_member = nullptr},
      MobSkillDispatchEntry{
          .key = "addDam",
          .bit = static_cast<uint8_t>(BitIndex::kMobBitAddDam),
          .kind = MobSkillDispatchEntry::Kind::kAddDam,
          .int_member = nullptr,
          .str_member = nullptr},
      MobSkillDispatchEntry{
          .key = "fieldScript",
          .bit = static_cast<uint8_t>(BitIndex::kMobBitFieldScript),
          .kind = MobSkillDispatchEntry::Kind::kFieldScript,
          .int_member = nullptr,
          .str_member = nullptr},
  };
  return SortByKey(entries);
}();

}  // namespace

SkillInfo SkillInfo::Load(const WzPackage& skill_wz) {
  SkillInfo info;
  info.storage_ = std::make_unique<detail::SkillStorage>();
  detail::SkillStorage& storage = *info.storage_;

  SlotTableInterner slot_interner(storage.slot_tables);
  std::vector<IgnoredKey> ignored_raw;
  std::vector<std::pair<size_t, size_t>> weapon_ranges;
  std::vector<PendingRare> pending_rare;

  std::vector<WzProperty> explicit_levels;
  std::vector<FieldSource> fields;
  std::array<CommonSource, kNoSkillFieldSlot> common_sources{};
  std::array<WzProperty, kNoSkillFieldSlot> explicit_props{};

  for (const WzProperty image : skill_wz.root()) {
    for (const WzProperty skill : image["skill"]) {
      const std::optional<int32_t> skill_id = ParseId(skill.name());
      if (!skill_id) {
        continue;
      }
      SkillEntry entry;
      entry.storage_ = &storage;
      entry.skill_id_ = *skill_id;

      PendingRare rare;
      WzProperty info2;
      WzProperty growth_info_prop;
      WzProperty exceed_info;
      WzProperty target_mob;
      WzProperty req;
      WzProperty psd_skill;
      WzProperty psd_wt;
      WzProperty final_attack_prop;
      WzProperty common;
      WzProperty level_prop;

      uint32_t seen_top = 0;
      for (const WzProperty child : skill) {
        const auto* top = FindDispatch(kSkillTopDispatch, child.name());
        if (top == nullptr) {
          continue;
        }
        const uint32_t mask = uint32_t{1} << static_cast<uint8_t>(top->tag);
        if ((seen_top & mask) != 0U) {
          continue;
        }
        seen_top |= mask;
        switch (top->tag) {
          case SkillTopTag::kMasterLevel:
            entry.master_level_ = child.GetInt(0);
            break;
          case SkillTopTag::kInvisible:
            if (child.GetInt(0) != 0) entry.flags_ |= SkillEntry::kFlagInvisible;
            break;
          case SkillTopTag::kPsd:
            entry.psd_ = child.GetInt(0);
            break;
          case SkillTopTag::kHyper:
            entry.hyper_ = child.GetInt(0);
            break;
          case SkillTopTag::kSkillType:
            entry.skill_type_ = child.GetInt(0);
            break;
          case SkillTopTag::kElemAttr:
            entry.element_ = ParseSkillElement(child.GetString());
            break;
          case SkillTopTag::kReqLev:
            entry.req_level_ = child.GetInt(0);
            break;
          case SkillTopTag::kDisable:
            if (child.GetInt(0) != 0) entry.flags_ |= SkillEntry::kFlagDisable;
            break;
          case SkillTopTag::kFixLevel:
            entry.fix_level_ = child.GetInt(0);
            break;
          case SkillTopTag::kSetItemReason:
            rare.set_item_reason = child.GetInt(0);
            break;
          case SkillTopTag::kSetItemPartsCount:
            rare.set_item_parts_count = child.GetInt(0);
            break;
          case SkillTopTag::kPetPassive:
            if (child.GetInt(0) != 0) {
              entry.flags_ |= SkillEntry::kFlagPetPassive;
            }
            break;
          case SkillTopTag::kInfo2:
            info2 = child;
            break;
          case SkillTopTag::kGrowthInfo:
            growth_info_prop = child;
            break;
          case SkillTopTag::kExceedInfo:
            exceed_info = child;
            break;
          case SkillTopTag::kMobCode:
            rare.mob_code = child.GetInt(0);
            break;
          case SkillTopTag::kVehicleId:
            rare.vehicle_id = child.GetInt(0);
            break;
          case SkillTopTag::kTargetMob:
            target_mob = child;
            break;
          case SkillTopTag::kReq:
            req = child;
            break;
          case SkillTopTag::kPsdSkill:
            psd_skill = child;
            break;
          case SkillTopTag::kPsdWt:
            psd_wt = child;
            break;
          case SkillTopTag::kFinalAttack:
            final_attack_prop = child;
            break;
          case SkillTopTag::kCommon:
            common = child;
            break;
          case SkillTopTag::kLevel:
            level_prop = child;
            break;
          case SkillTopTag::kCombatOrders:
            if (child.GetInt(0) != 0) {
              entry.flags_ |= SkillEntry::kFlagCombatOrders;
            }
            break;
        }
      }

      if (info2.valid() && info2.GetInt("ignoreCounter", 0) != 0) {
        entry.flags_ |= SkillEntry::kFlagIgnoreCounter;
      }
      if (growth_info_prop.valid()) {
        entry.flags_ |= SkillEntry::kFlagGrowthInfo;
        entry.growth_level_quest_ = static_cast<uint16_t>(
            growth_info_prop.GetInt("questRecordID_Level", 0));
      }
      // CSkillInfo::LoadExceedInfo 0xCA7A50: entry 0 is the skill itself
      if (exceed_info.valid()) {
        for (const WzProperty exceed : exceed_info["list"]) {
          const int32_t exceed_skill = exceed.GetInt("skill", 0);
          if (exceed_skill > 0 && exceed_skill != *skill_id) {
            info.exceed_parents_.emplace_back(exceed_skill, *skill_id);
          }
        }
      }
      if (target_mob.valid()) {
        rare.target_mobs = LoadTargetMobs(target_mob, storage.target_mobs);
      }

      if (req.valid()) {
        const size_t requirement_start = storage.requirements.size();
        uint32_t seen_req = 0;
        const auto mark_req = [&](const uint32_t bit) {
          const uint32_t mask = uint32_t{1} << bit;
          if ((seen_req & mask) != 0U) {
            return false;
          }
          seen_req |= mask;
          return true;
        };
        for (const WzProperty requirement : req) {
          const std::string_view rname = requirement.name();
          if (rname == "level") {
            if (mark_req(0)) rare.req_user_level.level = requirement.GetInt(0);
          } else if (rname == "nextLevel") {
            if (mark_req(1)) {
              rare.req_user_level.next_level =
                  static_cast<float>(requirement.GetDouble(0.0));
            }
          } else if (rname == "reqAmount") {
            if (mark_req(2)) {
              rare.req_user_level.req_amount = requirement.GetInt(0);
            }
          } else if (rname == "reqTierPoint") {
            if (mark_req(3)) {
              rare.req_user_level.req_tier_point = requirement.GetInt(0);
            }
          } else if (const std::optional<int32_t> id = ParseId(rname)) {
            storage.requirements.push_back(
                {.skill_id = *id, .level = requirement.GetInt(0)});
          }
        }
        rare.requirements = {requirement_start,
                             storage.requirements.size() - requirement_start};
      }
      if (psd_skill.valid()) {
        rare.psd = LoadAdditionPsd(psd_skill, storage.addition_psds);
      }
      if (psd_wt.valid()) {
        rare.weapon_psd = LoadAdditionPsd(psd_wt, storage.addition_psds);
      }

      if (final_attack_prop.valid()) {
        const size_t final_attack_start = storage.final_attacks.size();
        for (const WzProperty final_attack : final_attack_prop) {
          const std::optional<int32_t> id = ParseId(final_attack.name());
          if (!id) {
            continue;
          }
          const size_t weapon_start = storage.final_attack_weapon_types.size();
          int32_t not_only_on_attack = -1;
          int32_t delay = -1;
          bool seen_not_only = false;
          bool seen_delay = false;
          for (const WzProperty weapon : final_attack) {
            const std::string_view wname = weapon.name();
            if (wname == "notOnlyOnAttackSuccess") {
              if (!seen_not_only) {
                seen_not_only = true;
                not_only_on_attack = weapon.GetInt(-1);
              }
            } else if (wname == "delay") {
              if (!seen_delay) {
                seen_delay = true;
                delay = weapon.GetInt(-1);
              }
            } else if (ParseId(wname)) {
              storage.final_attack_weapon_types.push_back(weapon.GetInt(0));
            }
          }
          weapon_ranges.emplace_back(
              weapon_start,
              storage.final_attack_weapon_types.size() - weapon_start);
          // notOnlyOnAttackSuccess 1 clears it, an absent key keeps it set
          storage.final_attacks.push_back(
              FinalAttack{.skill_id = *id,
                          .delay = delay,
                          .only_on_attack = not_only_on_attack == -1 ||
                                            not_only_on_attack == 0,
                          .weapon_types = {}});
          info.final_attack_skills_.push_back(*id);
        }
        rare.final_attacks = {
            final_attack_start,
            storage.final_attacks.size() - final_attack_start};
      }

      if (!rare.empty()) {
        if (pending_rare.size() + 1 >= std::numeric_limits<uint16_t>::max()) {
          throw std::runtime_error("SkillInfo rare count overflowed uint16");
        }
        pending_rare.push_back(rare);
        entry.rare_index_ = static_cast<uint16_t>(pending_rare.size());
      }

      explicit_levels.clear();
      fields.clear();
      detail::SkillSlotTable slots;
      slots.fill(kNoSkillFieldSlot);
      std::array<uint64_t, (kSkillFieldCount + 63) / 64> seen_fields{};

      const auto register_field = [&](const SkillField field,
                                      const std::string_view key,
                                      const int8_t component) {
        const size_t fidx = static_cast<size_t>(field);
        const uint64_t fmask = uint64_t{1} << (fidx & 63U);
        if ((seen_fields[fidx >> 6U] & fmask) != 0U) {
          return;
        }
        seen_fields[fidx >> 6U] |= fmask;
        const size_t slot = fields.size();
        fields.push_back(
            FieldSource{.field = field, .key = key, .component = component});
        if (slot < kNoSkillFieldSlot) {
          slots[fidx] = static_cast<uint8_t>(slot);
          common_sources[slot] = CommonSource{};
        }
      };

      const auto collect_level_node = [&](const WzProperty values) {
        for (const WzProperty value : values) {
          const std::string_view key = value.name();
          if (value.type() == WzNodeType::kVector) {
            if (const auto vf = FindVectorFields(key)) {
              register_field(vf->first, key, 0);
              register_field(vf->second, key, 1);
            } else {
              ignored_raw.push_back({.base = key, .component = 0});
              ignored_raw.push_back({.base = key, .component = 1});
            }
          } else {
            if (const std::optional<SkillField> found = FindField(key)) {
              register_field(*found, key, -1);
            } else if (!std::ranges::contains(kNonStatSkillKeys, key)) {
              ignored_raw.push_back({.base = key, .component = -1});
            }
          }
        }
      };

      for (const WzProperty level : level_prop) {
        const std::optional<int32_t> number = ParseId(level.name());
        if (!number || *number < 1) {
          continue;
        }
        if (static_cast<size_t>(*number) > explicit_levels.size()) {
          explicit_levels.resize(static_cast<size_t>(*number));
        }
        explicit_levels[static_cast<size_t>(*number) - 1] = level;
        collect_level_node(level);
      }

      int32_t common_max_level = 0;
      bool seen_common_max_level = false;
      for (const WzProperty value : common) {
        const std::string_view key = value.name();
        if (value.type() == WzNodeType::kVector) {
          if (const auto vf = FindVectorFields(key)) {
            register_field(vf->first, key, 0);
            register_field(vf->second, key, 1);
            const WzVector vec = value.GetVector();
            const uint8_t sx = slots[static_cast<size_t>(vf->first)];
            if (sx != kNoSkillFieldSlot && fields[sx].component == 0 &&
                !common_sources[sx].seen) {
              common_sources[sx] = {.kind = CommonSource::Kind::kConst,
                                    .seen = true,
                                    .const_value = vec.x,
                                    .formula = {}};
            }
            const uint8_t sy = slots[static_cast<size_t>(vf->second)];
            if (sy != kNoSkillFieldSlot && fields[sy].component == 1 &&
                !common_sources[sy].seen) {
              common_sources[sy] = {.kind = CommonSource::Kind::kConst,
                                    .seen = true,
                                    .const_value = vec.y,
                                    .formula = {}};
            }
          } else {
            ignored_raw.push_back({.base = key, .component = 0});
            ignored_raw.push_back({.base = key, .component = 1});
          }
        } else {
          if (const std::optional<SkillField> found = FindField(key)) {
            register_field(*found, key, -1);
            const uint8_t slot = slots[static_cast<size_t>(*found)];
            if (slot != kNoSkillFieldSlot && fields[slot].component < 0 &&
                !common_sources[slot].seen) {
              common_sources[slot].seen = true;
              if (value.type() == WzNodeType::kInt ||
                  value.type() == WzNodeType::kDouble) {
                common_sources[slot].kind = CommonSource::Kind::kConst;
                common_sources[slot].const_value =
                    ConvertSkillNumber(*found, value.GetDouble());
              } else if (value.type() == WzNodeType::kString) {
                const std::string_view expr = value.GetString();
                if (expr.find_first_of("xXy") == std::string_view::npos) {
                  if (const std::optional<double> constant =
                          EvaluateSkillFormula(expr, 1)) {
                    common_sources[slot].kind = CommonSource::Kind::kConst;
                    common_sources[slot].const_value =
                        ConvertSkillNumber(*found, *constant);
                  } else {
                    common_sources[slot].kind = CommonSource::Kind::kFormula;
                    common_sources[slot].formula = expr;
                  }
                } else {
                  common_sources[slot].kind = CommonSource::Kind::kFormula;
                  common_sources[slot].formula = expr;
                }
              }
            }
          } else if (key == "maxLevel") {
            if (!seen_common_max_level) {
              seen_common_max_level = true;
              common_max_level = value.GetInt(0);
            }
          } else if (!std::ranges::contains(kNonStatSkillKeys, key)) {
            ignored_raw.push_back({.base = key, .component = -1});
          }
        }
      }

      entry.max_level_ = std::max(common_max_level,
                                  static_cast<int32_t>(explicit_levels.size()));
      // Like the client, combatOrders formula skills keep 4 levels past max
      entry.level_count_ =
          entry.max_level_ + (entry.combat_orders() && common ? 4 : 0);

      if (fields.size() >= kNoSkillFieldSlot) {
        throw std::runtime_error(
            std::format("skill {} uses {} fields; slots hold at most {}",
                        *skill_id, fields.size(), kNoSkillFieldSlot - 1));
      }
      entry.stride_ = static_cast<uint8_t>(fields.size());
      entry.slot_table_index_ = slot_interner.Intern(fields, slots);
      if (storage.values.size() > std::numeric_limits<uint32_t>::max()) {
        throw std::runtime_error("SkillInfo values offset overflowed uint32");
      }
      entry.value_offset_ = static_cast<uint32_t>(storage.values.size());

      const size_t stride = fields.size();
      const bool has_common = common.valid();
      for (int32_t level = 1; level <= entry.level_count_; ++level) {
        const WzProperty explicit_level =
            static_cast<size_t>(level) <= explicit_levels.size()
                ? explicit_levels[static_cast<size_t>(level) - 1]
                : WzProperty();
        if (explicit_level) {
          std::fill_n(explicit_props.begin(), stride, WzProperty{});
          for (const WzProperty prop : explicit_level) {
            if (prop.type() == WzNodeType::kVector) {
              if (const auto vf = FindVectorFields(prop.name())) {
                const uint8_t sx = slots[static_cast<size_t>(vf->first)];
                if (sx != kNoSkillFieldSlot && fields[sx].component == 0 &&
                    !explicit_props[sx]) {
                  explicit_props[sx] = prop;
                }
                const uint8_t sy = slots[static_cast<size_t>(vf->second)];
                if (sy != kNoSkillFieldSlot && fields[sy].component == 1 &&
                    !explicit_props[sy]) {
                  explicit_props[sy] = prop;
                }
              }
            } else if (const std::optional<SkillField> found =
                           FindField(prop.name())) {
              const uint8_t slot = slots[static_cast<size_t>(*found)];
              if (slot != kNoSkillFieldSlot && fields[slot].component < 0 &&
                  !explicit_props[slot]) {
                explicit_props[slot] = prop;
              }
            }
          }
        }
        for (size_t s = 0; s < stride; ++s) {
          // A nonzero explicit level value overrides the common formula
          int32_t value = explicit_level
                              ? EvaluateExplicitProperty(explicit_props[s],
                                                         fields[s], level,
                                                         *skill_id, info.stats_)
                              : 0;
          if (value == 0 && has_common) {
            const CommonSource& src = common_sources[s];
            if (src.kind == CommonSource::Kind::kConst) {
              value = src.const_value;
            } else if (src.kind == CommonSource::Kind::kFormula) {
              value = EvaluateFormulaOrLog(src.formula, fields[s], level,
                                           *skill_id, info.stats_);
            }
          }
          storage.values.push_back(value);
        }
      }
      info.stats_.levels += static_cast<size_t>(entry.level_count_);
      info.entries_.push_back(entry);
    }
  }

  storage.slot_tables.shrink_to_fit();
  storage.values.shrink_to_fit();
  storage.requirements.shrink_to_fit();
  storage.final_attacks.shrink_to_fit();
  storage.final_attack_weapon_types.shrink_to_fit();
  storage.addition_psds.shrink_to_fit();
  storage.target_mobs.shrink_to_fit();

  for (size_t i = 0; i < storage.final_attacks.size(); ++i) {
    storage.final_attacks[i].weapon_types =
        std::span(storage.final_attack_weapon_types)
            .subspan(weapon_ranges[i].first, weapon_ranges[i].second);
  }

  storage.rare.reserve(1 + pending_rare.size());
  storage.rare.emplace_back();
  for (const PendingRare& pending : pending_rare) {
    storage.rare.push_back(detail::SkillRare{
        .req_user_level = pending.req_user_level,
        .mob_code = pending.mob_code,
        .vehicle_id = pending.vehicle_id,
        .set_item_reason = pending.set_item_reason,
        .set_item_parts_count = pending.set_item_parts_count,
        .requirements = std::span(storage.requirements)
                            .subspan(pending.requirements.first,
                                     pending.requirements.second),
        .final_attacks = std::span(storage.final_attacks)
                             .subspan(pending.final_attacks.first,
                                      pending.final_attacks.second),
        .addition_psd =
            std::span(storage.addition_psds)
                .subspan(pending.psd.first, pending.psd.second),
        .addition_weapon_psd =
            std::span(storage.addition_psds)
                .subspan(pending.weapon_psd.first, pending.weapon_psd.second),
        .target_mobs = std::span(storage.target_mobs)
                           .subspan(pending.target_mobs.first,
                                    pending.target_mobs.second)});
  }

  std::ranges::sort(info.final_attack_skills_);
  const auto [fa_first, fa_last] =
      std::ranges::unique(info.final_attack_skills_);
  info.final_attack_skills_.erase(fa_first, fa_last);
  info.final_attack_skills_.shrink_to_fit();

  std::ranges::sort(info.exceed_parents_);
  info.exceed_parents_.shrink_to_fit();

  std::ranges::sort(info.entries_, {}, &SkillEntry::skill_id_);
  info.entries_.shrink_to_fit();
  if (!info.entries_.empty()) {
    if (info.entries_.size() >= kEmptySkillHashSlot) {
      throw std::runtime_error(
          "SkillInfo entry count overflowed uint16 hash index");
    }
    size_t cap = 16;
    uint8_t log2_cap = 4;
    while (cap < info.entries_.size() * 2) {
      cap <<= 1;
      ++log2_cap;
    }
    info.skill_hash_.assign(cap, kEmptySkillHashSlot);
    info.skill_hash_mask_ = cap - 1;
    info.skill_hash_shift_ = static_cast<uint8_t>(32U - log2_cap);
    for (size_t i = 0; i < info.entries_.size(); ++i) {
      size_t slot = (static_cast<uint32_t>(info.entries_[i].skill_id_) *
                     0x9E3779B1U) >>
                    info.skill_hash_shift_;
      while (info.skill_hash_[slot] != kEmptySkillHashSlot) {
        slot = (slot + 1) & info.skill_hash_mask_;
      }
      info.skill_hash_[slot] = static_cast<uint16_t>(i);
    }
  }

  std::ranges::sort(ignored_raw);
  const auto [ig_first, ig_last] = std::ranges::unique(ignored_raw);
  ignored_raw.erase(ig_first, ig_last);
  std::vector<std::string> ignored_strings;
  ignored_strings.reserve(ignored_raw.size());
  for (const IgnoredKey& item : ignored_raw) {
    if (item.component < 0) {
      ignored_strings.emplace_back(item.base);
    } else {
      ignored_strings.push_back(
          std::format("{}.{}", item.base, item.component == 0 ? 'x' : 'y'));
    }
  }
  std::ranges::sort(ignored_strings);
  const auto [igs_first, igs_last] = std::ranges::unique(ignored_strings);
  ignored_strings.erase(igs_first, igs_last);

  info.stats_.skills = info.entries_.size();
  info.stats_.values = storage.values.size();
  info.stats_.ignored_keys = ignored_strings.size();
  info.LoadMobSkill(skill_wz.root()["MobSkill.img"]);
  return info;
}

void SkillInfo::LoadMobSkill(WzProperty mob_skill_img) {
  std::vector<std::pair<size_t, size_t>> level_ranges;
  std::vector<std::pair<size_t, size_t>> summon_ranges;
  std::vector<std::pair<size_t, size_t>> add_dam_ranges;
  std::vector<WzProperty> levels;
  for (const WzProperty skill : mob_skill_img) {
    const std::optional<int32_t> skill_id = ParseId(skill.name());
    if (!skill_id) {
      continue;
    }
    levels.clear();
    for (const WzProperty level : skill["level"]) {
      const std::optional<int32_t> number = ParseId(level.name());
      if (!number || *number < 1) {
        continue;
      }
      if (static_cast<size_t>(*number) > levels.size()) {
        levels.resize(static_cast<size_t>(*number));
      }
      levels[static_cast<size_t>(*number) - 1] = level;
    }
    level_ranges.emplace_back(mob_skill_levels_.size(), levels.size());
    for (const WzProperty level : levels) {
      MobSkillLevelData data;
      WzProperty add_dam_prop;
      const size_t summon_start = mob_skill_summons_.size();
      uint64_t seen = 0;
      for (const WzProperty child : level) {
        if (const auto* entry = FindDispatch(kMobSkillDispatch, child.name())) {
          const uint64_t mask = uint64_t{1} << entry->bit;
          if ((seen & mask) != 0U) {
            continue;
          }
          seen |= mask;
          switch (entry->kind) {
            case MobSkillDispatchEntry::Kind::kInt:
              data.*entry->int_member = child.GetInt(0);
              break;
            case MobSkillDispatchEntry::Kind::kSummonEffect:
              data.summon_effect = child.GetInt(0);
              data.has_summon_effect = child.GetInt(-1) != -1;
              break;
            case MobSkillDispatchEntry::Kind::kFieldScript:
              data.has_field_script = child.GetInt(0) != 0;
              break;
            case MobSkillDispatchEntry::Kind::kString:
              data.*entry->str_member = child.GetString();
              break;
            case MobSkillDispatchEntry::Kind::kLt:
              data.lt = child.GetVector();
              break;
            case MobSkillDispatchEntry::Kind::kRb:
              data.rb = child.GetVector();
              break;
            case MobSkillDispatchEntry::Kind::kAddDam:
              add_dam_prop = child;
              break;
          }
        } else if (child.type() == WzNodeType::kInt && ParseId(child.name())) {
          mob_skill_summons_.push_back(child.GetInt(0));
        }
      }
      summon_ranges.emplace_back(summon_start,
                                 mob_skill_summons_.size() - summon_start);
      const size_t add_dam_start = mob_skill_add_dams_.size();
      for (const WzProperty add_dam : add_dam_prop) {
        mob_skill_add_dams_.push_back(add_dam.GetInt(0));
      }
      add_dam_ranges.emplace_back(add_dam_start,
                                  mob_skill_add_dams_.size() - add_dam_start);
      mob_skill_levels_.push_back(data);
    }
    MobSkillEntry entry;
    entry.skill_id_ = *skill_id;
    mob_skills_.push_back(entry);
  }
  mob_skill_summons_.shrink_to_fit();
  mob_skill_add_dams_.shrink_to_fit();
  for (size_t i = 0; i < mob_skill_levels_.size(); ++i) {
    mob_skill_levels_[i].summons =
        std::span(mob_skill_summons_)
            .subspan(summon_ranges[i].first, summon_ranges[i].second);
    mob_skill_levels_[i].add_dam =
        std::span(mob_skill_add_dams_)
            .subspan(add_dam_ranges[i].first, add_dam_ranges[i].second);
  }
  mob_skill_levels_.shrink_to_fit();
  for (size_t i = 0; i < mob_skills_.size(); ++i) {
    mob_skills_[i].levels_ =
        std::span(mob_skill_levels_)
            .subspan(level_ranges[i].first, level_ranges[i].second);
  }
  std::ranges::sort(mob_skills_, {}, &MobSkillEntry::skill_id_);
  mob_skills_.shrink_to_fit();
  mob_skill_ids_.reserve(mob_skills_.size());
  for (const MobSkillEntry& entry : mob_skills_) {
    mob_skill_ids_.push_back(entry.skill_id_);
  }
}

bool SkillInfo::IsFinalAttackSkill(const int32_t skill_id) const {
  return std::ranges::binary_search(final_attack_skills_, skill_id);
}

int32_t SkillInfo::GetExceedSkillParent(const int32_t skill_id) const {
  const auto found = std::ranges::lower_bound(
      exceed_parents_, skill_id, {}, &std::pair<int32_t, int32_t>::first);
  return found != exceed_parents_.end() && found->first == skill_id
             ? found->second
             : 0;
}

const SkillInfo& SkillInfo::Get() { return GameData::Get().skill_info(); }

}  // namespace lonems::wz

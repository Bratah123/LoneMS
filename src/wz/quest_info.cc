#include "wz/quest_info.h"

#include <algorithm>
#include <array>
#include <cassert>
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

struct Range {
  uint32_t offset = 0;
  uint32_t count = 0;

  [[nodiscard]] constexpr bool empty() const noexcept { return count == 0; }
};

template <typename T>
std::span<const T> Slice(const std::vector<T>& values, const Range& range) {
  return std::span(values).subspan(range.offset, range.count);
}

template <typename T, typename Make>
Range Collect(std::vector<T>& values, const WzProperty dir, Make make) {
  const auto first = static_cast<uint32_t>(values.size());
  for (const WzProperty entry : dir) {
    values.push_back(make(entry));
  }
  return {.offset = first,
          .count = static_cast<uint32_t>(values.size()) - first};
}

struct FieldRanges {
  Range ints;
  Range strings;
};

struct DemandRanges {
  FieldRanges fields;
  Range jobs;
  Range field_enter;
  Range equip_all_need;
  Range equip_select_need;
  Range pets;
  Range quests;
  Range items;
  Range mobs;
  Range skills;
  Range info_ex;
  bool supported = true;
  bool has_interval = false;
  bool has_gender = false;
  bool has_sub_job_flags = false;
  bool loaded = false;

  [[nodiscard]] bool IsDefaultEmpty() const noexcept {
    return fields.ints.empty() && fields.strings.empty() && jobs.empty() &&
           field_enter.empty() && equip_all_need.empty() &&
           equip_select_need.empty() && pets.empty() && quests.empty() &&
           items.empty() && mobs.empty() && skills.empty() &&
           info_ex.empty() && supported && !has_interval && !has_gender &&
           !has_sub_job_flags;
  }
};

struct ActRanges {
  FieldRanges fields;
  Range jobs;
  Range items;
  Range skills;
  Range quests;
  Range set_ex;
  Range sp;
  bool supported = true;
  bool has_info = false;
  bool loaded = false;

  [[nodiscard]] bool IsDefaultEmpty() const noexcept {
    return fields.ints.empty() && fields.strings.empty() && jobs.empty() &&
           items.empty() && skills.empty() && quests.empty() &&
           set_ex.empty() && sp.empty() && supported && !has_info;
  }
};

struct QuestRanges {
  FieldRanges fields;
  uint32_t list_offset = 0;
  uint16_t valid_field_count = 0;
  uint16_t delete_item_count = 0;
  uint16_t resigned_quest_count = 0;
  std::array<DemandRanges, 2> demand{};
  std::array<ActRanges, 2> act{};
};

int32_t IntOf(const WzProperty entry) { return entry.GetInt(0); }

QuestRecord RecordOf(const WzProperty entry) {
  QuestRecord rec{};
  uint32_t seen = 0;
  for (const WzProperty c : entry) {
    const std::string_view name = c.name();
    if (name == "id") {
      if ((seen & 1U) == 0) {
        seen |= 1U;
        rec.id = c.GetInt(0);
      }
    } else if (name == "state") {
      if ((seen & 2U) == 0) {
        seen |= 2U;
        rec.state = c.GetInt(0);
      }
    } else if (name == "order") {
      if ((seen & 4U) == 0) {
        seen |= 4U;
        rec.order = c.GetInt(0);
      }
    }
  }
  return rec;
}

QuestItemDemand ItemDemandOf(const WzProperty entry) {
  QuestItemDemand item{};
  uint32_t seen = 0;
  for (const WzProperty c : entry) {
    const std::string_view name = c.name();
    if (name == "id") {
      if ((seen & 1U) == 0) {
        seen |= 1U;
        item.id = c.GetInt(0);
      }
    } else if (name == "count") {
      if ((seen & 2U) == 0) {
        seen |= 2U;
        item.count = c.GetInt(0);
      }
    } else if (name == "order") {
      if ((seen & 4U) == 0) {
        seen |= 4U;
        item.order = c.GetInt(0);
      }
    } else if (name == "secret") {
      if ((seen & 8U) == 0) {
        seen |= 8U;
        item.secret = c.GetInt(0);
      }
    } else if (name == "potentialGrade") {
      if ((seen & 16U) == 0) {
        seen |= 16U;
        item.potential_grade =
            WzInternedString::FromPackageString(c.GetString());
      }
    }
  }
  return item;
}

QuestMobDemand MobDemandOf(const WzProperty entry) {
  QuestMobDemand mob{};
  uint32_t seen = 0;
  for (const WzProperty c : entry) {
    const std::string_view name = c.name();
    if (name == "id") {
      if ((seen & 1U) == 0) {
        seen |= 1U;
        mob.id = c.GetInt(0);
      }
    } else if (name == "count") {
      if ((seen & 2U) == 0) {
        seen |= 2U;
        mob.count = c.GetInt(0);
      }
    } else if (name == "order") {
      if ((seen & 4U) == 0) {
        seen |= 4U;
        mob.order = c.GetInt(0);
      }
    }
  }
  return mob;
}

QuestSkillDemand SkillDemandOf(const WzProperty entry) {
  QuestSkillDemand skill{};
  uint32_t seen = 0;
  for (const WzProperty c : entry) {
    const std::string_view name = c.name();
    if (name == "id") {
      if ((seen & 1U) == 0) {
        seen |= 1U;
        skill.id = c.GetInt(0);
      }
    } else if (name == "acquire") {
      if ((seen & 2U) == 0) {
        seen |= 2U;
        skill.acquire = c.GetInt(0);
      }
    } else if (name == "level") {
      if ((seen & 4U) == 0) {
        seen |= 4U;
        skill.level = c.GetInt(0);
      }
    } else if (name == "levelCondition") {
      if ((seen & 8U) == 0) {
        seen |= 8U;
        skill.level_condition =
            WzInternedString::FromPackageString(c.GetString());
      }
    }
  }
  return skill;
}

QuestInfoExDemand InfoExDemandOf(const WzProperty entry) {
  QuestInfoExDemand ex{};
  uint32_t seen = 0;
  for (const WzProperty c : entry) {
    const std::string_view name = c.name();
    if (name == "value") {
      if ((seen & 1U) == 0) {
        seen |= 1U;
        ex.value = WzInternedString::FromPackageString(c.GetString());
      }
    } else if (name == "cond") {
      if ((seen & 2U) == 0) {
        seen |= 2U;
        ex.cond = c.GetInt(0);
      }
    } else if (name == "order") {
      if ((seen & 4U) == 0) {
        seen |= 4U;
        ex.order = c.GetInt(0);
      }
    } else if (name == "exVariable") {
      if ((seen & 8U) == 0) {
        seen |= 8U;
        ex.ex_variable = WzInternedString::FromPackageString(c.GetString());
      }
    } else if (name == "conditionContent") {
      if ((seen & 16U) == 0) {
        seen |= 16U;
        ex.condition_content =
            WzInternedString::FromPackageString(c.GetString());
      }
    }
  }
  return ex;
}

QuestActSetEx ActSetExOf(const WzProperty entry) {
  QuestActSetEx ex{};
  uint32_t seen = 0;
  for (const WzProperty c : entry) {
    const std::string_view name = c.name();
    if (name == "qrID") {
      if ((seen & 1U) == 0) {
        seen |= 1U;
        ex.qr_id = c.GetInt(0);
      }
    } else if (name == "key") {
      if ((seen & 2U) == 0) {
        seen |= 2U;
        ex.key = WzInternedString::FromPackageString(c.GetString());
      }
    } else if (name == "value") {
      if ((seen & 4U) == 0) {
        seen |= 4U;
        ex.value = WzInternedString::FromPackageString(c.GetString());
      }
    }
  }
  return ex;
}

enum class KeyKind : uint8_t {
  kIntField,
  kStringField,
  kDir,
  kSupportedOnly,
};

constexpr uint8_t kFlagStartSupported = 1U << 0U;
constexpr uint8_t kFlagCompleteSupported = 1U << 1U;
constexpr uint8_t kFlagActSupported = 1U << 2U;
constexpr uint8_t kFlagHasInterval = 1U << 3U;
constexpr uint8_t kFlagHasGender = 1U << 4U;
constexpr uint8_t kFlagHasSubJobFlags = 1U << 5U;
constexpr uint8_t kFlagHasInfo = 1U << 6U;

struct KeyDispatch {
  std::string_view key;
  KeyKind kind = KeyKind::kSupportedOnly;
  uint8_t index = 0;
  uint8_t flags = 0;
};

template <size_t Cap>
struct DispatchTable {
  std::array<KeyDispatch, Cap> entries{};
  size_t size = 0;

  consteval void Add(std::string_view key, KeyKind kind, uint8_t index) {
    entries[size++] = {.key = key, .kind = kind, .index = index, .flags = 0};
  }

  consteval void AddFlag(std::string_view key, uint8_t flag) {
    for (size_t i = 0; i < size; ++i) {
      if (entries[i].key == key) {
        entries[i].flags |= flag;
        return;
      }
    }
    entries[size++] = {
        .key = key, .kind = KeyKind::kSupportedOnly, .index = 0, .flags = flag};
  }

  consteval void Sort() {
    for (size_t i = 1; i < size; ++i) {
      const KeyDispatch cur = entries[i];
      size_t j = i;
      while (j > 0 && cur.key < entries[j - 1].key) {
        entries[j] = entries[j - 1];
        --j;
      }
      entries[j] = cur;
    }
  }

  [[nodiscard]] const KeyDispatch* Find(
      const std::string_view key) const noexcept {
    const auto begin = entries.begin();
    const auto end = entries.begin() + static_cast<ptrdiff_t>(size);
    const auto it = std::lower_bound(
        begin, end, key,
        [](const KeyDispatch& d, const std::string_view k) { return d.key < k; });
    return it != end && it->key == key ? &*it : nullptr;
  }
};

enum class InfoDir : uint8_t {
  kValidField = 0,
  kDeleteItem = 1,
  kResignedTogetherQuest = 2,
  kCount = 3,
};

constexpr auto kInfoSubdirs = std::to_array<std::string_view>({
    "validField",
    "deleteItem",
    "resignedTogetherQuest",
});

enum class DemandDir : uint8_t {
  kJob = 0,
  kFieldEnter,
  kEquipAllNeed,
  kEquipSelectNeed,
  kPet,
  kQuest,
  kItem,
  kMob,
  kSkill,
  kInfoEx,
  kCount,
};

constexpr auto kDemandSubdirs = std::to_array<std::string_view>({
    "job",
    "fieldEnter",
    "equipAllNeed",
    "equipSelectNeed",
    "pet",
    "quest",
    "item",
    "mob",
    "skill",
    "infoex",
});

enum class ActDir : uint8_t {
  kJob = 0,
  kItem,
  kSkill,
  kQuest,
  kSetEx,
  kSp,
  kCount,
};

constexpr auto kActSubdirs = std::to_array<std::string_view>({
    "job",
    "item",
    "skill",
    "quest",
    "setEx",
    "sp",
});

consteval auto MakeInfoDispatch() {
  static_assert(kQuestInfoIntKeys.size() <= 64);
  static_assert(kQuestInfoStringKeys.size() <= 32);
  DispatchTable<64> table;
  for (size_t i = 0; i < kQuestInfoIntKeys.size(); ++i) {
    table.Add(kQuestInfoIntKeys[i], KeyKind::kIntField, static_cast<uint8_t>(i));
  }
  for (size_t i = 0; i < kQuestInfoStringKeys.size(); ++i) {
    table.Add(kQuestInfoStringKeys[i], KeyKind::kStringField,
              static_cast<uint8_t>(i));
  }
  for (size_t i = 0; i < kInfoSubdirs.size(); ++i) {
    table.Add(kInfoSubdirs[i], KeyKind::kDir, static_cast<uint8_t>(i));
  }
  table.Sort();
  return table;
}

consteval auto MakeDemandDispatch() {
  static_assert(kQuestDemandIntKeys.size() <= 64);
  static_assert(kQuestDemandStringKeys.size() <= 32);
  DispatchTable<128> table;
  for (size_t i = 0; i < kQuestDemandIntKeys.size(); ++i) {
    table.Add(kQuestDemandIntKeys[i], KeyKind::kIntField,
              static_cast<uint8_t>(i));
  }
  for (size_t i = 0; i < kQuestDemandStringKeys.size(); ++i) {
    table.Add(kQuestDemandStringKeys[i], KeyKind::kStringField,
              static_cast<uint8_t>(i));
  }
  for (size_t i = 0; i < kDemandSubdirs.size(); ++i) {
    table.Add(kDemandSubdirs[i], KeyKind::kDir, static_cast<uint8_t>(i));
  }
  for (const std::string_view key : kSupportedStartDemandKeys) {
    table.AddFlag(key, kFlagStartSupported);
  }
  for (const std::string_view key : kSupportedCompleteDemandKeys) {
    table.AddFlag(key, kFlagCompleteSupported);
  }
  table.AddFlag("interval", kFlagHasInterval);
  table.AddFlag("gender", kFlagHasGender);
  table.AddFlag("subJobFlags", kFlagHasSubJobFlags);
  table.Sort();
  return table;
}

consteval auto MakeActDispatch() {
  static_assert(kQuestActIntKeys.size() <= 64);
  static_assert(kQuestActStringKeys.size() <= 32);
  DispatchTable<64> table;
  for (size_t i = 0; i < kQuestActIntKeys.size(); ++i) {
    table.Add(kQuestActIntKeys[i], KeyKind::kIntField, static_cast<uint8_t>(i));
  }
  for (size_t i = 0; i < kQuestActStringKeys.size(); ++i) {
    table.Add(kQuestActStringKeys[i], KeyKind::kStringField,
              static_cast<uint8_t>(i));
  }
  for (size_t i = 0; i < kActSubdirs.size(); ++i) {
    table.Add(kActSubdirs[i], KeyKind::kDir, static_cast<uint8_t>(i));
  }
  for (const std::string_view key : kSupportedActKeys) {
    table.AddFlag(key, kFlagActSupported);
  }
  table.AddFlag("info", kFlagHasInfo);
  table.Sort();
  return table;
}

consteval auto MakeActItemDispatch() {
  static_assert(kQuestActItemIntKeys.size() <= 32);
  static_assert(kQuestActItemStringKeys.size() <= 32);
  DispatchTable<32> table;
  for (size_t i = 0; i < kQuestActItemIntKeys.size(); ++i) {
    table.Add(kQuestActItemIntKeys[i], KeyKind::kIntField,
              static_cast<uint8_t>(i));
  }
  for (size_t i = 0; i < kQuestActItemStringKeys.size(); ++i) {
    table.Add(kQuestActItemStringKeys[i], KeyKind::kStringField,
              static_cast<uint8_t>(i));
  }
  for (const std::string_view key : kSupportedActItemKeys) {
    table.AddFlag(key, kFlagActSupported);
  }
  table.AddFlag("gender", kFlagHasGender);
  table.Sort();
  return table;
}

constexpr auto kInfoDispatch = MakeInfoDispatch();
constexpr auto kDemandDispatch = MakeDemandDispatch();
constexpr auto kActDispatch = MakeActDispatch();
constexpr auto kActItemDispatch = MakeActItemDispatch();

void AddIds(std::vector<int32_t>& ids, const WzProperty image) {
  for (const WzProperty quest : image) {
    if (const std::optional<int32_t> id = ParseId(quest.name())) {
      ids.push_back(*id);
    }
  }
}

void RecordUnsupportedKey(std::vector<QuestKeyCount>& counts,
                          const std::string_view key) {
  for (QuestKeyCount& entry : counts) {
    if (entry.key == key) {
      ++entry.count;
      return;
    }
  }
  counts.push_back({.key = key, .count = 1});
}

void FinalizeKeyCounts(std::vector<QuestKeyCount>& counts) {
  std::ranges::sort(counts, {}, &QuestKeyCount::key);
  counts.shrink_to_fit();
}

uint16_t ClampCount16(const uint32_t count) {
  return count <= std::numeric_limits<uint16_t>::max()
             ? static_cast<uint16_t>(count)
             : std::numeric_limits<uint16_t>::max();
}

uint16_t CheckedU16(const uint32_t value, const char* what) {
  if (value > std::numeric_limits<uint16_t>::max()) {
    throw std::runtime_error(
        std::format("QuestInfo {} overflowed uint16 ({})", what, value));
  }
  return static_cast<uint16_t>(value);
}

uint8_t CheckedU8(const uint32_t value, const char* what) {
  if (value > std::numeric_limits<uint8_t>::max()) {
    throw std::runtime_error(
        std::format("QuestInfo {} overflowed uint8 ({})", what, value));
  }
  return static_cast<uint8_t>(value);
}

}  // namespace

class QuestInfo::Builder {
 public:
  explicit Builder(detail::QuestStorage& storage) : storage_(storage) {}

  void Build(const WzProperty root) {
    const WzProperty info_img = root["QuestInfo.img"];
    const WzProperty check_img = root["Check.img"];
    const WzProperty act_img = root["Act.img"];

    std::vector<int32_t>& ids = storage_.quest_ids;
    ids.reserve(static_cast<size_t>(info_img.child_count()) +
                static_cast<size_t>(check_img.child_count()) +
                static_cast<size_t>(act_img.child_count()));
    AddIds(ids, info_img);
    AddIds(ids, check_img);
    AddIds(ids, act_img);
    std::ranges::sort(ids);
    const auto [last, end] = std::ranges::unique(ids);
    ids.erase(last, end);
    ids.shrink_to_fit();

    storage_.index_by_u16.fill(detail::kNoQuestIndex);
    storage_.use_u16_lut = ids.size() < detail::kNoQuestIndex;
    if (storage_.use_u16_lut) {
      for (size_t i = 0; i < ids.size(); ++i) {
        const int32_t id = ids[i];
        if (id >= 0 && std::cmp_less(id, kQuestIdCount)) {
          storage_.index_by_u16[static_cast<size_t>(id)] =
              static_cast<uint16_t>(i);
        }
      }
    }

    storage_.quests.resize(ids.size());
    ranges_.resize(ids.size());
    for (size_t i = 0; i < ids.size(); ++i) {
      storage_.quests[i].storage_ = &storage_;
      storage_.quests[i].quest_id_ = ids[i];
    }

    storage_.int_field_keys.reserve(ids.size() * 6);
    storage_.int_field_values.reserve(ids.size() * 6);
    storage_.string_field_keys.reserve(ids.size() * 4);
    storage_.string_field_offsets.reserve(ids.size() * 4);
    storage_.ints.reserve(ids.size() * 2);

    for (const WzProperty quest : info_img) {
      if (const auto index = IndexOf(quest.name())) {
        LoadInfo(*index, quest);
      }
    }
    for (const WzProperty quest : check_img) {
      if (const auto index = IndexOf(quest.name())) {
        for (const WzProperty phase : quest) {
          const std::string_view pname = phase.name();
          if (pname == "0") {
            LoadDemand(*index, 0, phase);
          } else if (pname == "1") {
            LoadDemand(*index, 1, phase);
          } else if (const std::optional<int32_t> which = ParseId(pname);
                     which && (*which == 0 || *which == 1)) {
            LoadDemand(*index, static_cast<size_t>(*which), phase);
          }
        }
      }
    }
    for (const WzProperty quest : act_img) {
      if (const auto index = IndexOf(quest.name())) {
        for (const WzProperty phase : quest) {
          const std::string_view pname = phase.name();
          if (pname == "0") {
            LoadAct(*index, 0, phase);
          } else if (pname == "1") {
            LoadAct(*index, 1, phase);
          } else if (const std::optional<int32_t> which = ParseId(pname);
                     which && (*which == 0 || *which == 1)) {
            LoadAct(*index, static_cast<size_t>(*which), phase);
          }
        }
      }
    }
    Finalize();
  }

  private:
  void PushStringField(const uint8_t field_index,
                       const std::string_view value) {
    if (value.empty() || storage_.string_base == nullptr) {
      return;
    }
    const std::ptrdiff_t delta = value.data() - storage_.string_base;
    if (delta < 0 ||
        std::cmp_greater(delta, std::numeric_limits<uint32_t>::max())) {
      throw std::runtime_error("Quest.wz string offset out of uint32 range");
    }
    storage_.string_field_keys.push_back(field_index);
    storage_.string_field_offsets.push_back(static_cast<uint32_t>(delta));
  }

  [[nodiscard]] std::optional<size_t> IndexOf(
      const std::string_view name) const noexcept {
    const std::optional<int32_t> id = ParseId(name);
    if (!id) {
      return std::nullopt;
    }
    if (storage_.use_u16_lut && *id >= 0 &&
        std::cmp_less(*id, kQuestIdCount)) [[likely]] {
      const uint16_t idx = storage_.index_by_u16[static_cast<size_t>(*id)];
      return idx != detail::kNoQuestIndex ? std::optional<size_t>(idx)
                                          : std::nullopt;
    }
    const auto it = std::ranges::lower_bound(storage_.quest_ids, *id);
    if (it == storage_.quest_ids.end() || *it != *id) {
      return std::nullopt;
    }
    return static_cast<size_t>(it - storage_.quest_ids.begin());
  }

  void LoadInfo(const size_t index, const WzProperty quest) {
    QuestRanges& r = ranges_[index];
    r.fields.ints.offset = static_cast<uint32_t>(storage_.int_field_keys.size());
    r.fields.strings.offset =
        static_cast<uint32_t>(storage_.string_field_keys.size());

    std::array<WzProperty, static_cast<size_t>(InfoDir::kCount)> subdirs{};
    uint64_t seen_ints = 0;
    uint32_t seen_strings = 0;
    uint32_t seen_dirs = 0;

    for (const WzProperty child : quest) {
      const KeyDispatch* entry = kInfoDispatch.Find(child.name());
      if (entry == nullptr) {
        continue;
      }
      switch (entry->kind) {
        case KeyKind::kIntField: {
          const uint64_t bit = uint64_t{1} << entry->index;
          if ((seen_ints & bit) == 0) {
            seen_ints |= bit;
            if (const int32_t value = child.GetInt(0); value != 0) {
              storage_.int_field_keys.push_back(entry->index);
              storage_.int_field_values.push_back(value);
            }
          }
          break;
        }
        case KeyKind::kStringField: {
          const uint32_t bit = uint32_t{1} << entry->index;
          if ((seen_strings & bit) == 0) {
            seen_strings |= bit;
            PushStringField(entry->index, child.GetString());
          }
          break;
        }
        case KeyKind::kDir: {
          const uint32_t bit = uint32_t{1} << entry->index;
          if ((seen_dirs & bit) == 0) {
            seen_dirs |= bit;
            subdirs[entry->index] = child;
          }
          break;
        }
        case KeyKind::kSupportedOnly:
          break;
      }
    }

    r.fields.ints.count =
        static_cast<uint32_t>(storage_.int_field_keys.size()) -
        r.fields.ints.offset;
    r.fields.strings.count =
        static_cast<uint32_t>(storage_.string_field_keys.size()) -
        r.fields.strings.offset;

    r.list_offset = static_cast<uint32_t>(storage_.ints.size());
    r.valid_field_count = ClampCount16(
        Collect(storage_.ints,
                subdirs[static_cast<size_t>(InfoDir::kValidField)], IntOf)
            .count);
    r.delete_item_count = ClampCount16(
        Collect(storage_.ints,
                subdirs[static_cast<size_t>(InfoDir::kDeleteItem)], IntOf)
            .count);
    r.resigned_quest_count = ClampCount16(
        Collect(storage_.ints,
                subdirs[static_cast<size_t>(InfoDir::kResignedTogetherQuest)],
                IntOf)
            .count);
  }

  void LoadDemand(const size_t index, const size_t phase,
                  const WzProperty dir) {
    DemandRanges& r = ranges_[index].demand[phase];
    const bool record_coverage = !r.loaded;
    r = DemandRanges{};
    r.loaded = true;
    r.fields.ints.offset = static_cast<uint32_t>(storage_.int_field_keys.size());
    r.fields.strings.offset =
        static_cast<uint32_t>(storage_.string_field_keys.size());

    std::array<WzProperty, static_cast<size_t>(DemandDir::kCount)> subdirs{};
    uint64_t seen_ints = 0;
    uint32_t seen_strings = 0;
    uint32_t seen_dirs = 0;
    const uint8_t supported_bit =
        phase == 0 ? kFlagStartSupported : kFlagCompleteSupported;
    std::vector<QuestKeyCount>& unsupported =
        phase == 0 ? storage_.coverage.unsupported_start_demand
                   : storage_.coverage.unsupported_complete_demand;

    for (const WzProperty child : dir) {
      const std::string_view name = child.name();
      const KeyDispatch* entry = kDemandDispatch.Find(name);
      if (entry == nullptr || (entry->flags & supported_bit) == 0) {
        r.supported = false;
        if (record_coverage) {
          RecordUnsupportedKey(unsupported, name);
        }
      }
      if (entry == nullptr) {
        continue;
      }
      if ((entry->flags & kFlagHasInterval) != 0) {
        r.has_interval = true;
      }
      if ((entry->flags & kFlagHasGender) != 0) {
        r.has_gender = true;
      }
      if ((entry->flags & kFlagHasSubJobFlags) != 0) {
        r.has_sub_job_flags = true;
      }
      switch (entry->kind) {
        case KeyKind::kIntField: {
          const uint64_t bit = uint64_t{1} << entry->index;
          if ((seen_ints & bit) == 0) {
            seen_ints |= bit;
            if (const int32_t value = child.GetInt(0); value != 0) {
              storage_.int_field_keys.push_back(entry->index);
              storage_.int_field_values.push_back(value);
            }
          }
          break;
        }
        case KeyKind::kStringField: {
          const uint32_t bit = uint32_t{1} << entry->index;
          if ((seen_strings & bit) == 0) {
            seen_strings |= bit;
            PushStringField(entry->index, child.GetString());
          }
          break;
        }
        case KeyKind::kDir: {
          const uint32_t bit = uint32_t{1} << entry->index;
          if ((seen_dirs & bit) == 0) {
            seen_dirs |= bit;
            subdirs[entry->index] = child;
          }
          break;
        }
        case KeyKind::kSupportedOnly:
          break;
      }
    }

    r.fields.ints.count =
        static_cast<uint32_t>(storage_.int_field_keys.size()) -
        r.fields.ints.offset;
    r.fields.strings.count =
        static_cast<uint32_t>(storage_.string_field_keys.size()) -
        r.fields.strings.offset;

    r.jobs = Collect(storage_.ints,
                     subdirs[static_cast<size_t>(DemandDir::kJob)], IntOf);
    r.field_enter =
        Collect(storage_.ints,
                subdirs[static_cast<size_t>(DemandDir::kFieldEnter)], IntOf);
    r.equip_all_need =
        Collect(storage_.ints,
                subdirs[static_cast<size_t>(DemandDir::kEquipAllNeed)], IntOf);
    r.equip_select_need = Collect(
        storage_.ints,
        subdirs[static_cast<size_t>(DemandDir::kEquipSelectNeed)], IntOf);
    r.pets = Collect(storage_.ints,
                     subdirs[static_cast<size_t>(DemandDir::kPet)],
                     [](const WzProperty e) { return e.GetInt("id", 0); });
    r.quests =
        Collect(storage_.records,
                subdirs[static_cast<size_t>(DemandDir::kQuest)], RecordOf);
    r.items = Collect(storage_.item_demands,
                      subdirs[static_cast<size_t>(DemandDir::kItem)],
                      ItemDemandOf);
    r.mobs = Collect(storage_.mob_demands,
                     subdirs[static_cast<size_t>(DemandDir::kMob)],
                     MobDemandOf);
    r.skills = Collect(storage_.skill_demands,
                       subdirs[static_cast<size_t>(DemandDir::kSkill)],
                       SkillDemandOf);
    r.info_ex = Collect(storage_.info_ex,
                        subdirs[static_cast<size_t>(DemandDir::kInfoEx)],
                        InfoExDemandOf);
  }

  QuestActItem LoadActItem(const WzProperty e, const bool record_coverage) {
    QuestActItem item;
    std::array<int32_t, kQuestActItemIntKeys.size()> ints{};
    std::array<std::string_view, kQuestActItemStringKeys.size()> strs{};
    uint32_t seen_ints = 0;
    uint32_t seen_strings = 0;

    for (const WzProperty child : e) {
      const std::string_view name = child.name();
      const KeyDispatch* entry = kActItemDispatch.Find(name);
      if (entry == nullptr || (entry->flags & kFlagActSupported) == 0) {
        if (record_coverage) {
          RecordUnsupportedKey(storage_.coverage.unsupported_act_item, name);
        }
      }
      if (entry == nullptr) {
        continue;
      }
      if ((entry->flags & kFlagHasGender) != 0) {
        item.has_gender = true;
      }
      switch (entry->kind) {
        case KeyKind::kIntField: {
          const uint32_t bit = uint32_t{1} << entry->index;
          if ((seen_ints & bit) == 0) {
            seen_ints |= bit;
            ints[entry->index] = child.GetInt(0);
          }
          break;
        }
        case KeyKind::kStringField: {
          const uint32_t bit = uint32_t{1} << entry->index;
          if ((seen_strings & bit) == 0) {
            seen_strings |= bit;
            strs[entry->index] = child.GetString();
          }
          break;
        }
        case KeyKind::kDir:
        case KeyKind::kSupportedOnly:
          break;
      }
    }

    size_t int_idx = 0;
#define LONEMS_QUEST_ASSIGN_INT(accessor, key) item.accessor = ints[int_idx++];
    LONEMS_QUEST_ACT_ITEM_INTS(LONEMS_QUEST_ASSIGN_INT)
#undef LONEMS_QUEST_ASSIGN_INT
    size_t str_idx = 0;
#define LONEMS_QUEST_ASSIGN_STR(accessor, key) \
  item.accessor = WzInternedString::FromPackageString(strs[str_idx++]);
    LONEMS_QUEST_ACT_ITEM_STRINGS(LONEMS_QUEST_ASSIGN_STR)
#undef LONEMS_QUEST_ASSIGN_STR
    return item;
  }

  void LoadAct(const size_t index, const size_t phase, const WzProperty dir) {
    ActRanges& r = ranges_[index].act[phase];
    const bool record_coverage = !r.loaded;
    r = ActRanges{};
    r.loaded = true;
    r.fields.ints.offset = static_cast<uint32_t>(storage_.int_field_keys.size());
    r.fields.strings.offset =
        static_cast<uint32_t>(storage_.string_field_keys.size());

    std::array<WzProperty, static_cast<size_t>(ActDir::kCount)> subdirs{};
    uint64_t seen_ints = 0;
    uint32_t seen_strings = 0;
    uint32_t seen_dirs = 0;

    for (const WzProperty child : dir) {
      const std::string_view name = child.name();
      const KeyDispatch* entry = kActDispatch.Find(name);
      if (entry == nullptr || (entry->flags & kFlagActSupported) == 0) {
        r.supported = false;
        if (record_coverage) {
          RecordUnsupportedKey(storage_.coverage.unsupported_act, name);
        }
      }
      if (entry == nullptr) {
        continue;
      }
      if ((entry->flags & kFlagHasInfo) != 0) {
        r.has_info = true;
      }
      switch (entry->kind) {
        case KeyKind::kIntField: {
          const uint64_t bit = uint64_t{1} << entry->index;
          if ((seen_ints & bit) == 0) {
            seen_ints |= bit;
            if (const int32_t value = child.GetInt(0); value != 0) {
              storage_.int_field_keys.push_back(entry->index);
              storage_.int_field_values.push_back(value);
            }
          }
          break;
        }
        case KeyKind::kStringField: {
          const uint32_t bit = uint32_t{1} << entry->index;
          if ((seen_strings & bit) == 0) {
            seen_strings |= bit;
            PushStringField(entry->index, child.GetString());
          }
          break;
        }
        case KeyKind::kDir: {
          const uint32_t bit = uint32_t{1} << entry->index;
          if ((seen_dirs & bit) == 0) {
            seen_dirs |= bit;
            subdirs[entry->index] = child;
          }
          break;
        }
        case KeyKind::kSupportedOnly:
          break;
      }
    }

    r.fields.ints.count =
        static_cast<uint32_t>(storage_.int_field_keys.size()) -
        r.fields.ints.offset;
    r.fields.strings.count =
        static_cast<uint32_t>(storage_.string_field_keys.size()) -
        r.fields.strings.offset;

    r.jobs = Collect(storage_.ints, subdirs[static_cast<size_t>(ActDir::kJob)],
                     IntOf);
    r.items = Collect(storage_.act_items,
                      subdirs[static_cast<size_t>(ActDir::kItem)],
                      [&](const WzProperty e) {
                        return LoadActItem(e, record_coverage);
                      });
    r.skills = Collect(
        storage_.act_skills, subdirs[static_cast<size_t>(ActDir::kSkill)],
        [&](const WzProperty e) {
          QuestActSkill sk{};
          WzProperty job_dir;
          uint32_t seen = 0;
          for (const WzProperty c : e) {
            const std::string_view cname = c.name();
            if (cname == "id") {
              if ((seen & 1U) == 0) {
                seen |= 1U;
                sk.id = c.GetInt(0);
              }
            } else if (cname == "skillLevel") {
              if ((seen & 2U) == 0) {
                seen |= 2U;
                sk.skill_level = c.GetInt(0);
              }
            } else if (cname == "masterLevel") {
              if ((seen & 4U) == 0) {
                seen |= 4U;
                sk.master_level = c.GetInt(0);
              }
            } else if (cname == "onlyMasterLevel") {
              if ((seen & 8U) == 0) {
                seen |= 8U;
                sk.only_master_level = c.GetInt(0);
              }
            } else if (cname == "acquire") {
              if ((seen & 16U) == 0) {
                seen |= 16U;
                sk.acquire = c.GetInt(0);
              }
            } else if (cname == "job") {
              if ((seen & 32U) == 0) {
                seen |= 32U;
                job_dir = c;
              }
            }
          }
          skill_jobs_.push_back(Collect(storage_.ints, job_dir, IntOf));
          return sk;
        });
    r.quests = Collect(storage_.records,
                       subdirs[static_cast<size_t>(ActDir::kQuest)], RecordOf);
    r.set_ex =
        Collect(storage_.act_set_ex,
                subdirs[static_cast<size_t>(ActDir::kSetEx)], ActSetExOf);
    r.sp = Collect(storage_.act_sp, subdirs[static_cast<size_t>(ActDir::kSp)],
                   [&](const WzProperty e) {
                     QuestActSp sp_entry{};
                     WzProperty job_dir;
                     uint32_t seen = 0;
                     for (const WzProperty c : e) {
                       const std::string_view cname = c.name();
                       if (cname == "sp_value") {
                         if ((seen & 1U) == 0) {
                           seen |= 1U;
                           sp_entry.sp_value = c.GetInt(0);
                         }
                       } else if (cname == "job") {
                         if ((seen & 2U) == 0) {
                           seen |= 2U;
                           job_dir = c;
                         }
                       }
                     }
                     sp_jobs_.push_back(Collect(storage_.ints, job_dir, IntOf));
                     return sp_entry;
                   });
  }

  void Finalize() {
    storage_.quests.shrink_to_fit();
    storage_.ints.shrink_to_fit();
    storage_.int_field_keys.shrink_to_fit();
    storage_.int_field_values.shrink_to_fit();
    storage_.string_field_keys.shrink_to_fit();
    storage_.string_field_offsets.shrink_to_fit();
    storage_.records.shrink_to_fit();
    storage_.item_demands.shrink_to_fit();
    storage_.mob_demands.shrink_to_fit();
    storage_.skill_demands.shrink_to_fit();
    storage_.info_ex.shrink_to_fit();
    storage_.act_items.shrink_to_fit();
    storage_.act_skills.shrink_to_fit();
    storage_.act_set_ex.shrink_to_fit();
    storage_.act_sp.shrink_to_fit();
    FinalizeKeyCounts(storage_.coverage.unsupported_start_demand);
    FinalizeKeyCounts(storage_.coverage.unsupported_complete_demand);
    FinalizeKeyCounts(storage_.coverage.unsupported_act);
    FinalizeKeyCounts(storage_.coverage.unsupported_act_item);

    for (size_t i = 0; i < storage_.act_skills.size(); ++i) {
      storage_.act_skills[i].jobs = Slice(storage_.ints, skill_jobs_[i]);
    }
    for (size_t i = 0; i < storage_.act_sp.size(); ++i) {
      storage_.act_sp[i].jobs = Slice(storage_.ints, sp_jobs_[i]);
    }

    size_t non_empty_demands = 0;
    size_t non_empty_acts = 0;
    for (const QuestRanges& r : ranges_) {
      for (size_t phase = 0; phase < 2; ++phase) {
        if (!r.demand[phase].IsDefaultEmpty()) {
          ++non_empty_demands;
        }
        if (!r.act[phase].IsDefaultEmpty()) {
          ++non_empty_acts;
        }
      }
    }

    storage_.demands.reserve(non_empty_demands + 1);
    storage_.acts.reserve(non_empty_acts + 1);
    {
      QuestDemand empty_demand;
      empty_demand.storage_ = &storage_;
      storage_.demands.push_back(empty_demand);
      QuestAct empty_act;
      empty_act.storage_ = &storage_;
      storage_.acts.push_back(empty_act);
    }

    for (size_t i = 0; i < storage_.quests.size(); ++i) {
      QuestTemplate& q = storage_.quests[i];
      const QuestRanges& r = ranges_[i];
      q.int_offset_ = r.fields.ints.offset;
      q.string_offset_ = r.fields.strings.offset;
      q.int_count_ = static_cast<uint8_t>(r.fields.ints.count);
      q.string_count_ = static_cast<uint8_t>(r.fields.strings.count);
      q.list_offset_ = r.list_offset;
      q.valid_field_count_ = r.valid_field_count;
      q.delete_item_count_ = r.delete_item_count;
      q.resigned_quest_count_ = r.resigned_quest_count;

      for (size_t phase = 0; phase < 2; ++phase) {
        const DemandRanges& dr = r.demand[phase];
        if (dr.IsDefaultEmpty() ||
            storage_.demands.size() > std::numeric_limits<uint16_t>::max()) {
          q.demand_index_[phase] = 0;
        } else {
          assert(storage_.demands.size() <=
                 std::numeric_limits<uint16_t>::max());
          q.demand_index_[phase] =
              static_cast<uint16_t>(storage_.demands.size());
          QuestDemand d;
          assert(dr.field_enter.offset == dr.jobs.offset + dr.jobs.count);
          assert(dr.equip_all_need.offset ==
                 dr.field_enter.offset + dr.field_enter.count);
          assert(dr.equip_select_need.offset ==
                 dr.equip_all_need.offset + dr.equip_all_need.count);
          assert(dr.pets.offset ==
                 dr.equip_select_need.offset + dr.equip_select_need.count);
          d.storage_ = &storage_;
          d.int_offset_ = dr.fields.ints.offset;
          d.string_offset_ = dr.fields.strings.offset;
          d.int_list_offset_ = dr.jobs.offset;
          d.quests_offset_ = CheckedU16(dr.quests.offset, "demand quests offset");
          d.items_offset_ = CheckedU16(dr.items.offset, "demand items offset");
          d.mobs_offset_ = CheckedU16(dr.mobs.offset, "demand mobs offset");
          d.skills_offset_ = CheckedU16(dr.skills.offset, "demand skills offset");
          d.info_ex_offset_ =
              CheckedU16(dr.info_ex.offset, "demand info_ex offset");
          d.int_count_ = CheckedU8(dr.fields.ints.count, "demand int count");
          d.string_count_ =
              CheckedU8(dr.fields.strings.count, "demand string count");
          d.jobs_count_ = CheckedU8(dr.jobs.count, "demand jobs count");
          d.field_enter_count_ =
              CheckedU8(dr.field_enter.count, "demand field_enter count");
          d.equip_all_count_ =
              CheckedU8(dr.equip_all_need.count, "demand equip_all count");
          d.equip_select_count_ =
              CheckedU8(dr.equip_select_need.count, "demand equip_select count");
          d.pets_count_ = CheckedU8(dr.pets.count, "demand pets count");
          d.quests_count_ = CheckedU8(dr.quests.count, "demand quests count");
          d.items_count_ = CheckedU8(dr.items.count, "demand items count");
          d.mobs_count_ = CheckedU8(dr.mobs.count, "demand mobs count");
          d.skills_count_ = CheckedU8(dr.skills.count, "demand skills count");
          d.info_ex_count_ = CheckedU8(dr.info_ex.count, "demand info_ex count");
          d.supported = dr.supported;
          d.has_interval = dr.has_interval;
          d.has_gender = dr.has_gender;
          d.has_sub_job_flags = dr.has_sub_job_flags;
          storage_.demands.push_back(d);
        }

        const ActRanges& ar = r.act[phase];
        if (ar.IsDefaultEmpty() ||
            storage_.acts.size() > std::numeric_limits<uint16_t>::max()) {
          q.act_index_[phase] = 0;
        } else {
          assert(storage_.acts.size() <= std::numeric_limits<uint16_t>::max());
          q.act_index_[phase] = static_cast<uint16_t>(storage_.acts.size());
          QuestAct a;
          a.storage_ = &storage_;
          a.int_offset_ = ar.fields.ints.offset;
          a.string_offset_ = ar.fields.strings.offset;
          a.jobs_offset_ = ar.jobs.offset;
          a.items_offset_ = CheckedU16(ar.items.offset, "act items offset");
          a.skills_offset_ = CheckedU16(ar.skills.offset, "act skills offset");
          a.quests_offset_ = CheckedU16(ar.quests.offset, "act quests offset");
          a.set_ex_offset_ = CheckedU16(ar.set_ex.offset, "act set_ex offset");
          a.sp_offset_ = CheckedU16(ar.sp.offset, "act sp offset");
          a.int_count_ = CheckedU8(ar.fields.ints.count, "act int count");
          a.string_count_ =
              CheckedU8(ar.fields.strings.count, "act string count");
          a.jobs_count_ = CheckedU8(ar.jobs.count, "act jobs count");
          a.items_count_ = CheckedU8(ar.items.count, "act items count");
          a.skills_count_ = CheckedU8(ar.skills.count, "act skills count");
          a.quests_count_ = CheckedU8(ar.quests.count, "act quests count");
          a.set_ex_count_ = CheckedU8(ar.set_ex.count, "act set_ex count");
          a.sp_count_ = CheckedU8(ar.sp.count, "act sp count");
          a.supported = ar.supported;
          a.has_info = ar.has_info;
          storage_.acts.push_back(a);
        }
      }
    }
    storage_.demands.shrink_to_fit();
    storage_.acts.shrink_to_fit();
  }

  detail::QuestStorage& storage_;
  std::vector<QuestRanges> ranges_;
  std::vector<Range> skill_jobs_;
  std::vector<Range> sp_jobs_;
};

QuestInfo QuestInfo::Load(const WzPackage& quest_wz) {
  QuestInfo info;
  info.storage_ = std::make_unique<detail::QuestStorage>();
  info.storage_->string_base =
      quest_wz.node_count() != 0 ? quest_wz.string(0).data() : nullptr;
  Builder(*info.storage_).Build(quest_wz.root());
  for (const QuestTemplate& quest : info.storage_->quests) {
    if (quest.view_medal_item() != 0 && quest.quest_id() >= 0 &&
        std::cmp_less(quest.quest_id(), kQuestIdCount)) {
      info.storage_->view_medal_quests.set(static_cast<size_t>(quest.quest_id()));
    }
  }
  return info;
}

const QuestTemplate* QuestInfo::GetQuestFallback(
    const int32_t quest_id) const noexcept {
  if (!storage_) {
    return nullptr;
  }
  const auto found = std::ranges::lower_bound(storage_->quest_ids, quest_id);
  if (found == storage_->quest_ids.end() || *found != quest_id) {
    return nullptr;
  }
  const auto index = static_cast<size_t>(found - storage_->quest_ids.begin());
  return &storage_->quests[index];
}

const QuestInfo& QuestInfo::Get() { return GameData::Get().quest_info(); }

}  // namespace lonems::wz

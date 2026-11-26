#include "wz/quest_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "util/find.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_loader.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

template <typename T, typename Make>
Range Collect(std::vector<T>& values, WzProperty dir, Make make) {
  const size_t first = values.size();
  for (const WzProperty entry : dir) {
    values.push_back(make(entry));
  }
  return {.offset = first, .count = values.size() - first};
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
  Range npc_speech;
};

struct ActRanges {
  FieldRanges fields;
  Range jobs;
  Range items;
  Range skills;
  Range quests;
  Range set_ex;
  Range sp;
};

struct QuestRanges {
  FieldRanges fields;
  Range valid_fields;
  Range delete_items;
  Range resigned_together_quests;
  std::array<DemandRanges, 2> demand;
  std::array<ActRanges, 2> act;
};

int32_t IntOf(WzProperty entry) { return entry.GetInt(0); }

QuestRecord RecordOf(WzProperty entry) {
  return {.id = entry.GetInt("id", 0),
          .state = entry.GetInt("state", 0),
          .order = entry.GetInt("order", 0)};
}

enum class QuestScalarKind : uint8_t { kInt, kString };

struct QuestScalarKey {
  std::string_view key;
  QuestScalarKind kind = QuestScalarKind::kInt;
  uint8_t field = 0;
};

template <size_t IntCount, size_t StringCount>
consteval std::array<QuestScalarKey, IntCount + StringCount>
BuildSortedQuestScalarKeys(
    const std::array<std::string_view, IntCount>& int_keys,
    const std::array<std::string_view, StringCount>& string_keys) {
  std::array<QuestScalarKey, IntCount + StringCount> entries{};
  for (size_t i = 0; i < IntCount; ++i) {
    entries[i] = {.key = int_keys[i],
                  .kind = QuestScalarKind::kInt,
                  .field = static_cast<uint8_t>(i)};
  }
  for (size_t i = 0; i < StringCount; ++i) {
    entries[IntCount + i] = {.key = string_keys[i],
                             .kind = QuestScalarKind::kString,
                             .field = static_cast<uint8_t>(i)};
  }
  std::ranges::sort(entries, {}, &QuestScalarKey::key);
  return entries;
}

template <size_t N>
consteval std::array<std::string_view, N> BuildSortedQuestKeySet(
    std::array<std::string_view, N> keys) {
  std::ranges::sort(keys);
  return keys;
}

constexpr auto kSortedQuestInfoScalarKeys =
    BuildSortedQuestScalarKeys(kQuestInfoIntKeys, kQuestInfoStringKeys);
constexpr auto kSortedQuestDemandScalarKeys =
    BuildSortedQuestScalarKeys(kQuestDemandIntKeys, kQuestDemandStringKeys);
constexpr auto kSortedQuestActScalarKeys =
    BuildSortedQuestScalarKeys(kQuestActIntKeys, kQuestActStringKeys);
constexpr auto kSortedStartDemandSupported =
    BuildSortedQuestKeySet(kQuestStartDemandSupportedKeys);
constexpr auto kSortedCompleteDemandSupported =
    BuildSortedQuestKeySet(kQuestCompleteDemandSupportedKeys);
constexpr auto kSortedActSupported =
    BuildSortedQuestKeySet(kQuestActSupportedKeys);

QuestDateBound ParseQuestDateBound(const std::string_view text) {
  constexpr size_t kDateMinuteDigits = 12;
  constexpr size_t kDateHourDigits = 10;
  constexpr int64_t kDateHourScale = 100;
  if (text.empty()) {
    return {};
  }
  const std::optional<int64_t> value = util::ParseInt64(text);
  if (!value) {
    return {.present = true, .valid = false};
  }
  if (text.size() == kDateMinuteDigits) {
    return {.value = *value, .present = true, .valid = true};
  }
  if (text.size() == kDateHourDigits) {
    return {.value = *value * kDateHourScale, .present = true, .valid = true};
  }
  return {.present = true, .valid = false};
}

void AddIds(std::vector<int32_t>& ids, WzProperty image) {
  for (const WzProperty quest : image) {
    if (const std::optional<int32_t> id = util::ParseInt32(quest.name())) {
      ids.push_back(*id);
    }
  }
}

}  // namespace

class QuestInfo::Builder {
 public:
  explicit Builder(QuestInfo& info)
      : info_(info),
        seen_scalar_(std::max({kSortedQuestInfoScalarKeys.size(),
                               kSortedQuestDemandScalarKeys.size(),
                               kSortedQuestActScalarKeys.size()}),
                     0) {}

  void Build(WzProperty root) {
    const WzProperty info_img = root["QuestInfo.img"];
    const WzProperty check_img = root["Check.img"];
    const WzProperty act_img = root["Act.img"];
    std::vector<int32_t> ids;
    AddIds(ids, info_img);
    AddIds(ids, check_img);
    AddIds(ids, act_img);
    std::ranges::sort(ids);
    const auto [last, end] = std::ranges::unique(ids);
    ids.erase(last, end);
    info_.quests_.resize(ids.size());
    ranges_.resize(ids.size());
    for (size_t i = 0; i < ids.size(); ++i) {
      info_.quests_[i].quest_id_ = ids[i];
    }
    for (const WzProperty quest : info_img) {
      if (const auto index = IndexOf(ids, quest.name())) {
        LoadInfo(*index, quest);
      }
    }
    for (const WzProperty quest : check_img) {
      if (const auto index = IndexOf(ids, quest.name())) {
        for (const WzProperty phase : quest) {
          const std::optional<int32_t> which = util::ParseInt32(phase.name());
          if (which && (*which == 0 || *which == 1)) {
            LoadDemand(*index, static_cast<size_t>(*which), phase);
          }
        }
      }
    }
    for (const WzProperty quest : act_img) {
      if (const auto index = IndexOf(ids, quest.name())) {
        for (const WzProperty phase : quest) {
          const std::optional<int32_t> which = util::ParseInt32(phase.name());
          if (which && (*which == 0 || *which == 1)) {
            LoadAct(*index, static_cast<size_t>(*which), phase);
          }
        }
      }
    }
    Finalize();
    info_.quest_index_.Build(info_.quests_, &QuestTemplate::quest_id_);
  }

 private:
  static std::optional<size_t> IndexOf(const std::vector<int32_t>& ids,
                                       const std::string_view name) {
    const std::optional<int32_t> id = util::ParseInt32(name);
    if (!id) {
      return std::nullopt;
    }
    return static_cast<size_t>(std::ranges::lower_bound(ids, *id) -
                               ids.begin());
  }

  void RecordScalar(const std::span<const QuestScalarKey> keys,
                    const uint32_t stamp, const WzProperty child) {
    const QuestScalarKey* entry =
        util::FindSorted(keys, child.name(), &QuestScalarKey::key);
    if (entry == nullptr) {
      return;
    }
    const auto slot = static_cast<size_t>(entry - keys.data());
    if (seen_scalar_[slot] == stamp) {
      return;
    }
    seen_scalar_[slot] = stamp;
    if (entry->kind == QuestScalarKind::kInt) {
      if (const int32_t value = child.GetInt(0); value != 0) {
        info_.int_fields_.push_back({.field = entry->field, .value = value});
      }
    } else if (const std::string_view value = child.GetString();
               !value.empty()) {
      info_.string_fields_.push_back({.field = entry->field, .value = value});
    }
  }

  void LoadInfo(const size_t index, WzProperty quest) {
    info_.quests_[index].info_ = quest;
    QuestRanges& r = ranges_[index];
    const uint32_t stamp = ++stamp_;
    r.fields.ints.offset = info_.int_fields_.size();
    r.fields.strings.offset = info_.string_fields_.size();
    uint8_t seen_dirs = 0;
    for (const WzProperty child : quest) {
      const std::string_view name = child.name();
      if (name == "validField") {
        if ((seen_dirs & 1U) == 0) {
          seen_dirs |= 1U;
          r.valid_fields = Collect(info_.ints_, child, IntOf);
        }
      } else if (name == "deleteItem") {
        if ((seen_dirs & 2U) == 0) {
          seen_dirs |= 2U;
          r.delete_items = Collect(info_.ints_, child, IntOf);
        }
      } else if (name == "resignedTogetherQuest") {
        if ((seen_dirs & 4U) == 0) {
          seen_dirs |= 4U;
          r.resigned_together_quests = Collect(info_.ints_, child, IntOf);
        }
      } else {
        RecordScalar(kSortedQuestInfoScalarKeys, stamp, child);
      }
    }
    r.fields.ints.count = info_.int_fields_.size() - r.fields.ints.offset;
    r.fields.strings.count =
        info_.string_fields_.size() - r.fields.strings.offset;
  }

  void LoadDemand(const size_t index, const size_t phase, WzProperty dir) {
    QuestDemand& demand = info_.quests_[index].demand_[phase];
    demand.property = dir;
    demand.supported = true;
    demand.has_interval = false;
    demand.has_gender = false;
    demand.has_sub_job_flags = false;
    demand.start_date = {};
    demand.end_date = {};
    DemandRanges& r = ranges_[index].demand[phase];
    const uint32_t stamp = ++stamp_;
    r.fields.ints.offset = info_.int_fields_.size();
    r.fields.strings.offset = info_.string_fields_.size();
    const std::span<const std::string_view> allowed =
        phase == 0
            ? std::span<const std::string_view>(kSortedStartDemandSupported)
            : std::span<const std::string_view>(kSortedCompleteDemandSupported);
    uint16_t seen_dirs = 0;
    bool seen_start = false;
    bool seen_end = false;
    std::string_view start_text;
    std::string_view end_text;
    for (const WzProperty child : dir) {
      const std::string_view name = child.name();
      if (demand.supported && !std::ranges::binary_search(allowed, name)) {
        demand.supported = false;
      }
      if (name == "interval") {
        demand.has_interval = true;
      } else if (name == "gender") {
        demand.has_gender = true;
      } else if (name == "subJobFlags") {
        demand.has_sub_job_flags = true;
      } else if (name == "start" && !seen_start) {
        seen_start = true;
        start_text = child.GetString();
      } else if (name == "end" && !seen_end) {
        seen_end = true;
        end_text = child.GetString();
      }
      if (name == "job") {
        if ((seen_dirs & (1U << 0)) == 0) {
          seen_dirs |= 1U << 0;
          r.jobs = Collect(info_.ints_, child, IntOf);
        }
      } else if (name == "fieldEnter") {
        if ((seen_dirs & (1U << 1)) == 0) {
          seen_dirs |= 1U << 1;
          r.field_enter = Collect(info_.ints_, child, IntOf);
        }
      } else if (name == "equipAllNeed") {
        if ((seen_dirs & (1U << 2)) == 0) {
          seen_dirs |= 1U << 2;
          r.equip_all_need = Collect(info_.ints_, child, IntOf);
        }
      } else if (name == "equipSelectNeed") {
        if ((seen_dirs & (1U << 3)) == 0) {
          seen_dirs |= 1U << 3;
          r.equip_select_need = Collect(info_.ints_, child, IntOf);
        }
      } else if (name == "pet") {
        if ((seen_dirs & (1U << 4)) == 0) {
          seen_dirs |= 1U << 4;
          r.pets = Collect(info_.ints_, child,
                           [](WzProperty e) { return e.GetInt("id", 0); });
        }
      } else if (name == "quest") {
        if ((seen_dirs & (1U << 5)) == 0) {
          seen_dirs |= 1U << 5;
          r.quests = Collect(info_.records_, child, RecordOf);
        }
      } else if (name == "item") {
        if ((seen_dirs & (1U << 6)) == 0) {
          seen_dirs |= 1U << 6;
          r.items = Collect(info_.item_demands_, child, [](WzProperty e) {
            return QuestItemDemand{
                .id = e.GetInt("id", 0),
                .count = e.GetInt("count", 0),
                .order = e.GetInt("order", 0),
                .secret = e.GetInt("secret", 0),
                .potential_grade = e["potentialGrade"].GetString()};
          });
        }
      } else if (name == "mob") {
        if ((seen_dirs & (1U << 7)) == 0) {
          seen_dirs |= 1U << 7;
          r.mobs = Collect(info_.mob_demands_, child, [](WzProperty e) {
            return QuestMobDemand{.id = e.GetInt("id", 0),
                                  .count = e.GetInt("count", 0),
                                  .order = e.GetInt("order", 0)};
          });
        }
      } else if (name == "skill") {
        if ((seen_dirs & (1U << 8)) == 0) {
          seen_dirs |= 1U << 8;
          r.skills = Collect(info_.skill_demands_, child, [](WzProperty e) {
            return QuestSkillDemand{
                .id = e.GetInt("id", 0),
                .acquire = e.GetInt("acquire", 0),
                .level = e.GetInt("level", 0),
                .level_condition = e["levelCondition"].GetString()};
          });
        }
      } else if (name == "infoex") {
        if ((seen_dirs & (1U << 9)) == 0) {
          seen_dirs |= 1U << 9;
          r.info_ex = Collect(info_.info_ex_, child, [](WzProperty e) {
            return QuestInfoExDemand{
                .value = e["value"].GetString(),
                .cond = e.GetInt("cond", 0),
                .order = e.GetInt("order", 0),
                .ex_variable = e["exVariable"].GetString(),
                .condition_content = e["conditionContent"].GetString()};
          });
        }
      } else if (name == "npcSpeech") {
        if ((seen_dirs & (1U << 10)) == 0) {
          seen_dirs |= 1U << 10;
          r.npc_speech = Collect(info_.npc_speech_, child, [](WzProperty e) {
            return QuestNpcSpeech{.npc = e.GetInt("id", 0),
                                  .order = e.GetInt("order", 0),
                                  .script = e["script"].GetString()};
          });
        }
      } else {
        RecordScalar(kSortedQuestDemandScalarKeys, stamp, child);
      }
    }
    demand.start_date = ParseQuestDateBound(start_text);
    demand.end_date = ParseQuestDateBound(end_text);
    r.fields.ints.count = info_.int_fields_.size() - r.fields.ints.offset;
    r.fields.strings.count =
        info_.string_fields_.size() - r.fields.strings.offset;
  }

  void LoadAct(const size_t index, const size_t phase, WzProperty dir) {
    QuestAct& act = info_.quests_[index].act_[phase];
    act.property = dir;
    act.supported = true;
    act.has_info = false;
    ActRanges& r = ranges_[index].act[phase];
    const uint32_t stamp = ++stamp_;
    r.fields.ints.offset = info_.int_fields_.size();
    r.fields.strings.offset = info_.string_fields_.size();
    uint8_t seen_dirs = 0;
    for (const WzProperty child : dir) {
      const std::string_view name = child.name();
      if (act.supported &&
          !std::ranges::binary_search(kSortedActSupported, name)) {
        act.supported = false;
      }
      if (name == "info") {
        act.has_info = true;
      }
      if (name == "job") {
        if ((seen_dirs & (1U << 0)) == 0) {
          seen_dirs |= 1U << 0;
          r.jobs = Collect(info_.ints_, child, IntOf);
        }
      } else if (name == "item") {
        if ((seen_dirs & (1U << 1)) == 0) {
          seen_dirs |= 1U << 1;
          r.items = Collect(info_.act_items_, child, [](WzProperty e) {
            QuestActItem item;
#define LONEMS_QUEST_LOAD(accessor, key) item.accessor = e.GetInt(key, 0);
            LONEMS_QUEST_ACT_ITEM_INTS(LONEMS_QUEST_LOAD)
#undef LONEMS_QUEST_LOAD
#define LONEMS_QUEST_LOAD(accessor, key) item.accessor = e[key].GetString();
            LONEMS_QUEST_ACT_ITEM_STRINGS(LONEMS_QUEST_LOAD)
#undef LONEMS_QUEST_LOAD
            item.has_gender = e["gender"].valid();
            return item;
          });
        }
      } else if (name == "skill") {
        if ((seen_dirs & (1U << 2)) == 0) {
          seen_dirs |= 1U << 2;
          r.skills = Collect(info_.act_skills_, child, [&](WzProperty e) {
            skill_jobs_.push_back(Collect(info_.ints_, e["job"], IntOf));
            return QuestActSkill{
                .id = e.GetInt("id", 0),
                .skill_level = e.GetInt("skillLevel", 0),
                .master_level = e.GetInt("masterLevel", 0),
                .only_master_level = e.GetInt("onlyMasterLevel", 0),
                .acquire = e.GetInt("acquire", 0),
                .jobs = {}};
          });
        }
      } else if (name == "quest") {
        if ((seen_dirs & (1U << 3)) == 0) {
          seen_dirs |= 1U << 3;
          r.quests = Collect(info_.records_, child, RecordOf);
        }
      } else if (name == "setEx") {
        if ((seen_dirs & (1U << 4)) == 0) {
          seen_dirs |= 1U << 4;
          r.set_ex = Collect(info_.act_set_ex_, child, [](WzProperty e) {
            return QuestActSetEx{.qr_id = e.GetInt("qrID", 0),
                                 .key = e["key"].GetString(),
                                 .value = e["value"].GetString()};
          });
        }
      } else if (name == "sp") {
        if ((seen_dirs & (1U << 5)) == 0) {
          seen_dirs |= 1U << 5;
          r.sp = Collect(info_.act_sp_, child, [&](WzProperty e) {
            sp_jobs_.push_back(Collect(info_.ints_, e["job"], IntOf));
            return QuestActSp{.sp_value = e.GetInt("sp_value", 0), .jobs = {}};
          });
        }
      } else {
        RecordScalar(kSortedQuestActScalarKeys, stamp, child);
      }
    }
    r.fields.ints.count = info_.int_fields_.size() - r.fields.ints.offset;
    r.fields.strings.count =
        info_.string_fields_.size() - r.fields.strings.offset;
  }

  [[nodiscard]] QuestFields Fields(const FieldRanges& ranges) const {
    return {.ints = Slice(info_.int_fields_, ranges.ints),
            .strings = Slice(info_.string_fields_, ranges.strings)};
  }

  void Finalize() {
    info_.ints_.shrink_to_fit();
    info_.int_fields_.shrink_to_fit();
    info_.string_fields_.shrink_to_fit();
    info_.records_.shrink_to_fit();
    info_.item_demands_.shrink_to_fit();
    info_.mob_demands_.shrink_to_fit();
    info_.skill_demands_.shrink_to_fit();
    info_.info_ex_.shrink_to_fit();
    info_.npc_speech_.shrink_to_fit();
    info_.act_items_.shrink_to_fit();
    info_.act_skills_.shrink_to_fit();
    info_.act_set_ex_.shrink_to_fit();
    info_.act_sp_.shrink_to_fit();
    for (size_t i = 0; i < info_.act_skills_.size(); ++i) {
      info_.act_skills_[i].jobs = Slice(info_.ints_, skill_jobs_[i]);
    }
    for (size_t i = 0; i < info_.act_sp_.size(); ++i) {
      info_.act_sp_[i].jobs = Slice(info_.ints_, sp_jobs_[i]);
    }
    for (size_t i = 0; i < info_.quests_.size(); ++i) {
      QuestTemplate& q = info_.quests_[i];
      const QuestRanges& r = ranges_[i];
      q.fields_ = Fields(r.fields);
      q.valid_fields_ = Slice(info_.ints_, r.valid_fields);
      q.delete_items_ = Slice(info_.ints_, r.delete_items);
      q.resigned_together_quests_ =
          Slice(info_.ints_, r.resigned_together_quests);
      for (size_t phase = 0; phase < 2; ++phase) {
        QuestDemand& d = q.demand_[phase];
        const DemandRanges& dr = r.demand[phase];
        d.fields = Fields(dr.fields);
        d.jobs = Slice(info_.ints_, dr.jobs);
        d.field_enter = Slice(info_.ints_, dr.field_enter);
        d.equip_all_need = Slice(info_.ints_, dr.equip_all_need);
        d.equip_select_need = Slice(info_.ints_, dr.equip_select_need);
        d.pets = Slice(info_.ints_, dr.pets);
        d.quests = Slice(info_.records_, dr.quests);
        d.items = Slice(info_.item_demands_, dr.items);
        d.mobs = Slice(info_.mob_demands_, dr.mobs);
        d.skills = Slice(info_.skill_demands_, dr.skills);
        d.info_ex = Slice(info_.info_ex_, dr.info_ex);
        d.npc_speech = Slice(info_.npc_speech_, dr.npc_speech);
        QuestAct& a = q.act_[phase];
        const ActRanges& ar = r.act[phase];
        a.fields = Fields(ar.fields);
        a.jobs = Slice(info_.ints_, ar.jobs);
        a.items = Slice(info_.act_items_, ar.items);
        a.skills = Slice(info_.act_skills_, ar.skills);
        a.quests = Slice(info_.records_, ar.quests);
        a.set_ex = Slice(info_.act_set_ex_, ar.set_ex);
        a.sp = Slice(info_.act_sp_, ar.sp);
      }
    }
  }

  QuestInfo& info_;
  std::vector<uint32_t> seen_scalar_;
  uint32_t stamp_ = 0;
  std::vector<QuestRanges> ranges_;
  std::vector<Range> skill_jobs_;
  std::vector<Range> sp_jobs_;
};

QuestInfo QuestInfo::Load(const WzPackage& quest_wz) {
  QuestInfo info;
  Builder(info).Build(quest_wz.root());
  for (const QuestTemplate& quest : info.quests_) {
    if (quest.view_medal_item() != 0 && quest.quest_id() >= 0 &&
        std::cmp_less(quest.quest_id(), kQuestIdCount)) {
      info.view_medal_quests_.set(static_cast<size_t>(quest.quest_id()));
    }
    for (const QuestItemDemand& item : quest.complete_demand().items) {
      info.complete_demand_items_.push_back(item.id);
    }
  }
  std::ranges::sort(info.complete_demand_items_);
  const auto [first, last] = std::ranges::unique(info.complete_demand_items_);
  info.complete_demand_items_.erase(first, last);
  info.complete_demand_items_.shrink_to_fit();
  return info;
}

bool QuestInfo::IsCompleteDemandItem(const int32_t item_id) const {
  return std::ranges::binary_search(complete_demand_items_, item_id);
}

const QuestTemplate* QuestInfo::GetQuest(const int32_t quest_id) const {
  return quest_index_.Lookup(quests_, quest_id);
}

const QuestInfo& QuestInfo::Get() { return GameData::Get().quest_info(); }

}  // namespace lonems::wz

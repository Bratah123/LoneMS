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
  size_t offset = 0;
  size_t count = 0;
};

template <typename T>
std::span<const T> Slice(const std::vector<T>& values, const Range& range) {
  return std::span(values).subspan(range.offset, range.count);
}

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

void AddIds(std::vector<int32_t>& ids, WzProperty image) {
  for (const WzProperty quest : image) {
    if (const std::optional<int32_t> id = ParseId(quest.name())) {
      ids.push_back(*id);
    }
  }
}

}  // namespace

class QuestInfo::Builder {
 public:
  explicit Builder(QuestInfo& info) : info_(info) {}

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
          const std::optional<int32_t> which = ParseId(phase.name());
          if (which && (*which == 0 || *which == 1)) {
            LoadDemand(*index, static_cast<size_t>(*which), phase);
          }
        }
      }
    }
    for (const WzProperty quest : act_img) {
      if (const auto index = IndexOf(ids, quest.name())) {
        for (const WzProperty phase : quest) {
          const std::optional<int32_t> which = ParseId(phase.name());
          if (which && (*which == 0 || *which == 1)) {
            LoadAct(*index, static_cast<size_t>(*which), phase);
          }
        }
      }
    }
    Finalize();
  }

 private:
  static std::optional<size_t> IndexOf(const std::vector<int32_t>& ids,
                                       const std::string_view name) {
    const std::optional<int32_t> id = ParseId(name);
    if (!id) {
      return std::nullopt;
    }
    return static_cast<size_t>(std::ranges::lower_bound(ids, *id) -
                               ids.begin());
  }

  void LoadInfo(const size_t index, WzProperty quest) {
    info_.quests_[index].info_ = quest;
    QuestRanges& r = ranges_[index];
    r.fields = CollectFields(quest, kQuestInfoIntKeys, kQuestInfoStringKeys);
    r.valid_fields = Collect(info_.ints_, quest["validField"], IntOf);
    r.delete_items = Collect(info_.ints_, quest["deleteItem"], IntOf);
    r.resigned_together_quests =
        Collect(info_.ints_, quest["resignedTogetherQuest"], IntOf);
  }

  void LoadDemand(const size_t index, const size_t phase, WzProperty dir) {
    info_.quests_[index].demand_[phase].property = dir;
    DemandRanges& r = ranges_[index].demand[phase];
    r.fields = CollectFields(dir, kQuestDemandIntKeys, kQuestDemandStringKeys);
    r.jobs = Collect(info_.ints_, dir["job"], IntOf);
    r.field_enter = Collect(info_.ints_, dir["fieldEnter"], IntOf);
    r.equip_all_need = Collect(info_.ints_, dir["equipAllNeed"], IntOf);
    r.equip_select_need = Collect(info_.ints_, dir["equipSelectNeed"], IntOf);
    r.pets = Collect(info_.ints_, dir["pet"],
                     [](WzProperty e) { return e.GetInt("id", 0); });
    r.quests = Collect(info_.records_, dir["quest"], RecordOf);
    r.items = Collect(info_.item_demands_, dir["item"], [](WzProperty e) {
      return QuestItemDemand{
          .id = e.GetInt("id", 0),
          .count = e.GetInt("count", 0),
          .order = e.GetInt("order", 0),
          .secret = e.GetInt("secret", 0),
          .potential_grade = e["potentialGrade"].GetString()};
    });
    r.mobs = Collect(info_.mob_demands_, dir["mob"], [](WzProperty e) {
      return QuestMobDemand{.id = e.GetInt("id", 0),
                            .count = e.GetInt("count", 0),
                            .order = e.GetInt("order", 0)};
    });
    r.skills = Collect(info_.skill_demands_, dir["skill"], [](WzProperty e) {
      return QuestSkillDemand{
          .id = e.GetInt("id", 0),
          .acquire = e.GetInt("acquire", 0),
          .level = e.GetInt("level", 0),
          .level_condition = e["levelCondition"].GetString()};
    });
    r.info_ex = Collect(info_.info_ex_, dir["infoex"], [](WzProperty e) {
      return QuestInfoExDemand{
          .value = e["value"].GetString(),
          .cond = e.GetInt("cond", 0),
          .order = e.GetInt("order", 0),
          .ex_variable = e["exVariable"].GetString(),
          .condition_content = e["conditionContent"].GetString()};
    });
  }

  void LoadAct(const size_t index, const size_t phase, WzProperty dir) {
    info_.quests_[index].act_[phase].property = dir;
    ActRanges& r = ranges_[index].act[phase];
    r.fields = CollectFields(dir, kQuestActIntKeys, kQuestActStringKeys);
    r.jobs = Collect(info_.ints_, dir["job"], IntOf);
    r.items = Collect(info_.act_items_, dir["item"], [](WzProperty e) {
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
    r.skills = Collect(info_.act_skills_, dir["skill"], [&](WzProperty e) {
      skill_jobs_.push_back(Collect(info_.ints_, e["job"], IntOf));
      return QuestActSkill{.id = e.GetInt("id", 0),
                           .skill_level = e.GetInt("skillLevel", 0),
                           .master_level = e.GetInt("masterLevel", 0),
                           .only_master_level = e.GetInt("onlyMasterLevel", 0),
                           .acquire = e.GetInt("acquire", 0),
                           .jobs = {}};
    });
    r.quests = Collect(info_.records_, dir["quest"], RecordOf);
    r.set_ex = Collect(info_.act_set_ex_, dir["setEx"], [](WzProperty e) {
      return QuestActSetEx{.qr_id = e.GetInt("qrID", 0),
                           .key = e["key"].GetString(),
                           .value = e["value"].GetString()};
    });
    r.sp = Collect(info_.act_sp_, dir["sp"], [&](WzProperty e) {
      sp_jobs_.push_back(Collect(info_.ints_, e["job"], IntOf));
      return QuestActSp{.sp_value = e.GetInt("sp_value", 0), .jobs = {}};
    });
  }

  FieldRanges CollectFields(
      WzProperty dir, const std::span<const std::string_view> int_keys,
      const std::span<const std::string_view> string_keys) {
    FieldRanges ranges;
    ranges.ints.offset = info_.int_fields_.size();
    for (size_t i = 0; i < int_keys.size(); ++i) {
      if (const int32_t value = dir.GetInt(int_keys[i], 0); value != 0) {
        info_.int_fields_.push_back(
            {.field = static_cast<uint8_t>(i), .value = value});
      }
    }
    ranges.ints.count = info_.int_fields_.size() - ranges.ints.offset;
    ranges.strings.offset = info_.string_fields_.size();
    for (size_t i = 0; i < string_keys.size(); ++i) {
      if (const std::string_view value = dir[string_keys[i]].GetString();
          !value.empty()) {
        info_.string_fields_.push_back(
            {.field = static_cast<uint8_t>(i), .value = value});
      }
    }
    ranges.strings.count = info_.string_fields_.size() - ranges.strings.offset;
    return ranges;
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
  const auto found = std::ranges::lower_bound(quests_, quest_id, {},
                                              &QuestTemplate::quest_id_);
  return found != quests_.end() && found->quest_id_ == quest_id ? &*found
                                                                : nullptr;
}

const QuestInfo& QuestInfo::Get() { return GameData::Get().quest_info(); }

}  // namespace lonems::wz

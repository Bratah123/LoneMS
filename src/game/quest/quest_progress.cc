#include "game/quest/quest_progress.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "game/quest/quest_act.h"
#include "game/quest/quest_demand.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/quest_info.h"
#include "wz/wz_package.h"

namespace lonems::game::quest {

namespace {

constexpr int32_t kMaxMobCount = 999;
constexpr int32_t kDecimalBase = 10;
// Act.img item keys PlanAct reads, the rest are reported
constexpr auto kSupportedActItemKeys = std::to_array<std::string_view>(
    {"id", "count", "prop", "job", "jobEx", "gender", "period", "dateExpire",
     "order", "potentialGrade"});

using KeyPairs = std::vector<std::pair<int32_t, uint16_t>>;

template <typename Range, typename Value>
void Flatten(std::vector<std::pair<int32_t, Value>>& pairs,
             std::vector<Range>& ranges, std::vector<Value>& values) {
  std::ranges::sort(pairs);
  pairs.erase(std::ranges::unique(pairs).begin(), pairs.end());
  for (const auto& [key, value] : pairs) {
    if (ranges.empty() || ranges.back().key != key) {
      ranges.push_back({.key = key,
                        .first = static_cast<uint32_t>(values.size()),
                        .count = 0});
    }
    ++ranges.back().count;
    values.push_back(value);
  }
}

void CountUnsupported(const wz::WzProperty node,
                      const std::span<const std::string_view> supported,
                      std::map<std::string, int32_t>& counts) {
  for (const wz::WzProperty child : node) {
    if (!std::ranges::contains(supported, child.name())) {
      ++counts[std::string(child.name())];
    }
  }
}

std::string Describe(const std::map<std::string, int32_t>& counts) {
  std::vector<std::pair<int32_t, std::string_view>> sorted;
  sorted.reserve(counts.size());
  for (const auto& [key, count] : counts) {
    sorted.emplace_back(count, key);
  }
  std::ranges::sort(sorted, std::greater{});
  std::string text;
  for (const auto& [count, key] : sorted) {
    text += std::format("{}{} ({})", text.empty() ? "" : ", ", key, count);
  }
  return text.empty() ? std::string("none") : text;
}

}  // namespace

QuestIndex QuestIndex::Build(const wz::QuestInfo& quests,
                             const wz::WzPackage& mob_wz) {
  QuestIndex index;
  KeyPairs mobs;
  KeyPairs items;
  for (const wz::QuestTemplate& quest : quests.quests()) {
    const auto quest_id = static_cast<uint16_t>(quest.quest_id());
    for (const wz::QuestMobDemand& mob : quest.complete_demand().mobs) {
      mobs.emplace_back(mob.id, quest_id);
    }
    for (const wz::QuestItemDemand& item : quest.complete_demand().items) {
      if (item.count > 0) {
        items.emplace_back(item.id, quest_id);
      }
    }
    if (quest.auto_start() != 0 || quest.auto_accept() != 0 ||
        quest.start_demand().normal_auto_start() != 0) {
      index.auto_start_.push_back(quest_id);
    }
  }
  Flatten(mobs, index.mob_ranges_, index.mob_quests_);
  Flatten(items, index.item_ranges_, index.item_quests_);
  std::vector<std::pair<int32_t, int32_t>> members;
  for (const wz::WzProperty image : mob_wz.root()["QuestCountGroup"]) {
    std::string_view name = image.name();
    if (!name.ends_with(".img")) {
      continue;
    }
    name.remove_suffix(4);
    const std::optional<int32_t> group_id = util::ParseInt32(name);
    if (!group_id || index.QuestsByMob(*group_id).empty()) {
      continue;
    }
    for (const wz::WzProperty member : image["info"]) {
      if (util::ParseInt32(member.name())) {
        members.emplace_back(member.GetInt(), *group_id);
      }
    }
  }
  Flatten(members, index.group_ranges_, index.groups_);
  return index;
}

const QuestIndex& QuestIndex::Get() {
  static const QuestIndex index =
      Build(wz::QuestInfo::Get(), *wz::GameData::Get().package("Mob.wz"));
  return index;
}

template <typename Value>
std::span<const Value> QuestIndex::Find(const std::vector<Range>& ranges,
                                        const std::vector<Value>& values,
                                        const int32_t key) {
  const auto found = std::ranges::lower_bound(ranges, key, {}, &Range::key);
  if (found == ranges.end() || found->key != key) {
    return {};
  }
  return std::span(values).subspan(found->first, found->count);
}

std::span<const uint16_t> QuestIndex::QuestsByMob(const int32_t mob_id) const {
  return Find(mob_ranges_, mob_quests_, mob_id);
}

std::span<const int32_t> QuestIndex::QuestCountGroupsOf(
    const int32_t mob_id) const {
  return Find(group_ranges_, groups_, mob_id);
}

std::span<const uint16_t> QuestIndex::QuestsByItem(
    const int32_t item_id) const {
  return Find(item_ranges_, item_quests_, item_id);
}

std::string InitialMobRecord(const wz::QuestDemand& demand) {
  std::string record;
  record.assign(demand.mobs.size() * kMobCountDigits, '0');
  return record;
}

std::optional<std::string> AddMobKill(const std::string_view record,
                                      const wz::QuestDemand& demand,
                                      const int32_t mob_id,
                                      const int32_t count) {
  if (count <= 0) {
    return std::nullopt;
  }
  std::string next(record);
  if (next.size() < demand.mobs.size() * kMobCountDigits) {
    next.resize(demand.mobs.size() * kMobCountDigits, '0');
  }
  bool changed = false;
  for (size_t index = 0; index < demand.mobs.size(); ++index) {
    const wz::QuestMobDemand& mob = demand.mobs[index];
    if (mob.id != mob_id) {
      continue;
    }
    const size_t offset = index * kMobCountDigits;
    int32_t have = 0;
    std::from_chars(next.data() + offset,
                    next.data() + offset + kMobCountDigits, have);
    if (have >= mob.count || have >= kMaxMobCount) {
      continue;
    }
    have = std::min({have + count, mob.count, kMaxMobCount});
    for (size_t digit = kMobCountDigits; digit > 0; --digit) {
      next[offset + digit - 1] = static_cast<char>('0' + (have % kDecimalBase));
      have /= kDecimalBase;
    }
    changed = true;
  }
  return changed ? std::optional(std::move(next)) : std::nullopt;
}

std::string AppendNpcSpeech(const std::string_view talked,
                            const wz::QuestNpcSpeech& entry) {
  std::string next(talked);
  if (!next.empty()) {
    next += kNpcSpeechSeparator;
  }
  next += std::format(
      "{}",
      (static_cast<int64_t>(entry.npc) * kNpcSpeechOrderBase) + entry.order);
  return next;
}

void LogQuestCoverage(const wz::QuestInfo& quests) {
  std::map<std::string, int32_t> start_demand;
  std::map<std::string, int32_t> complete_demand;
  std::map<std::string, int32_t> acts;
  std::map<std::string, int32_t> act_items;
  int32_t refused_start = 0;
  int32_t refused_complete = 0;
  for (const wz::QuestTemplate& quest : quests.quests()) {
    CountUnsupported(quest.start_demand().property, SupportedDemandKeys(true),
                     start_demand);
    CountUnsupported(quest.complete_demand().property,
                     SupportedDemandKeys(false), complete_demand);
    for (const wz::QuestAct* act :
         {&quest.start_act(), &quest.complete_act()}) {
      CountUnsupported(act->property, SupportedActKeys(), acts);
      for (const wz::WzProperty item : act->property["item"]) {
        CountUnsupported(item, kSupportedActItemKeys, act_items);
      }
    }
    if (!IsDemandSupported(quest, true) || !IsActSupported(quest.start_act()) ||
        quest.time_limit2() != 0) {
      ++refused_start;
    }
    if (!IsDemandSupported(quest, false) ||
        !IsActSupported(quest.complete_act())) {
      ++refused_complete;
    }
  }
  util::LogInfo(
      "[Quest] Coverage: {} quests, {} cannot start and {} cannot complete",
      quests.quests().size(), refused_start, refused_complete);
  util::LogInfo("[Quest] Unsupported start demand keys: {}",
                Describe(start_demand));
  util::LogInfo("[Quest] Unsupported complete demand keys: {}",
                Describe(complete_demand));
  util::LogInfo("[Quest] Unsupported act keys: {}", Describe(acts));
  util::LogInfo("[Quest] Act item keys read as plain items: {}",
                Describe(act_items));
}

}  // namespace lonems::game::quest

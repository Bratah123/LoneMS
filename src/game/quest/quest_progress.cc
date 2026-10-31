#include "game/quest/quest_progress.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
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
#include "wz/quest_info.h"

namespace lonems::game::quest {

namespace {

// QuestRecord value: each mob demand's kill count is 3 digits in list order
constexpr size_t kMobCountDigits = 3;
constexpr int32_t kMaxMobCount = 999;
constexpr int32_t kDecimalBase = 10;

using KeyPairs = std::vector<std::pair<int32_t, uint16_t>>;

template <typename Range>
void Flatten(KeyPairs& pairs, std::vector<Range>& ranges,
             std::vector<uint16_t>& quests) {
  std::ranges::sort(pairs);
  pairs.erase(std::ranges::unique(pairs).begin(), pairs.end());
  for (const auto& [key, quest] : pairs) {
    if (ranges.empty() || ranges.back().key != key) {
      ranges.push_back({.key = key,
                        .first = static_cast<uint32_t>(quests.size()),
                        .count = 0});
    }
    ++ranges.back().count;
    quests.push_back(quest);
  }
}

std::string Describe(const std::span<const wz::QuestKeyCount> counts) {
  std::vector<std::pair<int32_t, std::string_view>> sorted;
  sorted.reserve(counts.size());
  for (const wz::QuestKeyCount& entry : counts) {
    sorted.emplace_back(entry.count, entry.key);
  }
  std::ranges::sort(sorted, std::greater{});
  std::string text;
  for (const auto& [count, key] : sorted) {
    text += std::format("{}{} ({})", text.empty() ? "" : ", ", key, count);
  }
  return text.empty() ? std::string("none") : text;
}

}  // namespace

QuestIndex QuestIndex::Build(const wz::QuestInfo& quests) {
  QuestIndex index;
  KeyPairs mobs;
  KeyPairs items;
  for (const wz::QuestTemplate& quest : quests.quests()) {
    const auto quest_id = static_cast<uint16_t>(quest.quest_id());
    for (const wz::QuestMobDemand& mob : quest.complete_demand().mobs()) {
      mobs.emplace_back(mob.id, quest_id);
    }
    for (const wz::QuestItemDemand& item : quest.complete_demand().items()) {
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
  index.auto_start_.shrink_to_fit();
  index.mob_ranges_.shrink_to_fit();
  index.mob_quests_.shrink_to_fit();
  index.item_ranges_.shrink_to_fit();
  index.item_quests_.shrink_to_fit();
  return index;
}

const QuestIndex& QuestIndex::Get() {
  static const QuestIndex index = Build(wz::QuestInfo::Get());
  return index;
}

std::span<const uint16_t> QuestIndex::Find(const std::vector<Range>& ranges,
                                           const std::vector<uint16_t>& quests,
                                           const int32_t key) {
  const auto found = std::ranges::lower_bound(ranges, key, {}, &Range::key);
  if (found == ranges.end() || found->key != key) {
    return {};
  }
  return std::span(quests).subspan(found->first, found->count);
}

std::span<const uint16_t> QuestIndex::QuestsByMob(const int32_t mob_id) const {
  return Find(mob_ranges_, mob_quests_, mob_id);
}

std::span<const uint16_t> QuestIndex::QuestsByItem(
    const int32_t item_id) const {
  return Find(item_ranges_, item_quests_, item_id);
}

std::string InitialMobRecord(const wz::QuestDemand& demand) {
  std::string record;
  record.assign(demand.mobs().size() * kMobCountDigits, '0');
  return record;
}

std::optional<std::string> AddMobKill(const std::string_view record,
                                      const wz::QuestDemand& demand,
                                      const int32_t mob_id,
                                      const int32_t count) {
  if (count <= 0) {
    return std::nullopt;
  }
  const std::span<const wz::QuestMobDemand> mobs = demand.mobs();
  std::string next(record);
  if (next.size() < mobs.size() * kMobCountDigits) {
    next.resize(mobs.size() * kMobCountDigits, '0');
  }
  bool changed = false;
  for (size_t index = 0; index < mobs.size(); ++index) {
    const wz::QuestMobDemand& mob = mobs[index];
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

void LogQuestCoverage(const wz::QuestInfo& quests) {
  int32_t refused_start = 0;
  int32_t refused_complete = 0;
  for (const wz::QuestTemplate& quest : quests.quests()) {
    if (!IsDemandSupported(quest, true) || !IsActSupported(quest.start_act()) ||
        quest.time_limit() != 0 || quest.time_limit2() != 0) {
      ++refused_start;
    }
    if (!IsDemandSupported(quest, false) ||
        !IsActSupported(quest.complete_act())) {
      ++refused_complete;
    }
  }
  const wz::QuestCoverageStats& cov = quests.coverage();
  util::LogInfo(
      "[Quest] Coverage: {} quests, {} cannot start and {} cannot complete",
      quests.quests().size(), refused_start, refused_complete);
  util::LogInfo("[Quest] Unsupported start demand keys: {}",
                Describe(cov.unsupported_start_demand));
  util::LogInfo("[Quest] Unsupported complete demand keys: {}",
                Describe(cov.unsupported_complete_demand));
  util::LogInfo("[Quest] Unsupported act keys: {}",
                Describe(cov.unsupported_act));
  util::LogInfo("[Quest] Act item keys read as plain items: {}",
                Describe(cov.unsupported_act_item));
}

}  // namespace lonems::game::quest

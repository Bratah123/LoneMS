#ifndef LONEMS_GAME_QUEST_QUEST_PROGRESS_H_
#define LONEMS_GAME_QUEST_QUEST_PROGRESS_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "wz/quest_info.h"
#include "wz/wz_package.h"

namespace lonems::game::quest {

// Reverse indexes over Quest.wz, built once from QuestInfo
class QuestIndex {
 public:
  [[nodiscard]] static QuestIndex Build(const wz::QuestInfo& quests,
                                        const wz::WzPackage& mob_wz);
  // Built on the first call. main calls it before any game thread runs
  [[nodiscard]] static const QuestIndex& Get();

  // Quests whose complete demand counts this mob
  [[nodiscard]] std::span<const uint16_t> QuestsByMob(int32_t mob_id) const;
  // Mob.wz QuestCountGroup ids a kill demand names that count this mob
  [[nodiscard]] std::span<const int32_t> QuestCountGroupsOf(
      int32_t mob_id) const;
  // Quests whose complete demand asks for this item
  [[nodiscard]] std::span<const uint16_t> QuestsByItem(int32_t item_id) const;
  // autoStart, autoAccept and normalAutoStart quests the client may request
  [[nodiscard]] std::span<const uint16_t> auto_start_quests() const {
    return auto_start_;
  }

 private:
  struct Range {
    int32_t key = 0;
    uint32_t first = 0;
    uint32_t count = 0;
  };

  template <typename Value>
  [[nodiscard]] static std::span<const Value> Find(
      const std::vector<Range>& ranges, const std::vector<Value>& values,
      int32_t key);

  std::vector<Range> mob_ranges_;
  std::vector<uint16_t> mob_quests_;
  std::vector<Range> group_ranges_;
  std::vector<int32_t> groups_;
  std::vector<Range> item_ranges_;
  std::vector<uint16_t> item_quests_;
  std::vector<uint16_t> auto_start_;
};

// "000" per complete demand mob: the record a kill quest starts with
[[nodiscard]] std::string InitialMobRecord(const wz::QuestDemand& demand);

// The record after count kills of mob_id, nullopt when nothing changed
[[nodiscard]] std::optional<std::string> AddMobKill(
    std::string_view record, const wz::QuestDemand& demand, int32_t mob_id,
    int32_t count);

// The QuestEx NpcSpeech list with the entry's npc * 10 + order appended
[[nodiscard]] std::string AppendNpcSpeech(std::string_view talked,
                                          const wz::QuestNpcSpeech& entry);

// Logs once which Check.img and Act.img keys no quest code reads
void LogQuestCoverage(const wz::QuestInfo& quests);

}  // namespace lonems::game::quest

#endif  // LONEMS_GAME_QUEST_QUEST_PROGRESS_H_

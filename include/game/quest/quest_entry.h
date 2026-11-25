#ifndef LONEMS_GAME_QUEST_QUEST_ENTRY_H_
#define LONEMS_GAME_QUEST_QUEST_ENTRY_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/character/character_records.h"
#include "game/character/timed_record.h"

namespace lonems::game::quest {

// QuestEx keys of one quest record that go back to 0 with their group
struct QuestEntryCounter {
  uint16_t quest_id = 0;
  std::vector<std::string> keys;
};

// Quests the server makes repeatable on the [reset] schedule of server.toml
struct QuestEntryGroup {
  std::string key;
  std::string name;
  character::TimedRecordPeriod period = character::TimedRecordPeriod::kDay;
  std::vector<uint16_t> quests;
  std::vector<QuestEntryCounter> counters;
  std::string record_key;
};

struct QuestEntryLoadResult {
  size_t group_count = 0;
  std::vector<std::string> errors;
};

class QuestEntryInfo {
 public:
  [[nodiscard]] static QuestEntryLoadResult Load(
      const std::filesystem::path& path);
  [[nodiscard]] static const QuestEntryInfo& Get();

  [[nodiscard]] const QuestEntryGroup* Find(std::string_view key) const;
  [[nodiscard]] std::span<const QuestEntryGroup> groups() const {
    return groups_;
  }

 private:
  std::vector<QuestEntryGroup> groups_;
};

[[nodiscard]] std::filesystem::path QuestEntryPathFromEnvironment();

// True until the group is reset in the period that holds now
[[nodiscard]] bool QuestEntryResetDue(
    const character::CharacterRecords& records, const QuestEntryGroup& group,
    std::chrono::system_clock::time_point now);

}  // namespace lonems::game::quest

#endif  // LONEMS_GAME_QUEST_QUEST_ENTRY_H_

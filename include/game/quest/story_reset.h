#ifndef LONEMS_GAME_QUEST_STORY_RESET_H_
#define LONEMS_GAME_QUEST_STORY_RESET_H_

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

namespace lonems::game::character {
class CharacterData;
}

namespace lonems::game::quest {

struct StoryResetQuestExKeys {
  uint16_t quest_id = 0;
  std::vector<std::string> keys;
};

struct StoryResetGroup {
  std::string key;
  std::string name;
  character::TimedRecordPeriod period = character::TimedRecordPeriod::kWeek;
  std::vector<uint16_t> required_completed;
  std::vector<uint16_t> quests;
  std::vector<StoryResetQuestExKeys> quest_ex_keys;
  std::vector<std::string> clear_timed;
  std::string record_key;
};

struct StoryResetLoadResult {
  size_t group_count = 0;
  std::vector<std::string> errors;
};

class StoryResetTable {
 public:
  [[nodiscard]] static StoryResetLoadResult Load(
      const std::filesystem::path& path);
  [[nodiscard]] static const StoryResetTable& Get();

  [[nodiscard]] const StoryResetGroup* Find(std::string_view key) const;
  [[nodiscard]] std::span<const StoryResetGroup> groups() const {
    return groups_;
  }

 private:
  std::vector<StoryResetGroup> groups_;
};

[[nodiscard]] std::filesystem::path StoryResetPathFromEnvironment();

[[nodiscard]] bool StoryResetUsedThisPeriod(
    const character::CharacterRecords& records, const StoryResetGroup& group,
    std::chrono::system_clock::time_point now);

[[nodiscard]] bool StoryResetRequirementsMet(
    const character::CharacterData& character, const StoryResetGroup& group);

}

#endif

#ifndef LONEMS_GAME_FIELD_PARTY_QUEST_PQ_ENTRY_H_
#define LONEMS_GAME_FIELD_PARTY_QUEST_PQ_ENTRY_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/timed_record.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

enum class PqEntryStorage : uint8_t {
  kTimedRecord,
  kDailyChallenge,
  kQuestEx,
};

struct PqEntryGroup {
  std::string key;
  std::string name;
  int32_t limit = 0;
  character::TimedRecordPeriod period = character::TimedRecordPeriod::kDay;
  int32_t pquest = 0;
  uint16_t daily_challenge = 0;
  uint16_t quest = 0;
  std::string record_key;
  PqEntryStorage storage = PqEntryStorage::kTimedRecord;
};

struct PqEntryLoadResult {
  size_t group_count = 0;
  std::vector<std::string> errors;
};

class PqEntryInfo {
 public:
  [[nodiscard]] static PqEntryLoadResult Load(
      const std::filesystem::path& path);
  [[nodiscard]] static const PqEntryInfo& Get();

  [[nodiscard]] const PqEntryGroup* Find(std::string_view key) const;
  [[nodiscard]] const PqEntryGroup* FindByPQuest(int32_t pquest) const;
  [[nodiscard]] const PqEntryGroup* FindByDailyChallenge(
      uint16_t daily_challenge) const;
  [[nodiscard]] std::span<const PqEntryGroup> groups() const { return groups_; }

 private:
  std::vector<PqEntryGroup> groups_;
};

[[nodiscard]] std::filesystem::path PqEntryPathFromEnvironment();

[[nodiscard]] std::string PqEntryPeriodKey(
    character::TimedRecordPeriod period,
    std::chrono::system_clock::time_point now);

[[nodiscard]] int32_t PqEntriesUsed(const character::CharacterData& data,
                                    const PqEntryGroup& group,
                                    std::chrono::system_clock::time_point now);
[[nodiscard]] int32_t PqEntriesLeft(const character::CharacterData& data,
                                    const PqEntryGroup& group,
                                    std::chrono::system_clock::time_point now);
void CountPqEntry(user::User& user, const PqEntryGroup& group,
                  std::chrono::system_clock::time_point now);
void SetPqEntryCount(user::User& user, const PqEntryGroup& group, int32_t count,
                     std::chrono::system_clock::time_point now);
void ResetPqEntry(user::User& user, const PqEntryGroup& group,
                  std::chrono::system_clock::time_point now);
void ResetAllPqEntries(user::User& user,
                       std::chrono::system_clock::time_point now);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_PARTY_QUEST_PQ_ENTRY_H_

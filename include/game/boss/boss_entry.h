#ifndef LONEMS_GAME_BOSS_BOSS_ENTRY_H_
#define LONEMS_GAME_BOSS_BOSS_ENTRY_H_

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

#include "game/character/character_records.h"
#include "game/character/timed_record.h"
#include "wz/waiting_lines_boss_info.h"

namespace lonems::game::character {
class CharacterData;
}

namespace lonems::user {
class User;
}

namespace lonems::game::field {
class FieldInstance;
}

namespace lonems::game::boss {

struct BossClearRequirement {
  std::string group;
  std::string record_key;
  int32_t count = 0;
};

struct BossEntryGroup {
  std::string key;
  std::string record_key;
  std::string clears_record_key;
  std::string name;
  int32_t limit = 0;
  character::TimedRecordPeriod period = character::TimedRecordPeriod::kDay;
  std::chrono::minutes window{};
  int32_t boss_index = 0;
  std::vector<int32_t> difficulties;
  bool count_clears = false;
  std::optional<BossClearRequirement> requires_clears;
  std::vector<uint16_t> requires_any_quest;
  // The level_min / level_max grade of a group with no boss_party
  std::optional<wz::WaitingLinesBossGradeInfo> own_grade;

  [[nodiscard]] bool CoversDifficulty(int32_t difficulty) const;
  [[nodiscard]] bool in_boss_party() const { return !own_grade.has_value(); }
};

// The BossParty.img grade, or the group's own grade at its one difficulty
[[nodiscard]] const wz::WaitingLinesBossGradeInfo* FindBossEntryGrade(
    const BossEntryGroup& group, int32_t difficulty);

enum class BossEntryRefusal : uint8_t {
  kNoEntriesLeft,
  kNotEnoughClears,
  kQuestNotAccepted,
};

struct BossEntryBlock {
  const user::User* user = nullptr;
  BossEntryRefusal refusal = BossEntryRefusal::kNoEntriesLeft;
  int32_t clears_missing = 0;
};

enum class BossEntryTextMarkup : uint8_t {
  kDialog,
  kPlain,
};

struct BossEntryLoadResult {
  size_t group_count = 0;
  std::vector<std::string> errors;
};

class BossEntryInfo {
 public:
  [[nodiscard]] static BossEntryLoadResult Load(
      const std::filesystem::path& path);
  [[nodiscard]] static const BossEntryInfo& Get();

  [[nodiscard]] const BossEntryGroup* Find(std::string_view key) const;
  [[nodiscard]] const BossEntryGroup* FindByGrade(int32_t boss_index,
                                                  int32_t difficulty) const;
  [[nodiscard]] std::span<const BossEntryGroup> groups() const {
    return groups_;
  }

 private:
  std::vector<BossEntryGroup> groups_;
};

[[nodiscard]] std::filesystem::path BossEntryPathFromEnvironment();

[[nodiscard]] int32_t BossEntriesUsed(
    const character::CharacterRecords& records, const BossEntryGroup& group,
    std::chrono::system_clock::time_point now);
[[nodiscard]] int32_t BossEntriesLeft(
    const character::CharacterRecords& records, const BossEntryGroup& group,
    std::chrono::system_clock::time_point now);
[[nodiscard]] int64_t BossClears(const character::CharacterRecords& records,
                                 const BossEntryGroup& group,
                                 std::chrono::system_clock::time_point now);
[[nodiscard]] int32_t BossClearsMissing(
    const character::CharacterRecords& records, const BossEntryGroup& group,
    std::chrono::system_clock::time_point now);
// True when the group lists no quest, or one of them is started or complete
[[nodiscard]] bool MeetsBossEntryQuest(
    const character::CharacterData& character, const BossEntryGroup& group);
void CountBossEntry(user::User& user, const BossEntryGroup& group,
                    std::chrono::system_clock::time_point now);
bool ResetBossEntry(user::User& user, const BossEntryGroup& group);
void CreditBossClear(const field::FieldInstance& instance,
                     const BossEntryGroup& group);

using PartyMemberVisitor = bool (*)(void* context, user::User& member);

user::User* VisitPartyMembersInField(const user::User& user,
                                     PartyMemberVisitor visit, void* context);

template <typename Visit>
  requires std::is_invocable_r_v<bool, const Visit&, user::User&>
user::User* FindPartyMemberInField(const user::User& user, const Visit& visit) {
  using Target = const Visit;
  Target* target = std::addressof(visit);
  return VisitPartyMembersInField(
      user,
      [](void* context, user::User& member) -> bool {
        return std::invoke(**static_cast<Target**>(context), member);
      },
      static_cast<void*>(&target));
}

template <typename Visit>
  requires std::is_invocable_v<const Visit&, user::User&>
void ForEachPartyMemberInField(const user::User& user, const Visit& visit) {
  std::ignore = FindPartyMemberInField(user, [&visit](user::User& member) {
    std::invoke(visit, member);
    return false;
  });
}

[[nodiscard]] std::optional<BossEntryBlock> FirstBossEntryBlocked(
    const user::User& user, const BossEntryGroup& group, bool with_party,
    std::chrono::system_clock::time_point now);
[[nodiscard]] bool MeetsBossGrade(const user::User& user,
                                  const wz::WaitingLinesBossGradeInfo& grade);
[[nodiscard]] const user::User* FirstBossGradeBlocked(
    const user::User& user, const wz::WaitingLinesBossGradeInfo& grade,
    bool with_party);
[[nodiscard]] std::string BossEntryBlockedText(
    const BossEntryGroup& group, std::string_view name,
    const character::CharacterRecords* records,
    std::chrono::system_clock::time_point now);
[[nodiscard]] std::string BossEntryClearsText(const BossEntryGroup& group,
                                              std::string_view name,
                                              int32_t clears_missing,
                                              BossEntryTextMarkup markup);
[[nodiscard]] std::string BossEntryRefusalText(
    const BossEntryGroup& group, const BossEntryBlock& block,
    BossEntryTextMarkup markup, std::chrono::system_clock::time_point now);

[[nodiscard]] std::string TimeUntilText(
    std::chrono::system_clock::time_point at,
    std::chrono::system_clock::time_point now);
[[nodiscard]] std::string TimeUntilResetText(
    character::TimedRecordPeriod period,
    std::chrono::system_clock::time_point now);
[[nodiscard]] std::string BossEntryResetText(
    const BossEntryGroup& group, const character::CharacterRecords* records,
    std::chrono::system_clock::time_point now);
[[nodiscard]] std::string BossEntryResetInText(
    const BossEntryGroup& group, const character::CharacterRecords& records,
    std::chrono::system_clock::time_point now);

}  // namespace lonems::game::boss

#endif

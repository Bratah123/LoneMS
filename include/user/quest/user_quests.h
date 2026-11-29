#ifndef LONEMS_USER_QUEST_USER_QUESTS_H_
#define LONEMS_USER_QUEST_USER_QUESTS_H_

#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/character/timed_record.h"
#include "game/quest/quest_act.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::game::quest {
struct QuestEntryGroup;
}  // namespace lonems::game::quest

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

// Who asked for a quest act and how
struct QuestRequest {
  int32_t npc_template_id = 0;
  // CP 253 mode 2 last u32, the chosen prop -1 reward
  int32_t selection = -1;
  // Scripts skip the demand check, never the act check
  bool force = false;
  bool show_complete_effect = true;
};

enum class QuestActResult : uint8_t {
  kDone,
  kDemandFailed,
  kActFailed,
};

// Running timeLimit quests one user may hold at once
inline constexpr size_t kMaxQuestTimers = 16;

struct QuestActOutcome {
  QuestActResult result = QuestActResult::kDemandFailed;
  // Act.img transferField and portalName, for the caller to warp
  int32_t transfer_field = 0;
  std::string_view portal_name;
};

class UserQuests {
 public:
  explicit UserQuests(User& user);
  UserQuests(const UserQuests&) = delete;
  UserQuests& operator=(const UserQuests&) = delete;
  UserQuests(UserQuests&&) = delete;
  UserQuests& operator=(UserQuests&&) = delete;
  ~UserQuests() = default;
  [[nodiscard]] bool can_notify_announced_quest() const {
    return can_notify_announced_quest_;
  }

  // CP 253 and the quest bindings. Each answers the client itself
  [[nodiscard]] QuestActOutcome StartQuest(const wz::QuestTemplate& quest,
                                           const QuestRequest& request,
                                           int64_t now);
  [[nodiscard]] QuestActOutcome CompleteQuest(const wz::QuestTemplate& quest,
                                              const QuestRequest& request,
                                              int64_t now);
  [[nodiscard]] bool ResignQuest(const wz::QuestTemplate& quest);
  // QuestEx key=value, sent to the client as LP 58 type 12
  void SetQuestEx(uint16_t quest_id, std::string_view key,
                  std::string_view value);
  // A quest's perform record value, sent as LP 58 type 1 state 1
  void SetQuestRecord(uint16_t quest_id, std::string_view value);
  // QuestEx point of a point shop record, clamped to what the client reads
  void SetPointBalance(uint16_t point_quest, int64_t points);
  // Adds to a point shop balance and shows the gain in the chat log
  void GainPoints(uint16_t point_quest, int32_t points,
                  std::string_view currency);
  bool SetTimedRecord(std::string_view key,
                      game::character::TimedRecordPeriod kind, int64_t value,
                      std::chrono::system_clock::time_point now);
  std::optional<int64_t> AddTimedRecord(
      std::string_view key, game::character::TimedRecordPeriod kind,
      int64_t delta, std::chrono::system_clock::time_point now);
  std::optional<int64_t> AddWindowTimedRecord(
      std::string_view key, std::chrono::minutes window, int64_t delta,
      std::chrono::system_clock::time_point now);
  void RemoveTimedRecord(std::string_view key);
  void ClearTimedRecords(std::string_view prefix);
  // Completes the quest with no act, sent as LP 58
  void CompleteQuestWithoutAct(uint16_t quest_id);
  // CUser::OnEffect 0x14659E0 type 14, once for a burst of completions
  void ShowQuestCompleteEffect();
  void ResetQuestWithoutAct(uint16_t quest_id);
  bool RemoveQuestEx(uint16_t quest_id, std::optional<std::string_view> key);
  bool ResetStory(std::string_view key,
                  std::chrono::system_clock::time_point now,
                  bool ignore_period);
  [[nodiscard]] int32_t StoryResetsLeft(
      std::string_view key, std::chrono::system_clock::time_point now) const;
  // Advances the kill count of every started quest that counts the mob
  void OnMobKilled(int32_t mob_id, int32_t count);
  void CountQuestMobKills(int32_t mob_id, int32_t count);
  // CP 449 after its checks: records the entry, then LP 273
  void CompleteNpcSpeech(const wz::QuestTemplate& quest,
                         const wz::QuestNpcSpeech& entry);
  // AddQuestTimer 0x16DF940 appends a window per call, so once per login
  void SendQuestTimers(int64_t now);
  // Resets each timeLimit quest whose deadline passed (LP 587 type 19)
  void UpdateQuestTimers(int64_t now);
  // Resets each quest entry group not yet reset in its current period
  void UpdateQuestEntries(int64_t now);
  // Clears the group's quests and zeroes its counters for this period
  void ResetQuestEntry(const game::quest::QuestEntryGroup& group,
                       std::chrono::system_clock::time_point now);

 private:
  User& user_;
  bool StoreTimedRecord(std::string_view key, uint8_t period_kind,
                        int32_t period, int64_t value,
                        std::chrono::system_clock::time_point now);
  void ApplyQuestAct(const wz::QuestTemplate& quest,
                     const game::quest::QuestActPlan& plan, bool start,
                     const QuestRequest& request, int64_t now);
  void RefuseQuestAct(const wz::QuestTemplate& quest,
                      game::quest::QuestActError error, bool start);
  void LoadQuestTimers();
  [[nodiscard]] bool HasQuestTimerRoom(uint16_t quest_id) const;
  void StartQuestTimer(const wz::QuestTemplate& quest, int64_t now);
  // Drops the timer and its QuestEx deadline. True when one was running
  bool StopQuestTimer(uint16_t quest_id);
  bool can_notify_announced_quest_ = true;
  struct QuestTimer {
    uint16_t quest_id = 0;
    int64_t deadline = 0;
  };
  // Rebuilt from QuestEx timeEnd on the first SendQuestTimers
  std::array<QuestTimer, kMaxQuestTimers> quest_timers_{};
  size_t quest_timer_count_ = 0;
  bool quest_timers_loaded_ = false;
  bool quest_timers_shown_ = false;
  // Unix millis of the next quest entry reset, 0 before the first check
  int64_t next_quest_entry_reset_ = 0;
  // Steady millis of the last quest clear effect, 0 before the first
  int64_t last_complete_effect_at_ = 0;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_QUEST_USER_QUESTS_H_

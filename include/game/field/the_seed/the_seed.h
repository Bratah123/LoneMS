#ifndef LONEMS_GAME_FIELD_THE_SEED_THE_SEED_H_
#define LONEMS_GAME_FIELD_THE_SEED_THE_SEED_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "game/constants/instance/the_seed_constants.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::character {
class CharacterData;
struct TheSeedRecord;
}  // namespace lonems::game::character

namespace lonems::game::field {

class FieldManager;
struct PartyQuestDefinition;

enum class TheSeedPhase : uint8_t {
  kNone = 0,
  // Inside a stretch instance, the clock runs
  kClimbing = 1,
  // On a rest floor, the clock is frozen
  kResting = 2,
  // One practice floor, the clock runs and nothing is paid
  kPractice = 3,
  // Ended: the result waits for the lobby
  kSettling = 4,
};

enum class TheSeedEndReason : uint8_t {
  kNone = 0,
  kCleared = 1,
  kTimeUp = 2,
  kDied = 3,
  kHotline = 4,
  kLeft = 5,
  kDisconnected = 6,
  kCommand = 7,
};

[[nodiscard]] std::string_view TheSeedPhaseName(TheSeedPhase phase);
[[nodiscard]] std::string_view TheSeedEndReasonName(TheSeedEndReason reason);
[[nodiscard]] std::optional<TheSeedEndReason> ParseTheSeedEndReason(
    std::string_view name);

// CUIHazyStoneTimer::IsAbleShowField 0x13EB0B0: the lobby and every floor
[[nodiscard]] constexpr bool IsTheSeedMap(const int32_t field_id) {
  return field_id / constants::kTheSeedMapBlockSize ==
         constants::kTheSeedMapBlock;
}

// 0 for the lobby and its scenes, 1-50 for a floor, -1 outside the tower
[[nodiscard]] constexpr int32_t TheSeedFloorOf(const int32_t field_id) {
  if (!IsTheSeedMap(field_id)) {
    return -1;
  }
  const int32_t floor = (field_id - constants::kTheSeedLobbyField) /
                        constants::kTheSeedFieldsPerFloor;
  return floor <= constants::kTheSeedTopFloor ? floor : -1;
}

[[nodiscard]] constexpr int32_t TheSeedFieldOf(const int32_t floor) {
  return constants::kTheSeedLobbyField +
         floor * constants::kTheSeedFieldsPerFloor;
}

[[nodiscard]] constexpr bool IsTheSeedRestFloor(const int32_t floor) {
  return floor > 0 && floor < constants::kTheSeedTopFloor &&
         floor % constants::kTheSeedRestFloorStep ==
             constants::kTheSeedRestFloorOffset;
}

[[nodiscard]] constexpr bool IsTheSeedBossFloor(const int32_t floor) {
  return floor > 0 && floor <= constants::kTheSeedTopFloor &&
         floor % constants::kTheSeedGuardianFloorStep == 0;
}

[[nodiscard]] constexpr bool IsTheSeedRestField(const int32_t field_id) {
  return IsTheSeedRestFloor(TheSeedFloorOf(field_id));
}

// is_theSeed_boss_field 0xE56A90
[[nodiscard]] constexpr bool IsTheSeedBossField(const int32_t field_id) {
  return IsTheSeedBossFloor(TheSeedFloorOf(field_id));
}

// is_theSeed_field 0x12D8A50: a floor that is neither a rest nor a guardian
[[nodiscard]] constexpr bool IsTheSeedField(const int32_t field_id) {
  const int32_t floor = TheSeedFloorOf(field_id);
  return floor > 0 && !IsTheSeedRestFloor(floor) && !IsTheSeedBossFloor(floor);
}

// Any of floors 1-50, rest and guardian floors included
[[nodiscard]] constexpr bool IsTheSeedFloorField(const int32_t field_id) {
  return TheSeedFloorOf(field_id) > 0;
}

// 1-6: the stretch that holds the floor, or the one a rest floor starts
[[nodiscard]] constexpr int32_t TheSeedStretchOf(const int32_t floor) {
  if (floor < constants::kTheSeedRestFloorOffset) {
    return 1;
  }
  return (floor - constants::kTheSeedRestFloorOffset) /
             constants::kTheSeedRestFloorStep +
         2;
}

// The event script of a stretch 1-6
[[nodiscard]] std::string_view TheSeedEventOf(int32_t stretch);

// Session state of a run. The saved part is the character's TheSeedRecord
struct TheSeedRun {
  std::chrono::steady_clock::time_point synced_at;
  // The floor the daily budget was last charged for
  int32_t charged_floor = 0;
  // The floor last paid, so a reset floor cleared again pays nothing
  int32_t paid_floor = 0;
  // Run time when the current floor was entered
  uint32_t floor_entered_ms = 0;
  // A death that ends the run when the member leaves the floor
  bool died = false;
  // Finley's warning and his arrival on the current floor, once each
  bool finley_warned = false;
  bool finley_sent = false;
  // False for a run the budget does not pay, such as one !oz enter started
  bool charge_budget = true;
  std::chrono::steady_clock::time_point next_check;
};

// The run's saved record, null when there is none
[[nodiscard]] const character::TheSeedRecord* FindTheSeedRecord(
    const character::CharacterData& data);
[[nodiscard]] TheSeedPhase GetTheSeedPhase(const user::User& user);
// The clock now, synced or not
[[nodiscard]] int64_t TheSeedRemainMs(
    const user::User& user, std::chrono::steady_clock::time_point now);
[[nodiscard]] int64_t TheSeedElapsedMs(
    const user::User& user, std::chrono::steady_clock::time_point now);

// QuestEx 42003 and 42000
[[nodiscard]] int64_t TheSeedPoints(const character::CharacterData& data);
[[nodiscard]] int32_t TheSeedBestFloor(const character::CharacterData& data);
[[nodiscard]] int32_t TheSeedBestTime(const character::CharacterData& data);
// slot1..slot5: the stone index, 0 open, -1 locked
[[nodiscard]] std::array<int32_t, constants::kTheSeedSlotCount> TheSeedSlots(
    const character::CharacterData& data);
// Base time plus every equipped pill the data knows
[[nodiscard]] int64_t TheSeedStartMs(const character::CharacterData& data);
[[nodiscard]] int32_t TheSeedBudgetLeft(
    const character::CharacterData& data,
    std::chrono::system_clock::time_point now);
// The 43F log row of a floor: seconds, kills, deaths, pills
[[nodiscard]] std::array<int32_t, 4> TheSeedLogRow(
    const character::CharacterData& data, int32_t floor);

// Returns the value written, capped at 0..9999999
int64_t SetTheSeedPoints(user::User& user, int64_t points);
int64_t AddTheSeedPoints(user::User& user, int64_t delta);
void SetTheSeedBest(user::User& user, int32_t floor, int32_t seconds);
void SetTheSeedSlot(user::User& user, int32_t slot, int32_t value);
// The first lobby visit: slot1 open, slot2-5 locked, existing keys kept
void InitTheSeedSlots(user::User& user);
// The refusal line, else nullopt. The pill is taken on success
[[nodiscard]] std::optional<std::string> EquipTheSeedPill(user::User& user,
                                                          int32_t item_id);
// The refusal line, else nullopt. Takes the points of the next slot
[[nodiscard]] std::optional<std::string> UnlockTheSeedSlot(user::User& user);
void SetTheSeedBudgetUsed(user::User& user, int32_t used,
                          std::chrono::system_clock::time_point now);

// The quest 42008 gate of the stageOut portal
void ShowTheSeedGate(user::User& user, bool open);

// Lobby entry or a rest floor start: the refusal line, else nullopt
[[nodiscard]] std::optional<std::string> CheckTheSeedEntry(
    const user::User& user, bool from_rest);
// A party member the rules admit: the refusal line, else nullopt
[[nodiscard]] std::optional<std::string> CheckTheSeedMember(
    const user::User& member, bool from_rest);
// A lobby practice: the refusal line, else nullopt. any_floor skips 2-40
[[nodiscard]] std::optional<std::string> CheckTheSeedPractice(
    const user::User& user, int32_t floor, bool any_floor);
// The 0-based stage of the floor in its stretch's party quest, else nullopt
[[nodiscard]] std::optional<int32_t> TheSeedStageOf(
    const PartyQuestDefinition& definition, int32_t floor);

// A new run on the user: init time, pills used up. Practice pays nothing
void BeginTheSeedRun(user::User& user, TheSeedPhase phase,
                     std::chrono::steady_clock::time_point now);
// A resting run climbs again
void ResumeTheSeedRun(user::User& user,
                      std::chrono::steady_clock::time_point now);
// A member reached floor 1-50 inside a stretch
void EnterTheSeedFloor(user::User& user, int32_t floor,
                       std::chrono::steady_clock::time_point now);
// Points, EXP, best floor and the gate for a member on a cleared floor
void ClearTheSeedFloor(user::User& user, int32_t floor,
                       std::chrono::steady_clock::time_point now);
void CountTheSeedKill(user::User& user);
// The run leaves its stretch for a rest floor
void RestTheSeedRun(user::User& user, int32_t floor,
                    std::chrono::steady_clock::time_point now);
// Clamped to 0..max_ms, LP 1147 sent
void AddTheSeedTime(user::User& user, int64_t delta_ms,
                    std::chrono::steady_clock::time_point now);
void SetTheSeedTime(user::User& user, int64_t remain_ms,
                    std::chrono::steady_clock::time_point now);

// Computes the result once. True when an instance queued the lobby warp
bool EndTheSeedRun(user::User& user, TheSeedEndReason reason,
                   std::chrono::steady_clock::time_point now, bool warp);
// After the lobby SetField: the box, LP 322, the record dropped
void SettleTheSeedRun(user::User& user);
// Before SetField in any field: attaches a saved run or keeps the result
void OnTheSeedArrival(user::User& user, int32_t field_id,
                      std::chrono::steady_clock::time_point now);
// The held box of a settled run, the refusal line else nullopt
[[nodiscard]] std::optional<std::string> ClaimTheSeedBox(user::User& user);
// The user tick: time out, at most once a second
void UpdateTheSeedClock(user::User& user,
                        std::chrono::steady_clock::time_point now);
// A death on a floor: logged, and the run ends with no lives left
void OnTheSeedUserDied(user::User& user,
                       std::chrono::steady_clock::time_point now);

// LP 1147 for the current state, nothing outside the tower with no run
void SendTheSeedTimer(const user::User& user,
                      std::chrono::steady_clock::time_point now);
// LP 1147 with raw values, for !oz timer
void SendTheSeedTimerRaw(const user::User& user, uint32_t state,
                         uint32_t remain_ms, uint32_t sleep_ms,
                         uint32_t init_ms);
// LP 186 with a tower speaker's portrait
void SendTheSeedNotice(const user::User& user, std::string_view text,
                       int32_t type, std::chrono::milliseconds duration);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_THE_SEED_THE_SEED_H_

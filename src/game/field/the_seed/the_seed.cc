#include "game/field/the_seed/the_seed.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/timed_record.h"
#include "game/constants/instance/the_seed_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/inventory/inventory_change.h"
#include "game/item/lottery_item.h"
#include "game/mob/behavior/the_seed_guardians.h"
#include "game/quest/quest_demand.h"
#include "net/packets/ui_context/user_timer_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/tower_rank_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "world/tower_rank/tower_rank.h"

namespace lonems::game::field {

namespace {

using SeedSteadyTime = std::chrono::steady_clock::time_point;

constexpr size_t kTheSeedLogSecondsOffset = 0;
constexpr size_t kTheSeedLogKillsOffset = 2;
constexpr size_t kTheSeedLogDeathsOffset = 4;
constexpr size_t kTheSeedLogPillsOffset = 6;
constexpr uint32_t kTheSeedLogByteBits = 8;
constexpr uint32_t kTheSeedLogByteMask = 0xFF;
constexpr int64_t kTheSeedPercent = 100;
constexpr int64_t kTheSeedMillisPerSecond =
    std::chrono::milliseconds::period::den;

[[nodiscard]] int64_t TheSeedParseNumber(const std::string_view text,
                                         const int64_t fallback) {
  int64_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (text.empty() || error != std::errc{} ||
      end != text.data() + text.size()) {
    return fallback;
  }
  return value;
}

[[nodiscard]] character::TheSeedRecord* TheSeedMutableRecord(user::User& user) {
  std::vector<character::TheSeedRecord>& rows =
      user.mutable_character_data().mutable_records().the_seed_records;
  return rows.empty() ? nullptr : &rows.front();
}

void TheSeedDropRecord(user::User& user) {
  user.mutable_character_data().mutable_records().the_seed_records.clear();
  user.mutable_the_seed().reset();
  user.MarkDirty();
}

[[nodiscard]] TheSeedPhase TheSeedPhaseOf(
    const character::TheSeedRecord& record) {
  if (record.phase > std::to_underlying(TheSeedPhase::kSettling)) {
    return TheSeedPhase::kNone;
  }
  return static_cast<TheSeedPhase>(record.phase);
}

[[nodiscard]] bool TheSeedClockRuns(const character::TheSeedRecord& record) {
  const TheSeedPhase phase = TheSeedPhaseOf(record);
  return phase == TheSeedPhase::kClimbing || phase == TheSeedPhase::kPractice;
}

[[nodiscard]] int64_t TheSeedSinceSync(const user::User& user,
                                       const character::TheSeedRecord& record,
                                       const SeedSteadyTime now) {
  if (!TheSeedClockRuns(record) || !user.the_seed().has_value()) {
    return 0;
  }
  return std::max<int64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          now - user.the_seed()->synced_at)
          .count(),
      0);
}

[[nodiscard]] uint32_t TheSeedToU32(const int64_t value) {
  return static_cast<uint32_t>(
      std::clamp<int64_t>(value, 0, std::numeric_limits<uint32_t>::max()));
}

[[nodiscard]] uint32_t TheSeedSeconds(const uint32_t ms) {
  return static_cast<uint32_t>(ms / kTheSeedMillisPerSecond);
}

// Folds the time since the last sync into the record
void TheSeedSync(user::User& user, character::TheSeedRecord& record,
                 const SeedSteadyTime now) {
  const int64_t passed = TheSeedSinceSync(user, record, now);
  if (std::optional<TheSeedRun>& run = user.mutable_the_seed();
      run.has_value()) {
    run->synced_at = now;
  }
  if (passed == 0) {
    return;
  }
  record.remain_ms =
      TheSeedToU32(static_cast<int64_t>(record.remain_ms) - passed);
  record.elapsed_ms =
      TheSeedToU32(static_cast<int64_t>(record.elapsed_ms) + passed);
  user.MarkDirty();
}

[[nodiscard]] size_t TheSeedLogOffset(const int32_t floor,
                                      const size_t column) {
  return (static_cast<size_t>(floor - 1) * character::kTheSeedLogRowLength) +
         column;
}

[[nodiscard]] int32_t TheSeedLogRead(const character::TheSeedRecord& record,
                                     const int32_t floor, const size_t column) {
  if (floor < 1 || floor > constants::kTheSeedTopFloor) {
    return 0;
  }
  const size_t offset = TheSeedLogOffset(floor, column);
  if (offset + 1 >= record.log.view().size()) {
    return 0;
  }
  const uint32_t low = record.log.buffer[offset];
  const uint32_t high = record.log.buffer[offset + 1];
  return static_cast<int32_t>(low | (high << kTheSeedLogByteBits));
}

void TheSeedLogWrite(character::TheSeedRecord& record, const int32_t floor,
                     const size_t column, const int64_t value) {
  if (floor < 1 || floor > constants::kTheSeedTopFloor) {
    return;
  }
  const size_t offset = TheSeedLogOffset(floor, column);
  const auto stored = static_cast<uint32_t>(
      std::clamp<int64_t>(value, 0, std::numeric_limits<uint16_t>::max()));
  record.log.buffer[offset] =
      static_cast<uint8_t>(stored & kTheSeedLogByteMask);
  record.log.buffer[offset + 1] =
      static_cast<uint8_t>(stored >> kTheSeedLogByteBits);
  record.log.size =
      static_cast<decltype(record.log.size)>(character::kTheSeedLogLength);
}

void TheSeedLogAdd(character::TheSeedRecord& record, const int32_t floor,
                   const size_t column) {
  TheSeedLogWrite(record, floor, column,
                  int64_t{TheSeedLogRead(record, floor, column)} + 1);
}

[[nodiscard]] std::string_view TheSeedName(const user::User& user) {
  return user.character_data().character_stat().character_name;
}

void TheSeedChat(const user::User& user, const std::string_view text) {
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

[[nodiscard]] bool TheSeedInStretch(const user::User& user,
                                    const int32_t field_id) {
  const Field* field = user.field();
  return IsTheSeedFloorField(field_id) && field != nullptr &&
         field->instance() != nullptr &&
         field->instance()->party_quest() != nullptr;
}

// A settled run outside the lobby: the box waits at Alicia's Soul
void TheSeedHoldBox(user::User& user, character::TheSeedRecord& record) {
  if (record.box_item_id == 0) {
    TheSeedDropRecord(user);
    return;
  }
  const int32_t box = record.box_item_id;
  record = character::TheSeedRecord{};
  record.box_item_id = box;
  user.mutable_the_seed().reset();
  user.MarkDirty();
}

[[nodiscard]] std::optional<size_t> TheSeedFindSlot(
    const std::array<int32_t, constants::kTheSeedSlotCount>& slots,
    const int32_t value) {
  for (size_t index = 0; index < slots.size(); ++index) {
    if (slots[index] == value) {
      return index;
    }
  }
  return std::nullopt;
}

// The member longest on the floor crosses first, so Finley comes to them
void CheckTheSeedFinley(user::User& user, const SeedSteadyTime now) {
  const character::TheSeedRecord* record =
      FindTheSeedRecord(user.character_data());
  Field* field = user.field();
  std::optional<TheSeedRun>& held = user.mutable_the_seed();
  if (record == nullptr || TheSeedPhaseOf(*record) != TheSeedPhase::kClimbing ||
      field == nullptr || !IsTheSeedField(field->field_id()) ||
      TheSeedFloorOf(field->field_id()) != record->floor || !held.has_value() ||
      held->finley_sent) {
    return;
  }
  TheSeedRun& run = *held;
  const int64_t on_floor = TheSeedElapsedMs(user, now) - run.floor_entered_ms;
  if (!run.finley_warned && on_floor >= constants::kTheSeedFinleyWarningMs) {
    run.finley_warned = true;
    TheSeedChat(user,
                "Finley the flying monkey is coming for anyone who stays on "
                "this floor much longer.");
  }
  if (on_floor < constants::kTheSeedFinleyAfterMs) {
    return;
  }
  run.finley_sent = true;
  if (field->CountMobs(constants::kTheSeedFinley) > 0) {
    return;
  }
  const user::FieldPosition& position = user.position();
  const std::optional<ObjectId> finley =
      field->SpawnMob(constants::kTheSeedFinley, position.x, position.y);
  util::LogInfo("[TheSeed] {} stayed {} ms on floor {}: Finley {}",
                user.character_id(), on_floor, record->floor,
                finley.has_value() ? "comes" : "did not spawn");
}

}  // namespace

std::string_view TheSeedPhaseName(const TheSeedPhase phase) {
  switch (phase) {
    case TheSeedPhase::kNone:
      return "none";
    case TheSeedPhase::kClimbing:
      return "climbing";
    case TheSeedPhase::kResting:
      return "resting";
    case TheSeedPhase::kPractice:
      return "practice";
    case TheSeedPhase::kSettling:
      return "settling";
  }
  return "none";
}

std::string_view TheSeedEndReasonName(const TheSeedEndReason reason) {
  switch (reason) {
    case TheSeedEndReason::kNone:
      return "none";
    case TheSeedEndReason::kCleared:
      return "cleared";
    case TheSeedEndReason::kTimeUp:
      return "timeUp";
    case TheSeedEndReason::kDied:
      return "died";
    case TheSeedEndReason::kHotline:
      return "hotline";
    case TheSeedEndReason::kLeft:
      return "left";
    case TheSeedEndReason::kDisconnected:
      return "disconnected";
    case TheSeedEndReason::kCommand:
      return "command";
  }
  return "none";
}

std::optional<TheSeedEndReason> ParseTheSeedEndReason(
    const std::string_view name) {
  for (uint8_t value = std::to_underlying(TheSeedEndReason::kCleared);
       value <= std::to_underlying(TheSeedEndReason::kCommand); ++value) {
    const auto reason = static_cast<TheSeedEndReason>(value);
    if (TheSeedEndReasonName(reason) == name) {
      return reason;
    }
  }
  return std::nullopt;
}

std::string_view TheSeedEventOf(const int32_t stretch) {
  if (stretch < 1 ||
      std::cmp_greater(stretch, constants::kTheSeedEvents.size())) {
    return {};
  }
  return constants::kTheSeedEvents[static_cast<size_t>(stretch - 1)];
}

const character::TheSeedRecord* FindTheSeedRecord(
    const character::CharacterData& data) {
  const std::vector<character::TheSeedRecord>& rows =
      data.records().the_seed_records;
  return rows.empty() ? nullptr : &rows.front();
}

TheSeedPhase GetTheSeedPhase(const user::User& user) {
  const character::TheSeedRecord* record =
      FindTheSeedRecord(user.character_data());
  return record != nullptr ? TheSeedPhaseOf(*record) : TheSeedPhase::kNone;
}

int64_t TheSeedRemainMs(const user::User& user, const SeedSteadyTime now) {
  const character::TheSeedRecord* record =
      FindTheSeedRecord(user.character_data());
  if (record == nullptr) {
    return 0;
  }
  return std::max<int64_t>(static_cast<int64_t>(record->remain_ms) -
                               TheSeedSinceSync(user, *record, now),
                           0);
}

int64_t TheSeedElapsedMs(const user::User& user, const SeedSteadyTime now) {
  const character::TheSeedRecord* record =
      FindTheSeedRecord(user.character_data());
  if (record == nullptr) {
    return 0;
  }
  return static_cast<int64_t>(record->elapsed_ms) +
         TheSeedSinceSync(user, *record, now);
}

int64_t TheSeedPoints(const character::CharacterData& data) {
  return std::clamp<int64_t>(
      TheSeedParseNumber(data.GetQuestEx(constants::kTheSeedPointQuest,
                                         constants::kTheSeedPointKey),
                         0),
      0, constants::kTheSeedPointCap);
}

int32_t TheSeedBestFloor(const character::CharacterData& data) {
  return static_cast<int32_t>(std::clamp<int64_t>(
      TheSeedParseNumber(data.GetQuestEx(constants::kTheSeedPointQuest,
                                         constants::kTheSeedBestFloorKey),
                         0),
      0, constants::kTheSeedTopFloor));
}

int32_t TheSeedBestTime(const character::CharacterData& data) {
  return static_cast<int32_t>(std::clamp<int64_t>(
      TheSeedParseNumber(data.GetQuestEx(constants::kTheSeedPointQuest,
                                         constants::kTheSeedBestTimeKey),
                         0),
      0, std::numeric_limits<int32_t>::max()));
}

std::array<int32_t, constants::kTheSeedSlotCount> TheSeedSlots(
    const character::CharacterData& data) {
  std::array<int32_t, constants::kTheSeedSlotCount> slots{};
  for (size_t index = 0; index < slots.size(); ++index) {
    const int64_t fallback = index == 0 ? constants::kTheSeedSlotOpen
                                        : constants::kTheSeedSlotLocked;
    slots[index] = static_cast<int32_t>(std::clamp<int64_t>(
        TheSeedParseNumber(data.GetQuestEx(constants::kTheSeedSlotQuest,
                                           constants::kTheSeedSlotKeys[index]),
                           fallback),
        std::numeric_limits<int32_t>::min(),
        std::numeric_limits<int32_t>::max()));
  }
  return slots;
}

int64_t TheSeedStartMs(const character::CharacterData& data) {
  int64_t total = constants::kTheSeedBaseMs;
  for (const int32_t stone : TheSeedSlots(data)) {
    if (stone <= constants::kTheSeedSlotOpen) {
      continue;
    }
    if (const constants::TheSeedPill* pill =
            constants::FindTheSeedPillByStone(stone)) {
      total += pill->ms;
    }
  }
  return std::clamp<int64_t>(total, 0, constants::kTheSeedMaxMs);
}

int32_t TheSeedBudgetLeft(const character::CharacterData& data,
                          const std::chrono::system_clock::time_point now) {
  const int64_t used =
      character::GetTimedRecord(data.records(), constants::kTheSeedFloorsRecord,
                                character::TimedRecordPeriod::kDay, now);
  return static_cast<int32_t>(
      std::max<int64_t>(constants::kTheSeedDailyFloors - used, 0));
}

std::array<int32_t, 4> TheSeedLogRow(const character::CharacterData& data,
                                     const int32_t floor) {
  const character::TheSeedRecord* record = FindTheSeedRecord(data);
  if (record == nullptr) {
    return {};
  }
  return {TheSeedLogRead(*record, floor, kTheSeedLogSecondsOffset),
          TheSeedLogRead(*record, floor, kTheSeedLogKillsOffset),
          TheSeedLogRead(*record, floor, kTheSeedLogDeathsOffset),
          TheSeedLogRead(*record, floor, kTheSeedLogPillsOffset)};
}

int64_t SetTheSeedPoints(user::User& user, const int64_t points) {
  const int64_t value =
      std::clamp<int64_t>(points, 0, constants::kTheSeedPointCap);
  user.SetQuestEx(constants::kTheSeedPointQuest, constants::kTheSeedPointKey,
                  std::to_string(value));
  return value;
}

int64_t AddTheSeedPoints(user::User& user, const int64_t delta) {
  return SetTheSeedPoints(user, TheSeedPoints(user.character_data()) + delta);
}

void SetTheSeedBest(user::User& user, const int32_t floor,
                    const int32_t seconds) {
  user.SetQuestEx(
      constants::kTheSeedPointQuest, constants::kTheSeedBestFloorKey,
      std::to_string(std::clamp(floor, 0, constants::kTheSeedTopFloor)));
  user.SetQuestEx(constants::kTheSeedPointQuest, constants::kTheSeedBestTimeKey,
                  std::to_string(std::max(seconds, 0)));
}

void SetTheSeedSlot(user::User& user, const int32_t slot, const int32_t value) {
  if (slot < 1 || std::cmp_greater(slot, constants::kTheSeedSlotCount)) {
    return;
  }
  user.SetQuestEx(constants::kTheSeedSlotQuest,
                  constants::kTheSeedSlotKeys[static_cast<size_t>(slot - 1)],
                  std::to_string(value));
}

void InitTheSeedSlots(user::User& user) {
  for (size_t index = 0; index < constants::kTheSeedSlotCount; ++index) {
    if (!user.character_data()
             .GetQuestEx(constants::kTheSeedSlotQuest,
                         constants::kTheSeedSlotKeys[index])
             .empty()) {
      continue;
    }
    SetTheSeedSlot(user, static_cast<int32_t>(index + 1),
                   index == 0 ? constants::kTheSeedSlotOpen
                              : constants::kTheSeedSlotLocked);
  }
}

std::optional<std::string> EquipTheSeedPill(user::User& user,
                                            const int32_t item_id) {
  const Field* field = user.field();
  if (field == nullptr || field->field_id() != constants::kTheSeedLobbyField) {
    return "Pills can only be set in the Tower of Oz lobby.";
  }
  if (GetTheSeedPhase(user) != TheSeedPhase::kNone) {
    return "Your pills cannot change while a run is under way.";
  }
  const constants::TheSeedPill* pill =
      constants::FindTheSeedPillByItem(item_id);
  if (pill == nullptr) {
    return "That is not a time pill.";
  }
  const std::optional<size_t> open = TheSeedFindSlot(
      TheSeedSlots(user.character_data()), constants::kTheSeedSlotOpen);
  if (!open) {
    return "Every open slot already holds a pill. Ask Alicia's Soul to empty "
           "one.";
  }
  const std::array<inventory::ItemDelta, 1> take{
      inventory::ItemDelta{.item_id = item_id, .count = -1, .date_expire = 0}};
  if (user.ExchangeItems(take, 0, false).has_value()) {
    return "You do not have that pill.";
  }
  SetTheSeedSlot(user, static_cast<int32_t>(*open + 1), pill->stone);
  util::LogInfo("[TheSeed] {} set pill {} (stone {}) in slot {}",
                user.character_id(), item_id, pill->stone, *open + 1);
  SendTheSeedTimer(user, std::chrono::steady_clock::now());
  return std::nullopt;
}

std::optional<std::string> UnlockTheSeedSlot(user::User& user) {
  const Field* field = user.field();
  if (field == nullptr || field->field_id() != constants::kTheSeedLobbyField) {
    return "Slots can only be opened in the Tower of Oz lobby.";
  }
  if (GetTheSeedPhase(user) != TheSeedPhase::kNone) {
    return "Your slots cannot change while a run is under way.";
  }
  const std::optional<size_t> locked = TheSeedFindSlot(
      TheSeedSlots(user.character_data()), constants::kTheSeedSlotLocked);
  if (!locked) {
    return "Every slot is already open.";
  }
  const constants::TheSeedSlotPrice price =
      constants::kTheSeedSlotPrices.at(*locked);
  if (TheSeedBestFloor(user.character_data()) < price.best_floor) {
    return std::format("Clear floor {} first to open slot {}.",
                       price.best_floor, *locked + 1);
  }
  if (TheSeedPoints(user.character_data()) < price.points) {
    return std::format("Slot {} costs {} Oz Points.", *locked + 1,
                       price.points);
  }
  AddTheSeedPoints(user, -price.points);
  SetTheSeedSlot(user, static_cast<int32_t>(*locked + 1),
                 constants::kTheSeedSlotOpen);
  util::LogInfo("[TheSeed] {} opened slot {} for {} points",
                user.character_id(), *locked + 1, price.points);
  SendTheSeedTimer(user, std::chrono::steady_clock::now());
  return std::nullopt;
}

void SetTheSeedBudgetUsed(user::User& user, const int32_t used,
                          const std::chrono::system_clock::time_point now) {
  std::ignore = user.SetTimedRecord(
      constants::kTheSeedFloorsRecord, character::TimedRecordPeriod::kDay,
      std::clamp(used, 0, constants::kTheSeedDailyFloors), now);
}

void ShowTheSeedGate(user::User& user, const bool open) {
  const bool shown = quest::GetQuestState(user.character_data(),
                                          constants::kTheSeedGateQuest) ==
                     quest::QuestState::kPerform;
  if (open == shown) {
    return;
  }
  if (open) {
    user.SetQuestRecord(constants::kTheSeedGateQuest, "");
    return;
  }
  if (!user.character_data_sent()) {
    std::ignore =
        user.mutable_character_data().RemoveQuest(constants::kTheSeedGateQuest);
    user.MarkDirty();
    return;
  }
  user.ResetQuestWithoutAct(constants::kTheSeedGateQuest);
}

std::optional<std::string> CheckTheSeedMember(const user::User& member,
                                              const bool from_rest) {
  const std::string_view name = TheSeedName(member);
  if (member.character_data().character_stat().level <
      constants::kTheSeedEntryLevel) {
    return std::format("{} must be level {} or higher.", name,
                       constants::kTheSeedEntryLevel);
  }
  if (quest::GetQuestState(member.character_data(),
                           constants::kTheSeedRequiredQuest) !=
      quest::QuestState::kComplete) {
    return std::format("{} has not finished Tower Under the Sea yet.", name);
  }
  if (member.dead()) {
    return std::format("{} must be alive.", name);
  }
  const character::TheSeedRecord* record =
      FindTheSeedRecord(member.character_data());
  if (from_rest) {
    const Field* field = member.field();
    if (record == nullptr ||
        TheSeedPhaseOf(*record) != TheSeedPhase::kResting || field == nullptr ||
        TheSeedFieldOf(record->floor) != field->field_id()) {
      return std::format("{} has no resting run on this floor.", name);
    }
    return std::nullopt;
  }
  if (record != nullptr && TheSeedPhaseOf(*record) != TheSeedPhase::kNone) {
    return std::format("{} is already in a run.", name);
  }
  if (record != nullptr && record->box_item_id != 0) {
    return std::format("{} must first claim a Ring Box from Alicia's Soul.",
                       name);
  }
  if (TheSeedBudgetLeft(member.character_data(),
                        std::chrono::system_clock::now()) <= 0) {
    return std::format("{} has no floors left to climb today.", name);
  }
  return std::nullopt;
}

std::optional<std::string> CheckTheSeedEntry(const user::User& user,
                                             const bool from_rest) {
  const Field* field = user.field();
  const int32_t field_id = field != nullptr ? field->field_id() : 0;
  if (from_rest ? !IsTheSeedRestField(field_id)
                : field_id != constants::kTheSeedLobbyField) {
    return from_rest ? "The climb goes on only from a resting floor."
                     : "The climb starts only from the Tower of Oz lobby.";
  }
  const world::party::PartyMembers& party = user.party_members();
  if (party.party_id != 0 && party.leader_id != user.character_id()) {
    return "Only the party leader can lead the party up the tower.";
  }
  return CheckTheSeedMember(user, from_rest);
}

std::optional<std::string> CheckTheSeedPractice(const user::User& user,
                                                const int32_t floor,
                                                const bool any_floor) {
  const Field* field = user.field();
  if (field == nullptr || field->field_id() != constants::kTheSeedLobbyField) {
    return "Practice starts only from the Tower of Oz lobby.";
  }
  if (floor < 1 || floor > constants::kTheSeedTopFloor ||
      IsTheSeedRestFloor(floor) ||
      (!any_floor && (floor < constants::kTheSeedPracticeFloorMin ||
                      floor > constants::kTheSeedPracticeFloorMax ||
                      IsTheSeedBossFloor(floor)))) {
    return std::format(
        "Floor {} cannot be practiced. Pick a floor from {} to {} that is "
        "neither a resting floor nor a guardian's floor.",
        floor, constants::kTheSeedPracticeFloorMin,
        constants::kTheSeedPracticeFloorMax);
  }
  if (user.dead()) {
    return "You must be alive.";
  }
  const character::TheSeedRecord* record =
      FindTheSeedRecord(user.character_data());
  if (record != nullptr && TheSeedPhaseOf(*record) != TheSeedPhase::kNone) {
    return "You are already in a run.";
  }
  if (record != nullptr && record->box_item_id != 0) {
    return "First claim your Ring Box from Alicia's Soul.";
  }
  return std::nullopt;
}

std::optional<int32_t> TheSeedStageOf(const PartyQuestDefinition& definition,
                                      const int32_t floor) {
  for (size_t index = 0; index < definition.stages.size(); ++index) {
    if (TheSeedFloorOf(definition.stages[index].field_id) == floor) {
      return static_cast<int32_t>(index);
    }
  }
  return std::nullopt;
}

void BeginTheSeedRun(user::User& user, const TheSeedPhase phase,
                     const SeedSteadyTime now) {
  const int64_t start = TheSeedStartMs(user.character_data());
  const std::array<int32_t, constants::kTheSeedSlotCount> slots =
      TheSeedSlots(user.character_data());
  std::array<uint8_t, character::kTheSeedPillsLength> pills{};
  size_t pill_count = 0;
  for (size_t index = 0; index < slots.size(); ++index) {
    if (slots[index] <= constants::kTheSeedSlotOpen) {
      continue;
    }
    pills[pill_count++] = static_cast<uint8_t>(
        std::clamp(slots[index], 0,
                   static_cast<int32_t>(std::numeric_limits<uint8_t>::max())));
    SetTheSeedSlot(user, static_cast<int32_t>(index + 1),
                   constants::kTheSeedSlotOpen);
  }
  character::TheSeedRecord record;
  record.phase = std::to_underlying(phase);
  record.remain_ms = TheSeedToU32(start);
  record.init_ms = TheSeedToU32(start);
  record.pills.assign(std::span(pills).first(pill_count));
  const std::array<uint8_t, character::kTheSeedLogLength> empty_log{};
  record.log.assign(empty_log);
  user.mutable_character_data().mutable_records().the_seed_records.assign(
      1, record);
  TheSeedRun run;
  run.synced_at = now;
  user.mutable_the_seed() = run;
  user.MarkDirty();
  util::LogInfo("[TheSeed] {} begins a {} run with {} ms and {} pills",
                user.character_id(), TheSeedPhaseName(phase), start,
                pill_count);
}

void ResumeTheSeedRun(user::User& user, const SeedSteadyTime now) {
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || TheSeedPhaseOf(*record) != TheSeedPhase::kResting) {
    return;
  }
  std::optional<TheSeedRun>& run = user.mutable_the_seed();
  if (!run.has_value()) {
    run.emplace();
  }
  run->synced_at = now;
  record->phase = std::to_underlying(TheSeedPhase::kClimbing);
  user.MarkDirty();
  util::LogInfo("[TheSeed] {} climbs on from floor {} with {} ms",
                user.character_id(), record->floor, record->remain_ms);
}

void EnterTheSeedFloor(user::User& user, const int32_t floor,
                       const SeedSteadyTime now) {
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || !TheSeedClockRuns(*record) || floor < 1 ||
      floor > constants::kTheSeedTopFloor) {
    return;
  }
  std::optional<TheSeedRun>& held = user.mutable_the_seed();
  if (!held.has_value()) {
    held.emplace().synced_at = now;
  }
  TheSeedRun& run = *held;
  TheSeedSync(user, *record, now);
  if (std::cmp_equal(record->floor, floor) && run.charged_floor == floor) {
    return;
  }
  record->floor = static_cast<uint8_t>(floor);
  run.floor_entered_ms = record->elapsed_ms;
  run.died = false;
  run.finley_warned = false;
  run.finley_sent = false;
  TheSeedLogWrite(*record, floor, kTheSeedLogPillsOffset,
                  static_cast<int64_t>(record->pills.view().size()));
  const bool charge = TheSeedPhaseOf(*record) == TheSeedPhase::kClimbing &&
                      run.charge_budget && run.charged_floor != floor;
  run.charged_floor = floor;
  if (charge) {
    const std::chrono::system_clock::time_point wall =
        std::chrono::system_clock::now();
    if (TheSeedBudgetLeft(user.character_data(), wall) > 0) {
      std::ignore =
          user.AddTimedRecord(constants::kTheSeedFloorsRecord,
                              character::TimedRecordPeriod::kDay, 1, wall);
    }
  }
  user.MarkDirty();
  util::LogInfo("[TheSeed] {} enters floor {} with {} ms left",
                user.character_id(), floor, record->remain_ms);
}

void ClearTheSeedFloor(user::User& user, const int32_t floor,
                       const SeedSteadyTime now) {
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || !TheSeedClockRuns(*record) ||
      !std::cmp_equal(record->floor, floor) || floor < 1) {
    return;
  }
  TheSeedSync(user, *record, now);
  std::optional<TheSeedRun>& run = user.mutable_the_seed();
  const uint32_t entered = run.has_value() ? run->floor_entered_ms : 0;
  TheSeedLogWrite(*record, floor, kTheSeedLogSecondsOffset,
                  (static_cast<int64_t>(record->elapsed_ms) - entered) /
                      kTheSeedMillisPerSecond);
  ShowTheSeedGate(user, true);
  if (TheSeedPhaseOf(*record) == TheSeedPhase::kPractice || !run.has_value() ||
      run->paid_floor == floor) {
    return;
  }
  run->paid_floor = floor;
  const uint32_t seconds = TheSeedSeconds(record->elapsed_ms);
  if (std::cmp_greater(floor, record->floors_cleared_top)) {
    record->floors_cleared_top = static_cast<uint8_t>(floor);
    record->top_elapsed_ms = record->elapsed_ms;
  }
  const constants::TheSeedFloorReward reward =
      [floor] -> constants::TheSeedFloorReward {
    const constants::TheSeedFloorReward* found =
        constants::FindTheSeedFloorReward(floor);
    return found != nullptr ? *found : constants::TheSeedFloorReward{};
  }();
  const int64_t points =
      reward.boost ? item::ApplyTowerBoost(user, reward.points) : reward.points;
  if (points > 0) {
    const int64_t before = TheSeedPoints(user.character_data());
    const int64_t after = AddTheSeedPoints(user, points);
    record->points_earned = TheSeedToU32(
        static_cast<int64_t>(record->points_earned) + after - before);
  }
  if (reward.exp > 0 && user.IncExp(reward.exp, true)) {
    record->exp_earned += static_cast<uint64_t>(reward.exp);
  }
  const int32_t best = TheSeedBestFloor(user.character_data());
  if (floor > best ||
      (floor == best &&
       std::cmp_less(seconds, TheSeedBestTime(user.character_data())))) {
    SetTheSeedBest(user, floor, static_cast<int32_t>(seconds));
    record->set_best = 1;
  }
  user.MarkDirty();
  util::LogInfo("[TheSeed] {} cleared floor {} at {} s, {} points, {} EXP",
                user.character_id(), floor, seconds, points, reward.exp);
}

void CountTheSeedKill(user::User& user) {
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || !TheSeedClockRuns(*record)) {
    return;
  }
  TheSeedLogAdd(*record, record->floor, kTheSeedLogKillsOffset);
}

void RestTheSeedRun(user::User& user, const int32_t floor,
                    const SeedSteadyTime now) {
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || TheSeedPhaseOf(*record) != TheSeedPhase::kClimbing ||
      !IsTheSeedRestFloor(floor)) {
    return;
  }
  TheSeedSync(user, *record, now);
  record->phase = std::to_underlying(TheSeedPhase::kResting);
  record->floor = static_cast<uint8_t>(floor);
  user.MarkDirty();
  util::LogInfo("[TheSeed] {} rests on floor {} with {} ms left",
                user.character_id(), floor, record->remain_ms);
}

void SetTheSeedTime(user::User& user, const int64_t remain_ms,
                    const SeedSteadyTime now) {
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || TheSeedPhaseOf(*record) == TheSeedPhase::kNone ||
      TheSeedPhaseOf(*record) == TheSeedPhase::kSettling) {
    return;
  }
  TheSeedSync(user, *record, now);
  record->remain_ms =
      TheSeedToU32(std::clamp<int64_t>(remain_ms, 0, constants::kTheSeedMaxMs));
  user.MarkDirty();
  SendTheSeedTimer(user, now);
}

void AddTheSeedTime(user::User& user, const int64_t delta_ms,
                    const SeedSteadyTime now) {
  SetTheSeedTime(user, TheSeedRemainMs(user, now) + delta_ms, now);
}

bool EndTheSeedRun(user::User& user, const TheSeedEndReason reason,
                   const SeedSteadyTime now, const bool warp) {
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr) {
    return false;
  }
  const TheSeedPhase phase = TheSeedPhaseOf(*record);
  if (phase == TheSeedPhase::kNone || phase == TheSeedPhase::kSettling) {
    return false;
  }
  TheSeedSync(user, *record, now);
  ShowTheSeedGate(user, false);
  const auto warp_to_lobby = [&user, warp] {
    Field* field = user.field();
    FieldInstance* instance = field != nullptr ? field->instance() : nullptr;
    if (!warp || instance == nullptr) {
      return false;
    }
    instance->QueueWarp(InstanceWarp{.character_id = user.character_id(),
                                     .field_id = constants::kTheSeedLobbyField,
                                     .portal = std::nullopt,
                                     .inside = false,
                                     .living_only = false});
    return true;
  };
  if (phase == TheSeedPhase::kPractice) {
    const uint32_t entered =
        user.the_seed().has_value() ? user.the_seed()->floor_entered_ms : 0;
    TheSeedChat(
        user,
        std::format("Practice on floor {} {} after {} s.", record->floor,
                    reason == TheSeedEndReason::kCleared ? "cleared" : "over",
                    TheSeedSeconds(record->elapsed_ms -
                                   std::min(entered, record->elapsed_ms))));
    TheSeedDropRecord(user);
    return warp_to_lobby();
  }
  record->phase = std::to_underlying(TheSeedPhase::kSettling);
  record->end_reason = std::to_underlying(reason);
  if (record->floors_cleared_top > 0) {
    if (user::WorldNotifier* notifier = user.world_notifier()) {
      notifier->OnTowerRunReported(user, record->floors_cleared_top,
                                   TheSeedSeconds(record->top_elapsed_ms));
    }
    if constexpr (constants::kTheSeedSettlePointsPercent > 0) {
      const int64_t before = TheSeedPoints(user.character_data());
      const int64_t after = AddTheSeedPoints(
          user, static_cast<int64_t>(record->points_earned) *
                    constants::kTheSeedSettlePointsPercent / kTheSeedPercent);
      record->points_earned = TheSeedToU32(
          static_cast<int64_t>(record->points_earned) + after - before);
    }
    record->box_item_id =
        constants::TheSeedRingBoxFor(record->floors_cleared_top);
    const std::chrono::system_clock::time_point wall =
        std::chrono::system_clock::now();
    if (record->box_item_id != 0 && constants::kTheSeedBoxesPerDay > 0) {
      if (character::GetTimedRecord(user.character_data().records(),
                                    constants::kTheSeedBoxesRecord,
                                    character::TimedRecordPeriod::kDay,
                                    wall) >= constants::kTheSeedBoxesPerDay) {
        record->box_item_id = 0;
      } else {
        std::ignore =
            user.AddTimedRecord(constants::kTheSeedBoxesRecord,
                                character::TimedRecordPeriod::kDay, 1, wall);
      }
    }
  }
  user.MarkDirty();
  util::LogInfo(
      "[TheSeed] {} run ends ({}): top floor {} at {} ms, {} ms in all, {} "
      "points, {} EXP, box {}",
      user.character_id(), TheSeedEndReasonName(reason),
      record->floors_cleared_top, record->top_elapsed_ms, record->elapsed_ms,
      record->points_earned, record->exp_earned, record->box_item_id);
  return warp_to_lobby();
}

void SettleTheSeedRun(user::User& user) {
  const SeedSteadyTime now = std::chrono::steady_clock::now();
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || TheSeedPhaseOf(*record) == TheSeedPhase::kNone) {
    return;
  }
  if (TheSeedPhaseOf(*record) != TheSeedPhase::kSettling) {
    EndTheSeedRun(user, TheSeedEndReason::kDisconnected, now, false);
    record = TheSeedMutableRecord(user);
    if (record == nullptr ||
        TheSeedPhaseOf(*record) != TheSeedPhase::kSettling) {
      return;
    }
  }
  net::packets::wvs_context::TowerResult result;
  result.floor = record->floors_cleared_top;
  result.time_sec = TheSeedSeconds(record->elapsed_ms);
  result.seed_point = TheSeedToU32(
      std::min<int64_t>(record->points_earned, constants::kTheSeedPointCap));
  result.exp = TheSeedToU32(static_cast<int64_t>(
      std::min<uint64_t>(record->exp_earned, constants::kTowerResultExpCap)));
  result.box_item_id = record->box_item_id;
  result.best = record->set_best != 0;
  bool held = false;
  if (record->box_item_id != 0) {
    const std::array give{inventory::ItemDelta{
        .item_id = record->box_item_id, .count = 1, .date_expire = 0}};
    held = user.ExchangeItems(give, 0, true).has_value();
  }
  // The result animation checks the rolling point count against EXP
  if (result.box_item_id != 0 && result.seed_point <= result.exp) {
    user.socket().SendPacket(
        net::packets::wvs_context::TowerResultUIOpen(result));
  } else {
    std::string summary =
        result.floor == 0
            ? "You didn't clear a floor this run."
            : std::format("You cleared floor {}{}.", result.floor,
                          result.best ? " for a new personal best" : "");
    summary +=
        std::format("\r\n{} seconds, {} Oz Points, {} EXP\r\n", result.time_sec,
                    record->points_earned, record->exp_earned);
    if (result.box_item_id == 0) {
      summary += "No Ring Box earned.";
    } else {
      summary += std::format("#i{0}# #t{0}#", result.box_item_id);
    }
    user.socket().SendPacket(net::packets::user::UserSetUtilDlg(
        summary, constants::kTheSeedAliciaNpc));
  }
  util::LogInfo("[TheSeed] {} settled: floor {}, {} s, box {}{}",
                user.character_id(), result.floor, result.time_sec,
                result.box_item_id, held ? ", held for Alicia's Soul" : "");
  if (held) {
    TheSeedChat(user,
                "Your Use inventory is full. Alicia's Soul keeps your Ring "
                "Box until you make room.");
    TheSeedHoldBox(user, *record);
    return;
  }
  TheSeedDropRecord(user);
}

void OnTheSeedArrival(user::User& user, const int32_t field_id,
                      const SeedSteadyTime now) {
  ShowTheSeedGate(user, false);
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || TheSeedPhaseOf(*record) == TheSeedPhase::kNone) {
    user.mutable_the_seed().reset();
    return;
  }
  if (!user.the_seed().has_value()) {
    TheSeedRun run;
    run.synced_at = now;
    run.charged_floor = record->floor;
    run.floor_entered_ms = record->elapsed_ms;
    user.mutable_the_seed() = run;
  }
  switch (TheSeedPhaseOf(*record)) {
    case TheSeedPhase::kClimbing:
    case TheSeedPhase::kPractice:
      if (!TheSeedInStretch(user, field_id)) {
        EndTheSeedRun(user, TheSeedEndReason::kDisconnected, now, false);
      }
      break;
    case TheSeedPhase::kResting:
      if (field_id != TheSeedFieldOf(record->floor) &&
          !TheSeedInStretch(user, field_id)) {
        EndTheSeedRun(user, TheSeedEndReason::kLeft, now, false);
      }
      break;
    case TheSeedPhase::kNone:
    case TheSeedPhase::kSettling:
      break;
  }
  record = TheSeedMutableRecord(user);
  if (record != nullptr && TheSeedPhaseOf(*record) == TheSeedPhase::kSettling &&
      field_id != constants::kTheSeedLobbyField) {
    util::LogInfo("[TheSeed] {} settled outside the lobby in {}, box {} held",
                  user.character_id(), field_id, record->box_item_id);
    TheSeedHoldBox(user, *record);
  }
}

std::optional<std::string> ClaimTheSeedBox(user::User& user) {
  const character::TheSeedRecord* record = TheSeedMutableRecord(user);
  if (record == nullptr || TheSeedPhaseOf(*record) != TheSeedPhase::kNone ||
      record->box_item_id == 0) {
    return "No Ring Box is waiting for you.";
  }
  const int32_t box = record->box_item_id;
  const std::array<inventory::ItemDelta, 1> give{
      inventory::ItemDelta{.item_id = box, .count = 1, .date_expire = 0}};
  if (user.ExchangeItems(give, 0, true).has_value()) {
    return "Make room in your Use inventory first.";
  }
  util::LogInfo("[TheSeed] {} claimed held box {}", user.character_id(), box);
  TheSeedDropRecord(user);
  return std::nullopt;
}

void UpdateTheSeedClock(user::User& user, const SeedSteadyTime now) {
  std::optional<TheSeedRun>& run = user.mutable_the_seed();
  if (!run.has_value() || now < run->next_check) {
    return;
  }
  run->next_check = now + constants::kTheSeedClockCheck;
  const character::TheSeedRecord* record =
      FindTheSeedRecord(user.character_data());
  if (record == nullptr || !TheSeedClockRuns(*record)) {
    return;
  }
  if (TheSeedRemainMs(user, now) > 0) {
    CheckTheSeedFinley(user, now);
    return;
  }
  TheSeedChat(user, "Your time in the Tower of Oz is up.");
  EndTheSeedRun(user, TheSeedEndReason::kTimeUp, now, true);
}

void OnTheSeedUserDied(user::User& user, const SeedSteadyTime now) {
  character::TheSeedRecord* record = TheSeedMutableRecord(user);
  const Field* field = user.field();
  if (record == nullptr || !TheSeedClockRuns(*record) || field == nullptr ||
      !IsTheSeedFloorField(field->field_id())) {
    return;
  }
  TheSeedLogAdd(*record, record->floor, kTheSeedLogDeathsOffset);
  user.MarkDirty();
  if (TheSeedPhaseOf(*record) == TheSeedPhase::kClimbing &&
      field->field_id() == TheSeedFieldOf(constants::kTheSeedTopFloor) &&
      field->CountMobs(mob::kTheSeedDorothy) > 0) {
    static_cast<void>(world::tower_rank::ReportTowerWorldFirst(
        user, world::tower_rank::TowerWorldFirst::kDorothyDeath));
  }
  const FieldInstance* instance = field->instance();
  if (instance != nullptr && instance->IsLivesField(field->field_id()) &&
      !instance->IsOutOfLivesIn(user.character_id(), field->field_id())) {
    util::LogInfo("[TheSeed] {} died on floor {}, {} lives left",
                  user.character_id(), record->floor,
                  instance->LivesLeft(user.character_id()));
    return;
  }
  if (std::optional<TheSeedRun>& run = user.mutable_the_seed();
      run.has_value()) {
    run->died = true;
  }
  EndTheSeedRun(user, TheSeedEndReason::kDied, now, false);
}

void SendTheSeedTimer(const user::User& user, const SeedSteadyTime now) {
  const Field* field = user.field();
  const character::TheSeedRecord* record =
      FindTheSeedRecord(user.character_data());
  const TheSeedPhase phase =
      record != nullptr ? TheSeedPhaseOf(*record) : TheSeedPhase::kNone;
  if (phase == TheSeedPhase::kNone) {
    if (field == nullptr ||
        field->field_id() != constants::kTheSeedLobbyField) {
      return;
    }
    const uint32_t start_remain_ms =
        TheSeedToU32(TheSeedStartMs(user.character_data()));
    SendTheSeedTimerRaw(user, constants::kUserTimerFrozen, start_remain_ms,
                        constants::kUnknownUserTimerSleep284, start_remain_ms);
    return;
  }
  SendTheSeedTimerRaw(user,
                      TheSeedClockRuns(*record) ? constants::kUserTimerRunning
                                                : constants::kUserTimerFrozen,
                      TheSeedToU32(TheSeedRemainMs(user, now)),
                      constants::kUnknownUserTimerSleep284, record->init_ms);
}

void SendTheSeedTimerRaw(const user::User& user, const uint32_t state,
                         const uint32_t remain_ms, const uint32_t sleep_ms,
                         const uint32_t init_ms) {
  user.socket().SendPacket(net::packets::ui_context::UserTimerInfo(
      constants::kUserTimerTypeTheSeed, state, remain_ms, sleep_ms, init_ms));
}

void SendTheSeedNotice(const user::User& user, const std::string_view text,
                       const int32_t type,
                       const std::chrono::milliseconds duration) {
  user.socket().SendPacket(net::packets::wvs_context::WeatherEffectNotice(
      text, type, duration, constants::kTheSeedNoticeForceStatusBar));
}

}  // namespace lonems::game::field

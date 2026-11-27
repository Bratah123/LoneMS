#include "game/field/party_quest/kritias_invasion.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/timed_record.h"
#include "game/constants/character/timed_record_constants.h"
#include "game/constants/instance/kritias_invasion_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/instance_lives.h"
#include "game/field/party_quest/party_quest.h"
#include "net/packets/user/quest_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/invasion_support_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/find.h"
#include "util/log.h"
#include "util/time.h"
#include "world/party/party.h"

namespace lonems::game::field {

namespace {

namespace invasion = net::packets::invasion;
using constants::kInvasionCommanders;
using constants::kInvasionCommanderSpots;
using constants::kInvasionTargetPoints;
using constants::kInvasionWaveThresholds;

constexpr size_t kWaveCount = kInvasionWaveThresholds.size();
static_assert(kInvasionCommanders.size() == kWaveCount);
static_assert(kInvasionCommanderSpots.size() == kWaveCount);

constexpr std::string_view kCommanderBanner =
    "The invasion is intensifying! Bosses are spawning in the main city.";

[[nodiscard]] int64_t CreditOf(const int32_t template_id) {
  const constants::InvasionCredit* credit =
      util::FindSorted(constants::kInvasionCredits, template_id,
                       &constants::InvasionCredit::template_id);
  return credit != nullptr ? credit->points : 0;
}

// The setting text the client sends, with nothing the QuestEx record splits on
[[nodiscard]] bool IsValidSettingText(const std::string_view text) {
  constexpr unsigned char kFirstPrintable = 0x20;
  constexpr unsigned char kDelete = 0x7F;
  return text.size() <= constants::kMaxInvasionSettingBytes &&
         std::ranges::none_of(text, [](const char letter) {
           const auto byte = static_cast<unsigned char>(letter);
           return byte < kFirstPrintable || byte == kDelete || letter == ';' ||
                  letter == '=';
         });
}

enum class RunOutcome : uint8_t {
  kRunning,
  // Entitlements were frozen for the members still inside
  kSettled,
  // Ended with no settlement: nobody earns anything
  kForfeited,
};

struct InvasionMember {
  uint32_t character_id = 0;
  // Left before settlement, so the share is forfeited
  bool left = false;
  FieldClock::time_point last_setting;
};

// scripts/event/kritias_invasion: contribution, commander waves and stones
class KritiasInvasionRules final : public PartyQuestRules {
 public:
  void Configure(const PartyQuestStart& start) override {
    practice_ = start.practice;
  }

  [[nodiscard]] int32_t MobLevel(const int32_t average) const override {
    static_cast<void>(average);
    return constants::kInvasionMobLevel;
  }

  [[nodiscard]] std::optional<std::string> CheckMember(
      const user::User& member) const override {
    const character::CharacterRecords& records =
        member.character_data().records();
    const auto missing = [&records](const std::string_view key) -> size_t {
      return std::ranges::none_of(records.timed_records,
                                  [key](const character::TimedRecord& row) {
                                    return row.record_key.view() == key;
                                  })
                 ? 1
                 : 0;
    };
    const size_t rows_needed = missing(constants::kKritiasEntryRecord) +
                               missing(constants::kKritiasPendingStonesRecord);
    if (records.timed_records.size() + rows_needed >
        constants::kMaxTimedRecords) {
      return std::format(
          "{} cannot hold another invasion reward.",
          member.character_data().character_stat().character_name);
    }
    return std::nullopt;
  }

  void PrepareField(Field& field) override {
    for (size_t wave = 0; wave < kWaveCount; ++wave) {
      if (pending_spawns_[wave] &&
          kInvasionCommanderSpots[wave].field_id == field.field_id()) {
        pending_spawns_[wave] = false;
        SpawnCommander(field, wave);
      }
    }
  }

  void OnAdmitted(const FieldInstance& instance, user::User& user) override {
    if (key_.empty()) {
      key_ = std::format("kritias{}", instance.id());
    }
    if (FindMember(user.character_id()) != nullptr ||
        member_count_ == members_.size()) {
      return;
    }
    InvasionMember& member = members_.at(member_count_++);
    member = InvasionMember();
    member.character_id = user.character_id();
  }

  void OnUserShown(FieldInstance& instance, user::User& user,
                   const int32_t field_id) override {
    static_cast<void>(field_id);
    if (outcome_ != RunOutcome::kRunning) {
      return;
    }
    if (waves_issued_ == 0) {
      IssueWaves(instance);
    }
    const InvasionMember* member = FindMember(user.character_id());
    if (member == nullptr || member->left) {
      return;
    }
    SendRecord(user);
    const PartyQuestRun* run = instance.party_quest();
    const FieldClock::time_point now = FieldClock::now();
    const std::optional<FieldClock::time_point> end =
        run != nullptr ? run->run_end() : std::nullopt;
    const int64_t remaining =
        end ? std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::max(*end - now, FieldClock::duration{}))
                  .count()
            : 0;
    user.socket().SendPacket(
        invasion::InvasionElapsedTime(static_cast<int32_t>(remaining)));
    user.socket().SendPacket(invasion::InvasionSupportState(
        invasion::SupportState::kOpen, RemainingHp(), boss_type_, key_));
    user.socket().SendPacket(
        invasion::InvasionSupportAttackResult(RemainingHp(), boss_type_));
  }

  void OnMobDied(FieldInstance& instance, const InstanceMobDied& mob) override {
    const PartyQuestRun* run = instance.party_quest();
    if (outcome_ != RunOutcome::kRunning || run == nullptr ||
        run->phase() != PartyQuestPhase::kRunning || !mob.rewarded ||
        mob.killer == 0 || party_points_ >= kInvasionTargetPoints) {
      return;
    }
    if (const std::optional<FieldClock::time_point> end = run->run_end();
        end && FieldClock::now() >= *end) {
      return;
    }
    const int64_t points = CreditOf(mob.template_id);
    InvasionMember* member = FindMember(mob.killer);
    if (points <= 0 || member == nullptr || !IsActive(instance, *member)) {
      return;
    }
    ++party_kills_;
    party_points_ = std::min(party_points_ + points, kInvasionTargetPoints);
    gauge_dirty_ = true;
    IssueWaves(instance);
    if (party_points_ >= kInvasionTargetPoints) {
      util::LogInfo("[Kritias] Instance {}: the party reached {} points",
                    instance.id(), kInvasionTargetPoints);
      InstancePartyQuestRequest request;
      request.kind = PartyQuestRequestKind::kClearStage;
      static_cast<void>(instance.QueuePartyQuestRequest(std::move(request)));
    }
  }

  void FlushDisplay(FieldInstance& instance) override {
    if (outcome_ == RunOutcome::kRunning) {
      SendPendingDisplay(instance);
    }
  }

  void OnStageCleared(FieldInstance& instance, const int32_t stage) override {
    static_cast<void>(stage);
    Settle(instance, "cleared");
  }

  void OnRunFailed(FieldInstance& instance,
                   const std::string_view reason) override {
    if (reason == "runTimeLimit") {
      Settle(instance, "timed out");
      return;
    }
    if (outcome_ == RunOutcome::kRunning) {
      outcome_ = RunOutcome::kForfeited;
      util::LogInfo("[Kritias] Instance {}: failed ({}), nothing is settled",
                    instance.id(), reason);
    }
  }

  void OnMemberLeaving(user::User& user) override {
    InvasionMember* member = FindMember(user.character_id());
    if (member != nullptr && outcome_ == RunOutcome::kRunning &&
        !member->left) {
      member->left = true;
      util::LogInfo(
          "[Kritias] Character {} left before settlement at {} party points, "
          "share forfeited",
          user.character_id(), party_points_);
    }
    user.socket().SendPacket(invasion::InvasionSupportState(
        invasion::SupportState::kClosed, RemainingHp(), boss_type_, key_));
    user.socket().SendPacket(net::packets::quest::QuestRecordExMessage(
        constants::kInvasionContributionRecord, {}));
    InstanceLives::CloseDisplay(user);
  }

  // One accepted change per member per interval
  [[nodiscard]] bool ApplySetting(user::User& user, const uint8_t index,
                                  const std::string_view text,
                                  const FieldClock::time_point now) {
    InvasionMember* member = FindMember(user.character_id());
    if (outcome_ != RunOutcome::kRunning || member == nullptr || member->left ||
        index >= constants::kInvasionSettingRecords.size() ||
        !IsValidSettingText(text) ||
        now - member->last_setting < constants::kInvasionSettingInterval) {
      return false;
    }
    member->last_setting = now;
    user.quests().SetQuestEx(constants::kInvasionSettingRecords.at(index),
                             constants::kInvasionSettingKey, text);
    return true;
  }

 private:
  // The latest records and gauge, once per tick and before the settlement
  void SendPendingDisplay(FieldInstance& instance) {
    if (!gauge_dirty_) {
      return;
    }
    gauge_dirty_ = false;
    for (const InvasionMember& member : MemberSpan()) {
      user::User* user = instance.FindUser(member.character_id);
      if (user == nullptr || member.left) {
        continue;
      }
      SendRecord(*user);
      user->socket().SendPacket(
          invasion::InvasionSupportAttackResult(RemainingHp(), boss_type_));
    }
  }

  [[nodiscard]] std::span<InvasionMember> MemberSpan() {
    return std::span(members_).first(member_count_);
  }

  [[nodiscard]] InvasionMember* FindMember(const uint32_t character_id) {
    for (InvasionMember& member : MemberSpan()) {
      if (member.character_id == character_id) {
        return &member;
      }
    }
    return nullptr;
  }

  // Inside the run with lives left, so the share still counts
  [[nodiscard]] static bool IsActive(const FieldInstance& instance,
                                     const InvasionMember& member) {
    return !member.left && instance.FindUser(member.character_id) != nullptr &&
           instance.LivesLeft(member.character_id) > 0;
  }

  [[nodiscard]] int64_t RemainingHp() const {
    return std::max<int64_t>(kInvasionTargetPoints - party_points_, 0);
  }

  void SendRecord(user::User& user) const {
    user.socket().SendPacket(net::packets::quest::QuestRecordExMessage(
        constants::kInvasionContributionRecord,
        std::format("{}={};{}={};{}={}",
                    constants::kUnknownInvasionDetailRecord0, party_kills_,
                    constants::kInvasionScoreKey, party_points_,
                    constants::kInvasionKeyKey, key_)));
  }

  // Every wave whose threshold the party total has reached, each once
  void IssueWaves(FieldInstance& instance) {
    for (size_t wave = 0; wave < kWaveCount; ++wave) {
      const auto bit = static_cast<uint8_t>(1U << wave);
      if ((waves_issued_ & bit) != 0 ||
          party_points_ < kInvasionWaveThresholds[wave]) {
        continue;
      }
      waves_issued_ |= bit;
      boss_type_ = static_cast<int32_t>(wave);
      if (Field* field =
              instance.FindField(kInvasionCommanderSpots[wave].field_id)) {
        SpawnCommander(*field, wave);
      } else {
        pending_spawns_[wave] = true;
      }
      util::LogInfo("[Kritias] Instance {}: wave {} at {} points, {} in {}",
                    instance.id(), wave + 1, party_points_,
                    kInvasionCommanders[wave],
                    kInvasionCommanderSpots[wave].field_id);
      Announce(instance, wave);
    }
  }

  static void SpawnCommander(Field& field, const size_t wave) {
    const constants::InvasionSpawnSpot& spot = kInvasionCommanderSpots[wave];
    if (!field.SpawnMob(kInvasionCommanders[wave], spot.x, spot.y)) {
      util::LogWarn("[Kritias] Commander {} found no floor at ({}, {}) in {}",
                    kInvasionCommanders[wave], spot.x, spot.y, spot.field_id);
    }
  }

  void Announce(const FieldInstance& instance, const size_t wave) {
    const int64_t file_time = util::UnixMillisToFileTime(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
    for (const InvasionMember& member : MemberSpan()) {
      user::User* user = instance.FindUser(member.character_id);
      if (user == nullptr || member.left) {
        continue;
      }
      user->socket().SendPacket(net::packets::wvs_context::StaticScreenMessage(
          kCommanderBanner, true, true));
      if (wave > 0) {
        user->socket().SendPacket(invasion::InvasionSystemMessage(
            invasion::SystemMsg::kCommanderJoins, file_time));
      }
    }
  }

  void Settle(FieldInstance& instance, const std::string_view outcome) {
    if (outcome_ != RunOutcome::kRunning) {
      return;
    }
    SendPendingDisplay(instance);
    outcome_ = RunOutcome::kSettled;
    const std::chrono::system_clock::time_point now =
        std::chrono::system_clock::now();
    const int64_t stones =
        practice_ ? 0 : party_points_ / constants::kInvasionPointsPerStone;
    util::LogInfo(
        "[Kritias] Instance {}: {} at {} party points and {} kills, {} "
        "stones per member",
        instance.id(), outcome, party_points_, party_kills_, stones);
    for (const InvasionMember& member : MemberSpan()) {
      if (member.left) {
        continue;
      }
      user::User* user = instance.FindUser(member.character_id);
      if (user == nullptr || !IsActive(instance, member)) {
        util::LogInfo("[Kritias] Character {}: no lives left, share forfeited",
                      member.character_id);
        continue;
      }
      if (stones <= 0) {
        continue;
      }
      const int64_t pending = character::GetTimedRecord(
          user->character_data().records(),
          constants::kKritiasPendingStonesRecord,
          character::TimedRecordPeriod::kLifetime, now);
      const int64_t total =
          std::min(pending + stones, constants::kMaxKritiasPendingStones);
      if (!user->quests().SetTimedRecord(
              constants::kKritiasPendingStonesRecord,
              character::TimedRecordPeriod::kLifetime, total, now)) {
        util::LogError("[Kritias] Character {}: {} stones could not be kept",
                       member.character_id, stones);
        continue;
      }
      util::LogInfo("[Kritias] Character {}: {} stones settled ({} unclaimed)",
                    member.character_id, stones, total);
      user->socket().SendPacket(net::packets::user::UserChatMsg(
          net::packets::user::ChatLogType::kSystem,
          std::format("You earned {} Anti-magic Stones. Blundell in the "
                      "Northern Barracks keeps them for you.",
                      stones)));
    }
  }

  std::array<InvasionMember, world::party::kMaxPartyMembers> members_{};
  size_t member_count_ = 0;
  // Every eligible member's kill counts for the whole party
  int64_t party_points_ = 0;
  int32_t party_kills_ = 0;
  uint8_t waves_issued_ = 0;
  std::array<bool, kWaveCount> pending_spawns_{};
  // OnInvasionSupportStateChange 0x8FFB60 stores it, Draw tests only for -1
  int32_t boss_type_ = 0;
  std::string key_;
  RunOutcome outcome_ = RunOutcome::kRunning;
  bool gauge_dirty_ = false;
  bool practice_ = false;
};

}  // namespace

bool ApplyInvasionSetting(user::User& user, const uint8_t index,
                          const std::string_view text,
                          const FieldClock::time_point now) {
  Field* field = user.field();
  FieldInstance* instance = field != nullptr ? field->instance() : nullptr;
  PartyQuestRun* run = instance != nullptr ? instance->party_quest() : nullptr;
  auto* rules = run != nullptr
                    ? dynamic_cast<KritiasInvasionRules*>(run->rules())
                    : nullptr;
  return rules != nullptr && rules->ApplySetting(user, index, text, now);
}

LONEMS_PARTY_QUEST_RULES(KritiasInvasionRules,
                         constants::kKritiasInvasionEvent);

}  // namespace lonems::game::field

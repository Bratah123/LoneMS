#include "game/field/dojang/dojang.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/instance/dojang_constants.h"
#include "game/field/dojang/dojang_skill.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/pool/reactor_pool.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/field_info.h"

namespace lonems::game::field {
namespace {

constexpr int32_t kDojangSpawnX = 0;
constexpr int32_t kDojangSpawnY = 0;
constexpr int32_t kDojangDoorOpen = 1;
constexpr int32_t kDojangDoorClosed = 0;
constexpr std::string_view kDojangRunName = "dojang";

const constants::DojangCourse& Course(const DojangMode mode) {
  return constants::kDojangCourses[std::to_underlying(mode)];
}

bool ValidMode(const DojangMode mode) {
  return std::to_underlying(mode) < constants::kDojangCourses.size();
}

int32_t DojangToday() {
  return static_cast<int32_t>(
      std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())
          .time_since_epoch()
          .count());
}

int32_t EntryValue(const user::User& user, const std::string_view key) {
  return util::ParseInt32(user.character_data().GetQuestEx(
                              constants::kDojangEntryRecord, key))
      .value_or(0);
}

int32_t EntriesToday(const user::User& user, const DojangMode mode,
                     const int32_t today) {
  return EntryValue(user, "date") == today
             ? std::clamp(EntryValue(user, Course(mode).name), 0,
                          constants::kDojangDailyEntries)
             : 0;
}

void CountDojangEntry(user::User& user, const DojangMode mode,
                      const int32_t today) {
  if (EntryValue(user, "date") != today) {
    for (const constants::DojangCourse& course : constants::kDojangCourses) {
      user.quests().SetQuestEx(constants::kDojangEntryRecord, course.name, "0");
    }
    user.quests().SetQuestEx(constants::kDojangEntryRecord, "date",
                             std::to_string(today));
  }
  user.quests().SetQuestEx(constants::kDojangEntryRecord, Course(mode).name,
                           std::to_string(EntriesToday(user, mode, today) + 1));
}

void GrantDojangBelts(user::User& user, const int32_t cleared) {
  const int32_t earned =
      std::clamp(EntryValue(user, "beltEarned"), 0,
                 static_cast<int32_t>(constants::kDojangBelts.size()) *
                     constants::kDojangBeltInterval);
  const int32_t milestone = cleared - cleared % constants::kDojangBeltInterval;
  if (milestone > earned) {
    user.quests().SetQuestEx(constants::kDojangEntryRecord, "beltEarned",
                             std::to_string(milestone));
  }
  const int32_t granted = EntryValue(user, "belt");
  for (size_t i = 0; i < constants::kDojangBelts.size(); ++i) {
    const int32_t stage =
        static_cast<int32_t>(i + 1) * constants::kDojangBeltInterval;
    if (stage <= granted || stage > std::max(earned, milestone)) {
      continue;
    }
    const user::ItemDelta belt{.item_id = constants::kDojangBelts[i],
                               .count = 1};
    if (user.inventory().ExchangeItems(std::span(&belt, 1), 0, false)) {
      user.socket().SendPacket(net::packets::wvs_context::ScriptProgressMessage(
          "Make room in your Equip inventory. Your Dojo belt will be kept for "
          "your next run."));
      return;
    }
    user.quests().SetQuestEx(constants::kDojangEntryRecord, "belt",
                             std::to_string(stage));
  }
}

void GainDojangPoints(user::User& user, const int32_t points) {
  user.quests().GainPoints(constants::kDojangPointQuest, points, "Dojo Points");
}

using DojangRoster = std::array<user::User*, world::party::kMaxPartyMembers>;

std::optional<std::string_view> GatherDojangParty(const user::User& leader,
                                                  const DojangMode mode,
                                                  const bool tester,
                                                  const int32_t today,
                                                  DojangRoster& members) {
  const Field* field = leader.field();
  if (!ValidMode(mode) || field == nullptr || field->instance() != nullptr ||
      (!tester && field->field_id() != constants::kDojangHall)) {
    return "Talk to So Gong in the Mu Lung Dojo Hall to enter.";
  }
  const auto& party = leader.party().party_members();
  if (party.party_id != 0 && party.leader_id != leader.character_id()) {
    return "Only the party leader can enter the party.";
  }
  size_t size = 0;
  members[size++] = field->user_pool().Find(leader.character_id());
  if (members.front() == nullptr) {
    return "Please gather in the hall and try again.";
  }
  if (party.party_id != 0) {
    for (const uint32_t id : party.character_ids) {
      if (id == 0 || id == leader.character_id()) {
        continue;
      }
      user::User* member = field->user_pool().Find(id);
      if (member == nullptr ||
          member->party().party_members().party_id != party.party_id ||
          size == members.size()) {
        return "Every party member must be together in this hall and channel.";
      }
      members[size++] = member;
    }
  }
  for (const user::User* member : std::span(members).first(size)) {
    if (member->dead() || member->state() != user::UserState::kInField) {
      return "Every party member must be alive and ready to enter.";
    }
    if (!tester &&
        std::cmp_less(member->character_data().character_stat().level,
                      Course(mode).level)) {
      return "A member of your group does not meet this mode's level "
             "requirement.";
    }
    if (!tester &&
        EntriesToday(*member, mode, today) >= constants::kDojangDailyEntries) {
      return "A member of your group has used all entries for this mode today.";
    }
  }
  return std::nullopt;
}

struct DojangParticipant {
  uint32_t id = 0;
  int32_t energy = 0;
  int32_t time_points = 0;
  int32_t bonus_points = 0;
  int32_t cleared_stage = 0;

  void SetEnergy(const user::User& user, const int32_t value) {
    if (energy != value) {
      energy = value;
      SendDojangEnergy(user, energy);
    }
  }
};

void SaveHardResult(user::User& user, const DojangParticipant& member,
                    const bool cleared) {
  const int32_t score = member.time_points + member.bonus_points;
  user.quests().SetQuestEx(constants::kDojangHardResultRecord, "time",
                           std::to_string(member.time_points));
  user.quests().SetQuestEx(constants::kDojangHardResultRecord, "bonus",
                           std::to_string(member.bonus_points));
  user.quests().SetQuestEx(constants::kDojangHardResultRecord, "stage",
                           std::to_string(member.cleared_stage));
  user.quests().SetQuestRecord(constants::kDojangHardScoreRecord,
                               std::to_string(score));
  const auto grade =
      std::ranges::upper_bound(constants::kDojangHardGradeThresholds, score) -
      constants::kDojangHardGradeThresholds.begin() - 1;
  for (size_t i = 0; i < constants::kDojangHardGrades.size(); ++i) {
    user.quests().SetQuestEx(constants::kDojangHardGradeRecord,
                             constants::kDojangHardGrades[i],
                             cleared && std::cmp_equal(i, grade) ? "1" : "");
  }
}

enum class DojangFloorPhase : uint8_t {
  kEntering,
  kResting,
  kSpawning,
  kFighting,
  kCleared
};

class DojangRun final : public FieldInstanceOwner {
 public:
  DojangRun(const DojangMode mode, const DojangRoster& roster,
            const FieldClock::time_point now)
      : mode_(mode), run_started_(now) {
    for (size_t i = 0; i < roster.size() && roster[i] != nullptr; ++i) {
      members_[i].id = roster[i]->character_id();
    }
  }

  [[nodiscard]] DojangMode mode() const { return mode_; }
  [[nodiscard]] int32_t field_id() const {
    return Course(mode_).field_base + floor_ * constants::kDojangFloorStride;
  }
  [[nodiscard]] int32_t floor() const { return floor_; }
  [[nodiscard]] bool can_advance() const {
    return phase_ == DojangFloorPhase::kCleared ||
           phase_ == DojangFloorPhase::kResting;
  }
  [[nodiscard]] bool fighting() const {
    return phase_ == DojangFloorPhase::kFighting;
  }
  [[nodiscard]] bool bamboo_used() const { return bamboo_used_; }
  [[nodiscard]] ObjectId boss_id() const { return boss_id_; }

  DojangParticipant* Member(const uint32_t id) {
    auto* const it = std::ranges::find(members_, id, &DojangParticipant::id);
    return it == members_.end() ? nullptr : &*it;
  }

  void OnStart(FieldInstance&) override {}
  void OnLeave(FieldInstance&, uint32_t, int32_t) override {}

  void OnEnter(FieldInstance& instance, user::User& user,
               const int32_t entered_field) override {
    if (user.field()->field_id() != entered_field) {
      return;
    }
    const DojangParticipant* member = Member(user.character_id());
    if (member != nullptr && field_id() != entered_field &&
        phase_ == DojangFloorPhase::kEntering) {
      return;
    }
    if (member == nullptr || field_id() != entered_field) {
      InstanceWarp exit;
      exit.character_id = user.character_id();
      exit.field_id = instance.return_field();
      exit.inside = false;
      instance.QueueWarp(exit);
      return;
    }
    const auto now = FieldClock::now();
    if (phase_ == DojangFloorPhase::kEntering) {
      StartFloor(instance, now);
    }
    user.quests().SetQuestRecord(constants::kDojangElapsedRecord,
                                 std::to_string(RunSeconds(now)));
    user.socket().SendPacket(
        net::packets::field::Clock(ClockSecondsLeft(instance, now)));
    user.socket().SendPacket(DojangBambooUsed(bamboo_used_));
    SendDojangEnergy(user, member->energy);
    if (!Rest() && phase_ != DojangFloorPhase::kCleared) {
      user.socket().SendPacket(
          net::packets::field::FieldEffectScreen("dojang/start/stage"));
      user.socket().SendPacket(net::packets::field::FieldEffectScreen(
          std::format("dojang/start/number/{}", Stage())));
    }
  }

  void OnMemberLeaving(FieldInstance& instance, user::User& user) override {
    if (DojangParticipant* member = Member(user.character_id())) {
      if (mode_ == DojangMode::kHard && admitted_) {
        SaveHardResult(user, *member,
                       member->cleared_stage == Stage() &&
                           floor_ == Course(mode_).floors &&
                           phase_ == DojangFloorPhase::kCleared);
      }
      *member = {};
      ResetDojangSkills(user);
      SendDojangEnergy(user, 0);
      user.socket().SendPacket(DojangBambooUsed(false));
      user.socket().SendPacket(net::packets::field::DestroyClock());
      util::LogInfo("[Dojang] {} left instance {} on floor {}",
                    user.character_id(), instance.id(), floor_);
    }
    instance.RemoveMember(user.character_id());
    if (instance.members().empty()) {
      instance.Finish(FieldInstanceEndReason::kEmpty);
    }
  }

  void OnMobDie(FieldInstance& instance, const InstanceMobDied& mob) override {
    if (!fighting() || mob.field_id != field_id() ||
        mob.template_id != BossTemplate()) {
      return;
    }
    Field* field = instance.FindField(mob.field_id);
    if (field == nullptr || field->CountMobs(mob.template_id) != 0) {
      return;
    }
    const auto now = FieldClock::now();
    const auto used = std::min(now - started_, FieldClock::duration(Limit()));
    phase_ = DojangFloorPhase::kCleared;
    instance.CancelTimer("stage");
    field->user_pool().Broadcast(
        net::packets::field::FieldEffectScreen("dojang/end/clear"));
    field->SetReactorStateByName("door", kDojangDoorOpen);
    const bool final = floor_ == Course(mode_).floors;
    const auto run_seconds = RunSeconds(now);
    const auto clock_base = std::to_string(run_seconds);
    const int64_t cleared_at = util::NowUnixMillis();
    for (user::User* user : field->user_pool().users()) {
      if (!final) {
        user->quests().SetQuestRecord(constants::kDojangElapsedRecord,
                                      clock_base);
      }
      DojangParticipant* member = Member(user->character_id());
      if (member == nullptr || user->dead() || !instance.IsMember(member->id)) {
        continue;
      }
      member->cleared_stage = Stage();
      if (mode_ == DojangMode::kHard) {
        const int32_t time_points =
            (static_cast<int32_t>(Limit().count()) - Seconds(used)) *
            constants::kDojangHardTimePointsPerSecond;
        member->time_points += time_points;
        GainDojangPoints(*user, time_points);
      } else if (mode_ == DojangMode::kRanked) {
        GainDojangPoints(*user, constants::kDojangRankedPointsPerStage);
        if (Stage() % constants::kDojangBeltInterval == 0) {
          GrantDojangBelts(*user, Stage());
        }
        if (final && user->world_notifier() != nullptr) {
          user->world_notifier()->OnDojangClear(
              *user, static_cast<uint32_t>(run_seconds), cleared_at);
        }
      } else {
        GainDojangPoints(*user, constants::kDojangNormalPointsPerStage);
        if (final) {
          user->quests().SetQuestRecord(constants::kDojangNormalClearRecord,
                                        "1");
        }
      }
    }
    util::LogInfo("[Dojang] instance {} cleared stage {} in {} seconds",
                  instance.id(), Stage(), Seconds(used));
    if (final) {
      instance.Finish(FieldInstanceEndReason::kFinished);
    } else {
      field->user_pool().Broadcast(
          net::packets::field::Clock(ClockSecondsLeft(instance, now)));
    }
  }

  void OnTimer(FieldInstance& instance, const std::string_view name) override {
    const auto now = FieldClock::now();
    if (name == "stage" && phase_ != DojangFloorPhase::kEntering &&
        phase_ != DojangFloorPhase::kCleared && now >= started_ + Limit()) {
      instance.Finish(FieldInstanceEndReason::kTimeLimit);
    } else if (name == "boss" && phase_ == DojangFloorPhase::kSpawning &&
               now >= started_ + constants::kDojangBossSpawnDelay) {
      Field* field = instance.FindField(field_id());
      const auto boss =
          field != nullptr
              ? field->SpawnMob(BossTemplate(), kDojangSpawnX, kDojangSpawnY)
              : std::nullopt;
      if (!boss) {
        util::LogWarn("[Dojang] instance {} failed to spawn {} on floor {}",
                      instance.id(), BossTemplate(), floor_);
        instance.Finish(FieldInstanceEndReason::kFailed);
        return;
      }
      boss_id_ = *boss;
      phase_ = DojangFloorPhase::kFighting;
    }
  }

  void OnEnd(FieldInstance& instance,
             const FieldInstanceEndReason reason) override {
    util::LogInfo("[Dojang] instance {} {} on floor {}", instance.id(),
                  FieldInstanceEndReasonName(reason), floor_);
  }

  void SetAdmitted() { admitted_ = true; }

  bool Move(FieldInstance& instance, const int32_t target) {
    if (target <= 0 || target > Course(mode_).floors || target == floor_) {
      return false;
    }
    const auto now = FieldClock::now();
    if (phase_ == DojangFloorPhase::kResting && now >= started_ + Limit()) {
      instance.Finish(FieldInstanceEndReason::kTimeLimit);
      return false;
    }
    instance.CancelTimer("boss");
    instance.CancelTimer("stage");
    floor_ = target;
    phase_ = DojangFloorPhase::kEntering;
    boss_id_ = 0;
    bamboo_used_ = false;
    const auto portal = ArrivalPortal();
    if (!portal) {
      instance.Finish(FieldInstanceEndReason::kFailed);
      return false;
    }
    InstanceWarp warp;
    warp.field_id = field_id();
    warp.portal = portal;
    if (Field* destination = instance.FindField(field_id())) {
      const Reactor* door = destination->reactor_pool().FindByName("door");
      if (door != nullptr && door->state != kDojangDoorClosed) {
        destination->SetReactorStateByName("door", kDojangDoorClosed);
      }
    }
    instance.QueueWarp(warp);
    return true;
  }

  void UseBamboo(const Field& field) {
    bamboo_used_ = true;
    field.user_pool().Broadcast(DojangBambooUsed(true));
  }

 private:
  [[nodiscard]] std::optional<uint8_t> ArrivalPortal() const {
    if (!Rest()) {
      return 0;
    }
    const auto* stage = wz::FieldInfo::Get().GetField(field_id());
    const auto* platform = stage->GetPortalByName("out01");
    if (platform == nullptr || !std::in_range<uint8_t>(platform->sn)) {
      return std::nullopt;
    }
    return static_cast<uint8_t>(platform->sn);
  }

  [[nodiscard]] int32_t Stage() const {
    return floor_ - floor_ / constants::kDojangRestInterval;
  }
  [[nodiscard]] bool Rest() const {
    return floor_ % constants::kDojangRestInterval == 0;
  }
  [[nodiscard]] std::chrono::seconds Limit() const {
    return Rest() ? constants::kDojangRestLimit : constants::kDojangStageLimit;
  }
  [[nodiscard]] int32_t BossTemplate() const {
    return Course(mode_).boss_base + Stage() - 1;
  }
  static int32_t Seconds(const FieldClock::duration duration) {
    return static_cast<int32_t>(
        std::chrono::duration_cast<std::chrono::seconds>(duration).count());
  }
  [[nodiscard]] int32_t RunSeconds(const FieldClock::time_point now) const {
    return Seconds(rest_started_.value_or(now) - run_started_);
  }
  [[nodiscard]] int32_t ClockSecondsLeft(
      const FieldInstance& instance, const FieldClock::time_point now) const {
    const auto deadline =
        phase_ == DojangFloorPhase::kCleared
            ? instance.deadline().value_or(now + constants::kDojangRunTimeLimit)
            : started_ + Limit();
    return std::max(
        1,
        static_cast<int32_t>(
            std::chrono::ceil<std::chrono::seconds>(deadline - now).count()));
  }
  void StartFloor(FieldInstance& instance, const FieldClock::time_point now) {
    if (Rest()) {
      if (!rest_started_) {
        rest_started_ = now;
      }
    } else if (rest_started_) {
      run_started_ += now - *rest_started_;
      rest_started_.reset();
    }
    started_ = now;
    phase_ = Rest() ? DojangFloorPhase::kResting : DojangFloorPhase::kSpawning;
    if (!Rest()) {
      if (Field* field = instance.FindField(field_id())) {
        field->RemoveMobs(now);
      }
      instance.SetTimer("boss", constants::kDojangBossSpawnDelay, now);
    }
    instance.SetTimer("stage", Limit(), now);
    util::LogInfo("[Dojang] instance {} entered {} floor {}", instance.id(),
                  Course(mode_).name, floor_);
  }

  DojangMode mode_;
  DojangFloorPhase phase_ = DojangFloorPhase::kEntering;
  int32_t floor_ = 1;
  ObjectId boss_id_ = 0;
  bool bamboo_used_ = false;
  bool admitted_ = false;
  FieldClock::time_point started_;
  FieldClock::time_point run_started_;
  std::optional<FieldClock::time_point> rest_started_;
  std::array<DojangParticipant, world::party::kMaxPartyMembers> members_{};
};

DojangRun* DojangMemberRunOf(const user::User& user) {
  const Field* field = user.field();
  if (field == nullptr) {
    return nullptr;
  }
  const FieldInstance* instance = field->instance();
  if (instance == nullptr || !instance->open() ||
      instance->name() != kDojangRunName ||
      !instance->IsMember(user.character_id())) {
    return nullptr;
  }
  auto* run = dynamic_cast<DojangRun*>(instance->owner());
  return run != nullptr && run->Member(user.character_id()) != nullptr
             ? run
             : nullptr;
}

DojangRun* DojangRunOf(const user::User& user) {
  auto* run = DojangMemberRunOf(user);
  return run != nullptr && run->field_id() == user.field()->field_id()
             ? run
             : nullptr;
}

}  // namespace

std::optional<DojangMode> ParseDojangMode(const std::string_view name) {
  const auto* const it = std::ranges::find(constants::kDojangCourses, name,
                                           &constants::DojangCourse::name);
  return it == constants::kDojangCourses.end()
             ? std::nullopt
             : std::optional(static_cast<DojangMode>(
                   it - constants::kDojangCourses.begin()));
}

std::string_view DojangModeName(const DojangMode mode) {
  return ValidMode(mode) ? Course(mode).name : std::string_view{};
}

std::optional<DojangMode> GetDojangMode(const user::User& user) {
  const DojangRun* run = DojangMemberRunOf(user);
  return run != nullptr ? std::optional(run->mode()) : std::nullopt;
}

int32_t DojangEntriesLeft(const user::User& user, const DojangMode mode) {
  return ValidMode(mode) ? constants::kDojangDailyEntries -
                               EntriesToday(user, mode, DojangToday())
                         : 0;
}

std::optional<std::string_view> CheckDojangEntry(const user::User& user,
                                                 const DojangMode mode,
                                                 const bool tester) {
  DojangRoster members{};
  const auto refused =
      GatherDojangParty(user, mode, tester, DojangToday(), members);
  if (refused) {
    util::LogInfo("[Dojang] {} refused entry: {}", user.character_id(),
                  *refused);
  }
  return refused;
}

std::optional<std::string_view> EnterDojang(FieldManager& manager,
                                            user::User& user,
                                            const DojangMode mode,
                                            const bool tester) {
  const int32_t today = DojangToday();
  DojangRoster members{};
  if (const auto refused =
          GatherDojangParty(user, mode, tester, today, members)) {
    util::LogInfo("[Dojang] {} refused entry: {}", user.character_id(),
                  *refused);
    return refused;
  }
  const auto now = FieldClock::now();
  const auto& course = Course(mode);
  const int32_t origin_id = user.field()->field_id();
  FieldInstanceConfig config;
  for (int32_t floor = 1; floor <= course.floors; ++floor) {
    config.field_ids.push_back(course.field_base +
                               floor * constants::kDojangFloorStride);
  }
  config.return_field = mode == DojangMode::kHard ? constants::kDojangHardExit
                                                  : constants::kDojangExit;
  config.name = kDojangRunName;
  config.time_limit = constants::kDojangRunTimeLimit;
  config.revive_on_warp = true;
  auto owner = std::make_unique<DojangRun>(mode, members, now);
  DojangRun& run = *owner;
  const auto created = manager.CreateInstance(
      std::move(config), std::move(owner), user.character_id(), now);
  if (!created) {
    util::LogInfo("[Dojang] {} refused entry: {}", user.character_id(),
                  InstanceCreateErrorName(created.error()));
    return "The Dojo is unavailable. Please try again in a moment.";
  }
  FieldInstance& instance = **created;
  for (user::User* member : members) {
    if (member == nullptr) {
      break;
    }
    if (!manager.EnterInstance(*member, instance, instance.entry_field_id(),
                               now)) {
      InstanceWarp rollback;
      rollback.field_id = origin_id;
      rollback.inside = false;
      instance.QueueWarp(rollback);
      instance.Finish(FieldInstanceEndReason::kFailed);
      return "Your group could not enter the Dojo together. No entries were "
             "used.";
    }
  }
  run.SetAdmitted();
  for (user::User* member : members) {
    if (member == nullptr) {
      break;
    }
    if (!tester) {
      CountDojangEntry(*member, mode, today);
    }
    GrantDojangBelts(*member, 0);
  }
  util::LogInfo("[Dojang] {} entered {} instance {} with {} members",
                user.character_id(), course.name, instance.id(),
                instance.members().size());
  return std::nullopt;
}

void LeaveDojang(user::User& user) {
  const Field* field = user.field();
  if (field == nullptr || field->instance() == nullptr ||
      field->instance()->name() != kDojangRunName) {
    return;
  }
  const FieldInstance& instance = *field->instance();
  instance.manager().TransferUser(user, instance.ExitTarget(),
                                  FieldClock::now());
}

bool CanAdvanceDojang(const user::User& user) {
  const DojangRun* run = DojangRunOf(user);
  return run != nullptr && !user.dead() && run->can_advance();
}

bool DojangUp(user::User& user) {
  if (!CanAdvanceDojang(user)) {
    return false;
  }
  const auto* platform =
      user.field()->field_template().GetPortalByName("out01");
  if (platform == nullptr || !std::in_range<int16_t>(platform->x) ||
      !std::in_range<int16_t>(platform->y)) {
    return false;
  }
  const auto x = static_cast<int16_t>(platform->x);
  const auto y = static_cast<int16_t>(platform->y);
  user.OnMove({.x = x,
               .y = y,
               .foothold = 0,
               .move_action = user.position().move_action});
  user.socket().SendPacket(net::packets::user::UserTeleportByCalling(
      false, net::packets::user::TeleportCallingType::kNoEcho,
      user.character_id(), x, y));
  return true;
}

bool DojangNextFloor(user::User& user) {
  DojangRun* run = DojangRunOf(user);
  return run != nullptr && !user.dead() && run->can_advance() &&
         run->Move(*user.field()->instance(), run->floor() + 1);
}

bool SetDojangFloor(user::User& user, const int32_t floor) {
  DojangRun* run = DojangRunOf(user);
  return run != nullptr && !user.dead() &&
         run->Move(*user.field()->instance(), floor);
}

bool ClearDojangFloor(user::User& user) {
  const DojangRun* run = DojangRunOf(user);
  return run != nullptr && run->fighting() &&
         user.field()->KillMob(user, run->boss_id(), FieldClock::now());
}

bool SetDojangEnergy(user::User& user, const int32_t value) {
  DojangRun* run = DojangRunOf(user);
  if (run == nullptr || value < 0 || value > constants::kDojangEnergyFull) {
    return false;
  }
  run->Member(user.character_id())->SetEnergy(user, value);
  return true;
}

bool AddDojangBossEnergy(user::User& user, const uint32_t mob_id,
                         const int32_t amount) {
  DojangRun* run = DojangRunOf(user);
  if (run == nullptr || !run->fighting() || run->boss_id() != mob_id ||
      amount <= 0 || amount > constants::kDojangEnergyFull) {
    return false;
  }
  auto& member = *run->Member(user.character_id());
  member.SetEnergy(
      user, std::min(constants::kDojangEnergyFull, member.energy + amount));
  return true;
}

bool CanUseDojangArt(const user::User& user, const bool bamboo) {
  DojangRun* run = DojangRunOf(user);
  return run != nullptr && !user.dead() &&
         user.field()->field_template().field_type() ==
             constants::kDojangFieldType &&
         run->Member(user.character_id())->energy ==
             constants::kDojangEnergyFull &&
         (!bamboo || !run->bamboo_used());
}

bool SpendDojangEnergy(user::User& user, const bool bamboo) {
  if (!CanUseDojangArt(user, bamboo)) {
    return false;
  }
  if (bamboo) {
    DojangRunOf(user)->UseBamboo(*user.field());
  }
  return SetDojangEnergy(user, 0);
}

void CountDojangBonusItem(user::User& user, const uint32_t source_id) {
  DojangRun* run = DojangRunOf(user);
  if (run != nullptr && run->mode() == DojangMode::kHard && source_id != 0 &&
      source_id == run->boss_id()) {
    run->Member(user.character_id())->bonus_points +=
        constants::kDojangHardBonusPointsPerItem;
    GainDojangPoints(user, constants::kDojangHardBonusPointsPerItem);
  }
}

}  // namespace lonems::game::field

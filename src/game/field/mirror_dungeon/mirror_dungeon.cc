#include "game/field/mirror_dungeon/mirror_dungeon.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/job/job.h"
#include "game/quest/quest_demand.h"
#include "net/packets/mirror_dungeon/mirror_dungeon_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/social/user_party.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/field_info.h"
#include "wz/mirror_dungeon_info.h"
#include "wz/mob_info.h"
#include "wz/string_info.h"
#include "wz/time_gate_info.h"

namespace lonems::game::field {

namespace {

namespace packets = net::packets::mirror_dungeon;
using packets::MirrorDungeonEnterFailCode;

constexpr size_t kMaxUnits = 16;
constexpr std::string_view kClearCountToken = "#jcount#";
constexpr std::string_view kBestMinutesToken = "#jmin#";
constexpr std::string_view kBestSecondsToken = "#jsec#";
constexpr int32_t kSecondsPerMinute = 60;

int32_t RecordInt(const user::User& user, const wz::MirrorDungeon& dungeon,
                  const std::string_view key) {
  return dungeon.record_id <= 0
             ? 0
             : util::ParseInt32(
                   user.character_data().GetQuestEx(
                       static_cast<uint16_t>(dungeon.record_id), key))
                   .value_or(0);
}

void SetRecordInt(user::User& user, const wz::MirrorDungeon& dungeon,
                  const std::string_view key, const int32_t value) {
  if (dungeon.record_id > 0) {
    user.quests().SetQuestEx(static_cast<uint16_t>(dungeon.record_id), key,
                             std::to_string(value));
  }
}

// The server's calendar day as yyyymmdd, the lastEnterDate value
int32_t TodayStamp() {
  const std::chrono::year_month_day day{
      std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())};
  constexpr int32_t kYearScale = 10000;
  constexpr int32_t kMonthScale = 100;
  return static_cast<int32_t>(day.year()) * kYearScale +
         static_cast<int32_t>(static_cast<unsigned>(day.month())) *
             kMonthScale +
         static_cast<int32_t>(static_cast<unsigned>(day.day()));
}

bool PassesQuestDemand(const user::User& user,
                       const wz::MirrorDungeon& dungeon) {
  if (dungeon.quest_demand == wz::MirrorDungeonQuestDemand::kNone) {
    return true;
  }
  const quest::QuestState state =
      quest::GetQuestState(user.character_data(), dungeon.quest_id);
  return dungeon.quest_demand == wz::MirrorDungeonQuestDemand::kStarted
             ? state != quest::QuestState::kNone
             : state == quest::QuestState::kComplete;
}

bool IsVisible(const user::User& user, const wz::MirrorDungeon& dungeon) {
  return !dungeon.hidden || dungeon.quest_ex_id == 0 ||
         user.character_data().GetQuestEx(dungeon.quest_ex_id,
                                          dungeon.quest_ex_variable) ==
             dungeon.quest_ex_value;
}

bool ReachedDailyLimit(const user::User& user,
                       const wz::MirrorDungeon& dungeon) {
  return dungeon.day > 0 &&
         RecordInt(user, dungeon, kMirrorDungeonLastEnterDate) ==
             TodayStamp() &&
         RecordInt(user, dungeon, kMirrorDungeonLastEnterCount) >= dungeon.day;
}

void CountEntry(user::User& user, const wz::MirrorDungeon& dungeon) {
  if (dungeon.day <= 0) {
    return;
  }
  const int32_t today = TodayStamp();
  const int32_t entries =
      RecordInt(user, dungeon, kMirrorDungeonLastEnterDate) == today
          ? RecordInt(user, dungeon, kMirrorDungeonLastEnterCount)
          : 0;
  SetRecordInt(user, dungeon, kMirrorDungeonLastEnterDate, today);
  SetRecordInt(user, dungeon, kMirrorDungeonLastEnterCount, entries + 1);
}

void ReplaceAll(std::string& text, const std::string_view token,
                const std::string_view value) {
  for (size_t at = text.find(token); at != std::string::npos;
       at = text.find(token, at + value.size())) {
    text.replace(at, token.size(), value);
  }
}

// String/mirrorDungeon.img desc with the user's clear record filled in
std::string DisplayText(const user::User& user,
                        const wz::MirrorDungeon& dungeon) {
  std::string text = dungeon.desc;
  const int32_t best = RecordInt(user, dungeon, kMirrorDungeonBestSeconds);
  ReplaceAll(
      text, kClearCountToken,
      std::to_string(RecordInt(user, dungeon, kMirrorDungeonClearCount)));
  ReplaceAll(text, kBestMinutesToken, std::to_string(best / kSecondsPerMinute));
  ReplaceAll(text, kBestSecondsToken, std::to_string(best % kSecondsPerMinute));
  return text;
}

std::optional<size_t> UnitIndex(const wz::MirrorDungeon& dungeon,
                                const int32_t field_id) {
  const auto found = std::ranges::find(dungeon.units, field_id,
                                       &wz::MirrorDungeonUnit::field_id);
  if (found == dungeon.units.end()) {
    return std::nullopt;
  }
  return static_cast<size_t>(found - dungeon.units.begin());
}

// The Mob.wz boss a run meets, by its town and its place in the town
int32_t FindRunBoss(const wz::MirrorDungeon& dungeon) {
  const int32_t town = dungeon.town_field_id / kMirrorDungeonTownStep -
                       kMirrorDungeonFirstTown / kMirrorDungeonTownStep;
  const int32_t first =
      kMirrorDungeonBossFirstId + (town * kMirrorDungeonBossTownSpan);
  const std::span<const wz::MobTemplate> mobs = wz::MobInfo::Get().mobs();
  int32_t index = 0;
  for (auto mob = std::ranges::lower_bound(mobs, first, {},
                                           &wz::MobTemplate::template_id);
       mob != mobs.end() &&
       mob->template_id() < first + kMirrorDungeonBossTownSpan;
       ++mob) {
    if (mob->boss() == 0) {
      continue;
    }
    if (index++ == dungeon.town_index) {
      return mob->template_id();
    }
  }
  return 0;
}

// The boss's exp, or its revives' when the first form gives none
int64_t BossExp(const int32_t boss_id) {
  const wz::MobTemplate* boss = wz::MobInfo::Get().GetMobTemplate(boss_id);
  if (boss == nullptr) {
    return 0;
  }
  int64_t exp = boss->exp();
  for (const int32_t revive_id : boss->revives()) {
    if (const wz::MobTemplate* revive =
            wz::MobInfo::Get().GetMobTemplate(revive_id)) {
      exp = std::max<int64_t>(exp, revive->exp());
    }
  }
  return exp;
}

class MirrorDungeonRun final : public FieldInstanceOwner {
 public:
  MirrorDungeonRun(const wz::MirrorDungeon& dungeon, const int32_t boss_id,
                   const FieldClock::time_point now)
      : dungeon_(&dungeon), boss_id_(boss_id), started_(now) {}

  void OnStart(FieldInstance&) override {}

  void OnEnter(FieldInstance&, user::User& user, const int32_t) override {
    std::array<uint32_t, kMaxUnits> cleared{};
    size_t count = 0;
    for (size_t unit = 0; unit < dungeon_->units.size(); ++unit) {
      if (cleared_.test(unit)) {
        cleared[count++] = static_cast<uint32_t>(unit);
      }
    }
    user.socket().SendPacket(packets::MirrorDungeonUnitCleared(
        true, true, std::span(cleared).first(count)));
  }

  void OnLeave(FieldInstance&, const uint32_t, const int32_t) override {}

  void OnMobDie(FieldInstance& instance, const InstanceMobDied& mob) override {
    const std::optional<size_t> unit = UnitIndex(*dungeon_, mob.field_id);
    if (!unit || cleared_.test(*unit)) {
      return;
    }
    const Field* field = instance.FindField(mob.field_id);
    const bool boss = dungeon_->units[*unit].boss;
    if (field == nullptr || field->CountMobs(0) != 0 ||
        (boss && !boss_spawned_.test(*unit))) {
      return;
    }
    cleared_.set(*unit);
    const auto index = static_cast<uint32_t>(*unit);
    field->user_pool().Broadcast(
        packets::MirrorDungeonUnitCleared(false, false, std::span(&index, 1)));
    util::LogInfo("[MirrorDungeon] instance {} {}: stage {} cleared",
                  instance.id(), dungeon_->key, *unit);
    if (boss && !finished_) {
      finished_ = true;
      const FieldClock::time_point now = FieldClock::now();
      Reward(instance, now);
      instance.SetTimeLimit(kMirrorDungeonClearedStay, now);
    }
  }

  void OnTimer(FieldInstance&, const std::string_view) override {}
  void OnEnd(FieldInstance&, const FieldInstanceEndReason) override {}

  [[nodiscard]] const wz::MirrorDungeon& dungeon() const { return *dungeon_; }
  [[nodiscard]] int32_t boss_id() const { return boss_id_; }
  [[nodiscard]] bool cleared(const size_t unit) const {
    return cleared_.test(unit);
  }
  // False when the stage's boss already came
  bool MarkBossSpawned(const size_t unit) {
    if (boss_spawned_.test(unit)) {
      return false;
    }
    boss_spawned_.set(unit);
    return true;
  }

 private:
  void Reward(FieldInstance& instance, const FieldClock::time_point now) const {
    const auto clear_seconds = static_cast<int32_t>(
        std::chrono::duration_cast<std::chrono::seconds>(now - started_)
            .count());
    const int64_t clear_exp =
        BossExp(boss_id_) * kMirrorDungeonClearExpMultiple;
    for (user::User* user : instance.users()) {
      const int32_t best =
          RecordInt(*user, *dungeon_, kMirrorDungeonBestSeconds);
      const int32_t new_best =
          best <= 0 ? clear_seconds : std::min(best, clear_seconds);
      SetRecordInt(*user, *dungeon_, kMirrorDungeonClearCount,
                   RecordInt(*user, *dungeon_, kMirrorDungeonClearCount) + 1);
      SetRecordInt(*user, *dungeon_, kMirrorDungeonBestSeconds, new_best);
      const game::character::CharacterStat& stat =
          user->character_data().character_stat();
      int64_t exp = clear_exp;
      if (dungeon_->level_max > 0 &&
          std::cmp_greater(stat.level, dungeon_->level_max)) {
        exp = exp * kMirrorDungeonOverLevelExpPercent / util::kPercent;
      }
      const int32_t wp = job::IsZeroJob(stat.job) ? kMirrorDungeonClearWp : 0;
      if (exp > 0 && !user->stat().IncExp(exp, false)) {
        exp = 0;
      }
      const int32_t gained_wp = wp > 0 && user->stat().IncWp(wp) ? wp : 0;
      user->socket().SendPacket(
          packets::MirrorDungeonRecord({.clear_seconds = clear_seconds,
                                        .best_seconds = new_best,
                                        .exp = exp,
                                        .wp = gained_wp,
                                        .level_max = dungeon_->level_max}));
      util::LogInfo("[MirrorDungeon] {} cleared {} in {} s: {} EXP, {} WP",
                    user->character_id(), dungeon_->key, clear_seconds, exp,
                    gained_wp);
    }
  }

  const wz::MirrorDungeon* dungeon_;
  int32_t boss_id_;
  FieldClock::time_point started_;
  std::bitset<kMaxUnits> cleared_;
  std::bitset<kMaxUnits> boss_spawned_;
  bool finished_ = false;
};

MirrorDungeonRun* RunOf(const user::User& user) {
  const Field* field = user.field();
  FieldInstance* instance = field != nullptr ? field->instance() : nullptr;
  if (instance == nullptr || !instance->open() ||
      instance->name() != kMirrorDungeonRunName) {
    return nullptr;
  }
  return dynamic_cast<MirrorDungeonRun*>(instance->owner());
}

void Refuse(user::User& user, const std::string_view key,
            const MirrorDungeonEnterFailCode code,
            const std::string_view reason) {
  util::LogInfo("[MirrorDungeon] {} refused '{}': {}", user.character_id(), key,
                reason);
  user.socket().SendPacket(packets::MirrorDungeonEnterFail(code));
}

// LP 678 for the first member the run's entry demands refuse
bool CheckMember(user::User& requester, const user::User& member,
                 const wz::MirrorDungeon& dungeon) {
  const std::string_view name =
      member.character_data().character_stat().character_name;
  if (!PassesQuestDemand(member, dungeon)) {
    requester.socket().SendPacket(packets::MirrorDungeonEnterFail(
        MirrorDungeonEnterFailCode::kNotBegun, name));
    return false;
  }
  if (ReachedDailyLimit(member, dungeon)) {
    requester.socket().SendPacket(packets::MirrorDungeonEnterFail(
        MirrorDungeonEnterFailCode::kDailyLimit, name));
    return false;
  }
  const user::ItemDelta ticket{.item_id = dungeon.item_id, .count = -1};
  if (dungeon.item_id != 0 &&
      member.inventory().CanExchangeItems(std::span(&ticket, 1)).has_value()) {
    requester.socket().SendPacket(packets::MirrorDungeonEnterFailNoItem(
        name, wz::StringInfo::Get().GetItemName(dungeon.item_id)));
    return false;
  }
  return true;
}

}  // namespace

bool IsMirrorWorldField(const int32_t field_id) {
  return field_id >= kMirrorWorldFirstField &&
         field_id <= kMirrorWorldLastField;
}

void GainMirrorWorldKillWp(user::User& user, const int32_t field_id) {
  if (IsMirrorWorldField(field_id) &&
      job::IsZeroJob(user.character_data().character_stat().job)) {
    static_cast<void>(user.stat().IncWp(kWpPerMirrorWorldKill));
  }
}

void SendMirrorDungeonList(user::User& user, const int32_t field_id) {
  const std::span<const wz::MirrorDungeon> dungeons =
      wz::MirrorDungeonInfo::Get().TownDungeons(field_id);
  if (dungeons.empty()) {
    return;
  }
  std::vector<packets::MirrorDungeonDisplay> displays;
  displays.reserve(dungeons.size());
  for (const wz::MirrorDungeon& dungeon : dungeons) {
    if (!IsVisible(user, dungeon)) {
      continue;
    }
    const bool locked = !PassesQuestDemand(user, dungeon);
    displays.push_back(
        {.key = dungeon.key,
         .locked = locked,
         .text = locked ? std::string{} : DisplayText(user, dungeon)});
  }
  user.socket().SendPacket(packets::SetMirrorDungeonInfo(displays));
}

void EnterMirrorDungeon(FieldManager& manager, user::User& user,
                        const std::string_view key,
                        const FieldClock::time_point now) {
  const Field* field = user.field();
  if (field == nullptr || field->instance() != nullptr) {
    Refuse(user, key, MirrorDungeonEnterFailCode::kUnknown, "not in a town");
    return;
  }
  const wz::MirrorDungeon* dungeon = wz::MirrorDungeonInfo::Get().Find(key);
  if (dungeon == nullptr || dungeon->town_field_id != field->field_id()) {
    Refuse(user, key, MirrorDungeonEnterFailCode::kUnknown,
           "not a dungeon of this town");
    return;
  }
  if (!IsVisible(user, *dungeon) || !PassesQuestDemand(user, *dungeon)) {
    Refuse(user, key, MirrorDungeonEnterFailCode::kUnknown, "locked");
    return;
  }
  if (!dungeon->is_run()) {
    TransferTarget target;
    target.field_id = dungeon->hidden_field_id;
    manager.TransferUser(user, target, now);
    return;
  }
  std::vector<user::User*> members{&user};
  const world::party::PartyMembers& party = user.party().party_members();
  if (party.party_id != 0) {
    if (party.leader_id != user.character_id()) {
      Refuse(user, key, MirrorDungeonEnterFailCode::kNotPartyLeader,
             "not the party leader");
      return;
    }
    for (const uint32_t member_id : party.character_ids) {
      if (member_id == 0 || member_id == user.character_id()) {
        continue;
      }
      user::User* member = field->user_pool().Find(member_id);
      if (member == nullptr) {
        Refuse(user, key, MirrorDungeonEnterFailCode::kMemberElsewhere,
               "a party member is elsewhere");
        return;
      }
      members.push_back(member);
    }
  }
  for (const user::User* member : members) {
    if (!CheckMember(user, *member, *dungeon)) {
      util::LogInfo("[MirrorDungeon] {} refused '{}': member {} lacks a demand",
                    user.character_id(), key, member->character_id());
      return;
    }
  }
  const int32_t boss_id = FindRunBoss(*dungeon);
  FieldInstanceConfig config;
  config.field_ids.reserve(dungeon->units.size());
  for (const wz::MirrorDungeonUnit& unit : dungeon->units) {
    config.field_ids.push_back(unit.field_id);
  }
  config.return_field = dungeon->town_field_id;
  config.name = std::string(kMirrorDungeonRunName);
  auto created = manager.CreateInstance(
      std::move(config),
      std::make_unique<MirrorDungeonRun>(*dungeon, boss_id, now),
      user.character_id(), now);
  if (!created) {
    Refuse(user, key, MirrorDungeonEnterFailCode::kFull,
           InstanceCreateErrorName(created.error()));
    return;
  }
  FieldInstance& instance = **created;
  util::LogInfo("[MirrorDungeon] instance {} {} for {} ({} members, boss {})",
                instance.id(), dungeon->key, user.character_id(),
                members.size(), boss_id);
  const int32_t first_field = dungeon->units.front().field_id;
  for (user::User* member : members) {
    if (dungeon->item_id != 0) {
      const user::ItemDelta ticket{.item_id = dungeon->item_id, .count = -1};
      if (member->inventory()
              .ExchangeItems(std::span(&ticket, 1), 0, false)
              .has_value()) {
        util::LogWarn("[MirrorDungeon] instance {}: {} lost the entry item",
                      instance.id(), member->character_id());
        continue;
      }
    }
    CountEntry(*member, *dungeon);
    if (boss_id != 0) {
      member->socket().SendPacket(
          packets::MirrorDungeonDetail(std::span(&boss_id, 1)));
    }
    if (!manager.EnterInstance(*member, instance, first_field, now)) {
      util::LogWarn("[MirrorDungeon] instance {}: {} could not enter",
                    instance.id(), member->character_id());
      if (member == &user) {
        instance.Finish(FieldInstanceEndReason::kFinished);
        return;
      }
    }
  }
}

void LeaveMirrorDungeon(FieldManager& manager, user::User& user,
                        const FieldClock::time_point now) {
  const Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  if (RunOf(user) != nullptr) {
    FieldInstance& instance = *field->instance();
    const TransferTarget exit = instance.ExitTarget();
    instance.RemoveMember(user.character_id());
    manager.TransferUser(user, exit, now);
    return;
  }
  const wz::MirrorDungeon* dungeon =
      wz::MirrorDungeonInfo::Get().FindByUnitField(field->field_id());
  if (dungeon == nullptr) {
    util::LogInfo("[MirrorDungeon] {} asked to leave field {}, not a stage",
                  user.character_id(), field->field_id());
    return;
  }
  TransferTarget target;
  target.field_id = dungeon->town_field_id;
  manager.TransferUser(user, target, now);
}

std::optional<int32_t> MirrorDungeonStageField(const user::User& user,
                                               const int32_t offset) {
  const MirrorDungeonRun* run = RunOf(user);
  if (run == nullptr || offset == 0) {
    return std::nullopt;
  }
  const wz::MirrorDungeon& dungeon = run->dungeon();
  const std::optional<size_t> unit =
      UnitIndex(dungeon, user.field()->field_id());
  if (!unit) {
    return std::nullopt;
  }
  const int64_t target = static_cast<int64_t>(*unit) + offset;
  if (target < 0 || std::cmp_greater_equal(target, dungeon.units.size()) ||
      (offset > 0 && !run->cleared(*unit))) {
    return std::nullopt;
  }
  return dungeon.units[static_cast<size_t>(target)].field_id;
}

bool SpawnMirrorDungeonBoss(const user::User& user) {
  MirrorDungeonRun* run = RunOf(user);
  if (run == nullptr || run->boss_id() == 0) {
    return false;
  }
  Field& field = *user.field();
  const std::optional<size_t> unit =
      UnitIndex(run->dungeon(), field.field_id());
  if (!unit || !run->dungeon().units[*unit].boss ||
      !run->MarkBossSpawned(*unit)) {
    return false;
  }
  const std::span<const wz::FieldLife> lives = field.field_template().lives();
  const auto spot =
      std::ranges::find(lives, wz::LifeType::kMob, &wz::FieldLife::type);
  const int32_t x = spot != lives.end() ? spot->x : user.position().x;
  const int32_t y = spot != lives.end() ? spot->y : user.position().y;
  if (!field.SpawnMob(run->boss_id(), x, y)) {
    util::LogWarn("[MirrorDungeon] field {}: boss {} did not spawn",
                  field.field_id(), run->boss_id());
    return false;
  }
  return true;
}

bool IsTimeGateVillageEnabled(const user::User& user,
                              const wz::TimeGateVillage& village) {
  if (village.quest_id == 0) {
    return true;
  }
  const quest::QuestState state =
      quest::GetQuestState(user.character_data(), village.quest_id);
  if (village.quest_state == wz::kTimeGateQuestStartedOrCompleted) {
    return state != quest::QuestState::kNone;
  }
  return std::cmp_equal(std::to_underlying(state), village.quest_state);
}

}  // namespace lonems::game::field

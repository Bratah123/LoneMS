#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/boss_constants.h"
#include "game/constants/mob_skill_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kCygnusChamber = 271040100;
constexpr std::string_view kCygnusChamberPortalName = "sp";
constexpr int32_t kCygnusNoWeatherItem = 0;
constexpr std::chrono::milliseconds kCygnusGenesisConfirmSlack{1000};
constexpr uint32_t kCygnusMaxGenesisRetries = 3;
constexpr int64_t kCygnusMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kCygnusMinCoordinate = std::numeric_limits<int16_t>::min();
constexpr int64_t kCygnusMaxCoordinate = std::numeric_limits<int16_t>::max();
constexpr int64_t kCygnusMaxAttackIndex = std::numeric_limits<int8_t>::max();
constexpr int64_t kCygnusMaxParamMs = 3'600'000;
constexpr int64_t kCygnusMinFsmTickMs = 100;
constexpr int64_t kCygnusMaxFsmTickMs = 60'000;
constexpr int64_t kCygnusFsmHealOff = 0;
constexpr int64_t kCygnusFsmHealOn = 1;
constexpr size_t kCygnusMaxKnightScan = 8;
constexpr size_t kCygnusClearActionsBesideMobsAndWarps = 5;

static_assert(constants::kMaxCygnusLeftoverTemplates +
                  constants::kMaxCygnusGardenTemplates +
                  kCygnusClearActionsBesideMobsAndWarps +
                  kMaxFieldInstanceMembers <=
              constants::kMaxQueuedEncounterActions);

struct CygnusParamSpec {
  std::string_view key;
  int64_t low = 0;
  int64_t high = 0;
};

constexpr CygnusParamSpec MakeCygnusIdParam(const std::string_view key) {
  return CygnusParamSpec{.key = key, .low = 1, .high = kCygnusMaxTemplateId};
}

constexpr CygnusParamSpec MakeCygnusCoordinateParam(
    const std::string_view key) {
  return CygnusParamSpec{
      .key = key, .low = kCygnusMinCoordinate, .high = kCygnusMaxCoordinate};
}

constexpr CygnusParamSpec MakeCygnusDurationParam(const std::string_view key,
                                                  const int64_t low) {
  return CygnusParamSpec{.key = key, .low = low, .high = kCygnusMaxParamMs};
}

constexpr CygnusParamSpec kCygnusStandInSpec =
    MakeCygnusIdParam(constants::kCygnusStandInParam);
constexpr CygnusParamSpec kCygnusBossXSpec =
    MakeCygnusCoordinateParam(constants::kCygnusBossXParam);
constexpr CygnusParamSpec kCygnusBossYSpec =
    MakeCygnusCoordinateParam(constants::kCygnusBossYParam);
constexpr CygnusParamSpec kCygnusGardenSpec =
    MakeCygnusIdParam(constants::kCygnusGardenParam);
constexpr CygnusParamSpec kCygnusWeatherItemSpec =
    MakeCygnusIdParam(constants::kCygnusWeatherItemParam);
constexpr CygnusParamSpec kCygnusOpeningMsSpec =
    MakeCygnusDurationParam(constants::kCygnusOpeningMsParam, 1);
constexpr CygnusParamSpec kCygnusGenesisAttackSpec{
    .key = constants::kCygnusGenesisAttackParam,
    .low = 0,
    .high = kCygnusMaxAttackIndex};
constexpr CygnusParamSpec kCygnusGenesisDelaySpec =
    MakeCygnusDurationParam(constants::kCygnusGenesisDelayParam, 0);
constexpr CygnusParamSpec kCygnusFsmHealSpec{
    .key = constants::kCygnusFsmHealParam,
    .low = kCygnusFsmHealOff,
    .high = kCygnusFsmHealOn};
constexpr CygnusParamSpec kCygnusFsmTickMsSpec{
    .key = constants::kCygnusFsmTickMsParam,
    .low = kCygnusMinFsmTickMs,
    .high = kCygnusMaxFsmTickMs};
constexpr CygnusParamSpec kCygnusGardenWaveSpec{
    .key = constants::kCygnusGardenWaveParam,
    .low = 1,
    .high = static_cast<int64_t>(constants::kMaxCygnusGardenSpawns)};
constexpr CygnusParamSpec kCygnusGardenXSpec =
    MakeCygnusCoordinateParam(constants::kCygnusGardenXParam);
constexpr CygnusParamSpec kCygnusGardenYSpec =
    MakeCygnusCoordinateParam(constants::kCygnusGardenYParam);

template <size_t Capacity>
class CygnusTemplateList {
 public:
  [[nodiscard]] bool Add(const int32_t template_id) {
    if (template_id <= 0 || Contains(template_id)) {
      return true;
    }
    if (count_ == Capacity) {
      return false;
    }
    ids_[count_++] = template_id;
    return true;
  }

  [[nodiscard]] bool Contains(const int32_t template_id) const {
    return std::ranges::contains(ids(), template_id);
  }

  [[nodiscard]] std::span<const int32_t> ids() const {
    return std::span(ids_).first(count_);
  }

  [[nodiscard]] size_t size() const { return count_; }

 private:
  std::array<int32_t, Capacity> ids_{};
  size_t count_ = 0;
};

using CygnusLeftoverList =
    CygnusTemplateList<constants::kMaxCygnusLeftoverTemplates>;
using CygnusGardenList =
    CygnusTemplateList<constants::kMaxCygnusGardenTemplates>;

struct CygnusHealSlot {
  int32_t skill = 0;
  int32_t level = 0;
  int32_t hp_below = 0;
  int64_t amount = 0;
  std::chrono::milliseconds interval{};
};

[[nodiscard]] const wz::MobSkillLevelData* FindCygnusSummonLevel(
    const wz::MobSkillInfo& entry) {
  if (entry.skill != mob::MobSkillIdValue(mob::MobSkillId::kSummon) &&
      entry.skill != mob::MobSkillIdValue(mob::MobSkillId::kSummon2)) {
    return nullptr;
  }
  return wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill, entry.level);
}

template <size_t Capacity>
[[nodiscard]] bool AddCygnusLevelSummons(const wz::MobSkillLevelData& level,
                                         CygnusTemplateList<Capacity>& list) {
  for (const int32_t summon : level.summons) {
    if (!list.Add(summon)) {
      return false;
    }
  }
  const size_t groups =
      std::min(level.summon_group_count, level.summon_groups.size());
  for (const std::span<const int32_t> group :
       std::span(level.summon_groups).first(groups)) {
    for (const int32_t summon : group) {
      if (!list.Add(summon)) {
        return false;
      }
    }
  }
  return true;
}

template <size_t Capacity>
[[nodiscard]] bool AddCygnusSummonClosure(CygnusTemplateList<Capacity>& list) {
  for (size_t index = 0; index < list.size(); ++index) {
    const wz::MobTemplate* mob =
        wz::MobInfo::Get().GetMobTemplate(list.ids()[index]);
    if (mob == nullptr) {
      continue;
    }
    for (const wz::MobSkillInfo& entry : mob->skills()) {
      const wz::MobSkillLevelData* level = FindCygnusSummonLevel(entry);
      if (level != nullptr && !AddCygnusLevelSummons(*level, list)) {
        return false;
      }
    }
  }
  return true;
}

[[nodiscard]] bool IsCygnusOnFloor(const wz::FieldTemplate& field,
                                   const int32_t x, const int32_t y) {
  const std::optional<FootholdPoint> floor = GetFootholdUnderneath(field, x, y);
  return floor && floor->y == y;
}

class CygnusEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    if (!context.SpawnMob(room_, stand_in_, boss_x_, boss_y_,
                          mob::MobAppearType::kNormal)) {
      FailStart(context,
                std::format("the stand-in {} was not queued", stand_in_));
      return;
    }
    ready_ = true;
    WakeAt(context.now() + fsm_tick_);
    util::LogInfo(
        "[Instance {}] cygnus: chamber {}, garden {}, stand-in {} at ({}, {}) "
        "wakes boss {}, {} knight and {} leftover templates, garden wave {} x "
        "{} templates at ({}, {}), Dark Genesis attack {} after {} ms, heal "
        "{}",
        context.instance_id(), room_, garden_, stand_in_, boss_x_, boss_y_,
        boss_template_, knights_.size(), leftovers_.size(), garden_wave_,
        garden_templates_.size(), garden_x_, garden_y_, genesis_attack_,
        genesis_delay_.count(),
        heal_ ? std::format("{}/{} at {}% every {} ms", heal_->skill,
                            heal_->level, heal_->hp_below,
                            heal_->interval.count())
              : std::string("off"));
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() || field_id != room_) {
      return;
    }
    if (mob.template_id() == boss_template_ && boss_mob_id_ == 0) {
      OnBossAppeared(context, mob.object_id());
      return;
    }
    if (boss_mob_id_ != 0 && mob.summoner() == boss_mob_id_ &&
        knights_.Contains(mob.template_id())) {
      util::LogInfo("[Instance {}] cygnus: knight {} is object {}",
                    context.instance_id(), mob.template_id(), mob.object_id());
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || field_id != room_ || boss_mob_id_ == 0) {
      return;
    }
    if (mob.object_id() == boss_mob_id_) {
      ClearChamber(context, event);
      return;
    }
    if (mob.summoner() != boss_mob_id_ ||
        !knights_.Contains(mob.template_id())) {
      return;
    }
    const size_t others = CountOtherKnights(context, mob.object_id());
    if (others != 0) {
      util::LogInfo(
          "[Instance {}] cygnus: knight {} fell to {}, {} knights still stand",
          context.instance_id(), mob.template_id(), event.last_hitter, others);
      return;
    }
    const FieldClock::time_point now = context.now();
    genesis_owed_ = true;
    genesis_retries_ = 0;
    genesis_warned_ = false;
    awake_since_ = now;
    WakeAt(now + genesis_delay_);
    util::LogInfo(
        "[Instance {}] cygnus: the last knight {} fell to {}, Dark Genesis is "
        "owed",
        context.instance_id(), mob.template_id(), event.last_hitter);
  }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running()) {
      return;
    }
    const FieldClock::time_point now = context.now();
    if (boss_mob_id_ == 0) {
      WatchStandIn(context, now);
      return;
    }
    const std::optional<mob::MobView> boss =
        context.GetMob(room_, boss_mob_id_);
    if (!boss || !boss->alive) {
      util::LogWarn(
          "[Instance {}] cygnus: boss object {} left the chamber without "
          "dying, the run waits for its clock",
          context.instance_id(), boss_mob_id_);
      return;
    }
    if (heal_) {
      TryHeal(context, *heal_, *boss, now);
    }
    UpdateDarkGenesis(context, *boss, now);
    WakeAt(now + fsm_tick_);
  }

  void OnUserEnter(EncounterContext& context, const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_ || field_id != garden_) {
      return;
    }
    garden_entered_ = true;
    if (!running()) {
      return;
    }
    TrackGardenUser(character_id);
    SpawnGardenWave(context, character_id);
  }

  void OnUserLeave([[maybe_unused]] EncounterContext& context,
                   const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_ || field_id != garden_) {
      return;
    }
    std::ranges::replace(garden_users_, character_id, uint32_t{0});
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    ClearWake();
    if (!ready_) {
      return;
    }
    context.BlowWeather(room_, kCygnusNoWeatherItem, {});
    if (garden_entered_) {
      context.BlowWeather(garden_, kCygnusNoWeatherItem, {});
    }
    util::LogInfo("[Instance {}] cygnus: the run ended uncleared",
                  context.instance_id());
  }

 private:
  void OnBossAppeared(EncounterContext& context, const ObjectId mob_id) {
    boss_mob_id_ = mob_id;
    if (!context.BlowWeather(room_, weather_item_,
                             constants::kCygnusOpeningLine,
                             static_cast<int32_t>(opening_.count()))) {
      util::LogWarn("[Instance {}] cygnus: the opening line was not queued",
                    context.instance_id());
    }
    WakeAt(context.now() + fsm_tick_);
    util::LogInfo("[Instance {}] cygnus: boss {} is object {} in chamber {}",
                  context.instance_id(), boss_template_, boss_mob_id_, room_);
  }

  void WatchStandIn(EncounterContext& context,
                    const FieldClock::time_point now) {
    if (const std::optional<ObjectId> boss =
            context.FindMob(room_, boss_template_)) {
      OnBossAppeared(context, *boss);
      return;
    }
    if (context.FindMob(room_, stand_in_)) {
      WakeAt(now + fsm_tick_);
      return;
    }
    util::LogWarn(
        "[Instance {}] cygnus: the stand-in {} left without reviving into {}, "
        "the run waits for its clock",
        context.instance_id(), stand_in_, boss_template_);
  }

  void TryHeal(EncounterContext& context, const CygnusHealSlot& heal,
               const mob::MobView& boss, const FieldClock::time_point now) {
    const bool above_gate =
        heal.hp_below > 0 && std::cmp_greater(boss.hp_percent, heal.hp_below);
    if (above_gate || (next_heal_at_ && now < *next_heal_at_)) {
      return;
    }
    if (!context.RunMobAction(room_, boss_mob_id_,
                              mob::HealMobAction{.target = boss_mob_id_,
                                                 .amount = heal.amount,
                                                 .skill = heal.skill,
                                                 .level = heal.level})) {
      util::LogWarn("[Instance {}] cygnus: heal {}/{} not queued",
                    context.instance_id(), heal.skill, heal.level);
      return;
    }
    context.ForcedMobAction(room_, boss_mob_id_);
    next_heal_at_ = now + heal.interval;
    util::LogInfo("[Instance {}] cygnus: heal {}/{} for {} at {}% HP{}",
                  context.instance_id(), heal.skill, heal.level, heal.amount,
                  boss.hp_percent,
                  boss.cast_disabled ? " while she sleeps" : "");
  }

  void ConfirmDarkGenesis(EncounterContext& context, const mob::MobView& boss,
                          const FieldClock::time_point now) {
    if (!genesis_forced_at_) {
      return;
    }
    if (boss.forced_attacks_taken != genesis_taken_before_) {
      genesis_forced_at_.reset();
      return;
    }
    const FieldClock::time_point expired =
        *genesis_forced_at_ + constants::kForcedMobAttackWindow +
        kCygnusGenesisConfirmSlack;
    if (now < expired) {
      WakeAt(expired);
      return;
    }
    genesis_forced_at_.reset();
    if (genesis_retries_ >= kCygnusMaxGenesisRetries) {
      util::LogWarn(
          "[Instance {}] cygnus: Dark Genesis was not attacked after {} "
          "forces, dropped",
          context.instance_id(), genesis_retries_ + 1);
      return;
    }
    ++genesis_retries_;
    genesis_owed_ = true;
    util::LogWarn(
        "[Instance {}] cygnus: Dark Genesis was not attacked within its "
        "window, owed again (retry {} of {})",
        context.instance_id(), genesis_retries_, kCygnusMaxGenesisRetries);
  }

  void UpdateDarkGenesis(EncounterContext& context, const mob::MobView& boss,
                         const FieldClock::time_point now) {
    ConfirmDarkGenesis(context, boss, now);
    if (boss.cast_disabled) {
      awake_since_.reset();
      return;
    }
    if (!awake_since_) {
      awake_since_ = now;
    }
    if (!genesis_owed_) {
      return;
    }
    const FieldClock::time_point due = *awake_since_ + genesis_delay_;
    if (now < due) {
      WakeAt(due);
      return;
    }
    if (boss.skill_pending || boss.controller == 0) {
      util::LogDebug(
          "[Instance {}] cygnus: Dark Genesis waits, skill pending {}, "
          "controller {}",
          context.instance_id(), boss.skill_pending, boss.controller);
      return;
    }
    if (!genesis_warned_) {
      if (!context.MobNotice(room_, constants::kCygnusGenesisWarning)) {
        util::LogWarn(
            "[Instance {}] cygnus: Dark Genesis warning not queued, retried",
            context.instance_id());
        return;
      }
      genesis_warned_ = true;
    }
    if (!context.ForceMobAttack(room_, boss_mob_id_, genesis_attack_)) {
      util::LogWarn("[Instance {}] cygnus: Dark Genesis not queued, retried",
                    context.instance_id());
      return;
    }
    genesis_owed_ = false;
    genesis_forced_at_ = now;
    genesis_taken_before_ = boss.forced_attacks_taken;
    util::LogInfo(
        "[Instance {}] cygnus: Dark Genesis (attack {}) forced on controller "
        "{}",
        context.instance_id(), genesis_attack_, boss.controller);
  }

  [[nodiscard]] size_t CountOtherKnights(const EncounterContext& context,
                                         const ObjectId dying) const {
    size_t standing = 0;
    for (const int32_t knight : knights_.ids()) {
      std::array<ObjectId, kCygnusMaxKnightScan> found{};
      const size_t count = context.FindMobs(room_, knight, found);
      standing += static_cast<size_t>(std::ranges::count_if(
          std::span(found).first(count),
          [dying](const ObjectId mob_id) { return mob_id != dying; }));
    }
    return standing;
  }

  void TrackGardenUser(const uint32_t character_id) {
    if (std::ranges::contains(garden_users_, character_id)) {
      return;
    }
    const auto free = std::ranges::find(garden_users_, uint32_t{0});
    if (free != garden_users_.end()) {
      *free = character_id;
    }
  }

  void SpawnGardenWave(EncounterContext& context,
                       const uint32_t character_id) {
    const FieldClock::time_point now = context.now();
    if (context.CountMobs(garden_, garden_leftovers_.ids()) != 0 ||
        (garden_wave_queued_at_ && now - *garden_wave_queued_at_ < fsm_tick_)) {
      return;
    }
    for (const int32_t knight : garden_templates_.ids()) {
      for (int32_t count = 0; count < garden_wave_; ++count) {
        if (!context.SpawnMob(garden_, knight, garden_x_, garden_y_,
                              mob::MobAppearType::kRegen)) {
          util::LogWarn("[Instance {}] cygnus: garden knight {} not queued",
                        context.instance_id(), knight);
          return;
        }
      }
    }
    garden_wave_queued_at_ = now;
    util::LogInfo(
        "[Instance {}] cygnus: {} entered an empty garden {}, {} x {} "
        "knights",
        context.instance_id(), character_id, garden_, garden_wave_,
        garden_templates_.size());
  }

  void ClearChamber(EncounterContext& context,
                    const mob::MobDeathEvent& event) {
    std::array<EncounterLeftover, constants::kMaxCygnusLeftoverTemplates +
                                      constants::kMaxCygnusGardenTemplates>
        leftovers{};
    size_t count = 0;
    for (const int32_t template_id : leftovers_.ids()) {
      leftovers[count++] = EncounterLeftover{.field_id = room_,
                                             .template_id = template_id,
                                             .leave = mob::MobLeaveType::kDie};
    }
    if (garden_entered_) {
      for (const int32_t template_id : garden_leftovers_.ids()) {
        leftovers[count++] =
            EncounterLeftover{.field_id = garden_,
                              .template_id = template_id,
                              .leave = mob::MobLeaveType::kDie};
      }
    }
    Clear(context, std::span(leftovers).first(count), {});
    context.BlowWeather(room_, kCygnusNoWeatherItem, {});
    context.FieldNotice(
        room_, EncounterTextNotice{.text = constants::kCygnusClearText});
    ReturnGardenUsers(context);
    ClearWake();
    util::LogInfo("[Instance {}] cygnus: boss {} fell to {}, cleared",
                  context.instance_id(), boss_template_, event.last_hitter);
  }

  void ReturnGardenUsers(EncounterContext& context) {
    for (uint32_t& character_id : garden_users_) {
      if (character_id == 0 ||
          !context.IsLivingUserIn(garden_, character_id)) {
        continue;
      }
      if (!context.WarpUsers(character_id, room_, room_portal_, true, true)) {
        util::LogWarn("[Instance {}] cygnus: return of {} not queued",
                      context.instance_id(), character_id);
        continue;
      }
      util::LogInfo("[Instance {}] cygnus: {} returns from the garden",
                    context.instance_id(), character_id);
      character_id = 0;
    }
  }

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    return ReadParams(context) && PrepareRooms(context) &&
           PrepareBoss(context) && PrepareGenesis(context) &&
           PrepareHeal(context) && PrepareSummons(context) &&
           PrepareWeather(context);
  }

  [[nodiscard]] bool ReadParam(EncounterContext& context,
                               const CygnusParamSpec& spec, int64_t& out) {
    const std::optional<int64_t> value = context.Param(spec.key);
    if (!value) {
      FailStart(context, std::format("the event lacks the {} param", spec.key));
      return false;
    }
    if (*value < spec.low || *value > spec.high) {
      FailStart(context,
                std::format("the event's {} param is {}, it must be {} to {}",
                            spec.key, *value, spec.low, spec.high));
      return false;
    }
    out = *value;
    return true;
  }

  [[nodiscard]] bool ReadInt32Param(EncounterContext& context,
                                    const CygnusParamSpec& spec,
                                    int32_t& out) {
    int64_t read = 0;
    if (!ReadParam(context, spec, read)) {
      return false;
    }
    out = static_cast<int32_t>(read);
    return true;
  }

  [[nodiscard]] bool ReadMsParam(EncounterContext& context,
                                 const CygnusParamSpec& spec,
                                 std::chrono::milliseconds& out) {
    int64_t read = 0;
    if (!ReadParam(context, spec, read)) {
      return false;
    }
    out = std::chrono::milliseconds(read);
    return true;
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    int64_t fsm_heal = 0;
    if (!ReadInt32Param(context, kCygnusStandInSpec, stand_in_) ||
        !ReadInt32Param(context, kCygnusBossXSpec, boss_x_) ||
        !ReadInt32Param(context, kCygnusBossYSpec, boss_y_) ||
        !ReadInt32Param(context, kCygnusGardenSpec, garden_) ||
        !ReadInt32Param(context, kCygnusWeatherItemSpec, weather_item_) ||
        !ReadMsParam(context, kCygnusOpeningMsSpec, opening_) ||
        !ReadInt32Param(context, kCygnusGenesisAttackSpec, genesis_attack_) ||
        !ReadMsParam(context, kCygnusGenesisDelaySpec, genesis_delay_) ||
        !ReadParam(context, kCygnusFsmHealSpec, fsm_heal) ||
        !ReadMsParam(context, kCygnusFsmTickMsSpec, fsm_tick_) ||
        !ReadInt32Param(context, kCygnusGardenWaveSpec, garden_wave_) ||
        !ReadInt32Param(context, kCygnusGardenXSpec, garden_x_) ||
        !ReadInt32Param(context, kCygnusGardenYSpec, garden_y_)) {
      return false;
    }
    fsm_heal_ = fsm_heal == kCygnusFsmHealOn;
    return true;
  }

  [[nodiscard]] bool PrepareRooms(EncounterContext& context) {
    room_ = context.entry_field_id();
    const wz::FieldInfo& fields = wz::FieldInfo::Get();
    const wz::FieldTemplate* room = fields.GetField(room_);
    if (room == nullptr || !IsInstanceField(context, room_)) {
      FailStart(context, std::format("the entry field {} is no listed Map.wz "
                                     "field",
                                     room_));
      return false;
    }
    const wz::Portal* portal = room->GetPortalByName(kCygnusChamberPortalName);
    if (portal == nullptr || !std::in_range<uint8_t>(portal->sn)) {
      FailStart(context, std::format("the chamber {} has no {} portal", room_,
                                     kCygnusChamberPortalName));
      return false;
    }
    room_portal_ = static_cast<uint8_t>(portal->sn);
    if (!IsCygnusOnFloor(*room, boss_x_, boss_y_)) {
      FailStart(context,
                std::format("({}, {}) is on no foothold of the chamber {}",
                            boss_x_, boss_y_, room_));
      return false;
    }
    const wz::FieldTemplate* garden = fields.GetField(garden_);
    if (garden == nullptr || garden_ == room_ ||
        !IsInstanceField(context, garden_)) {
      FailStart(context, std::format("the garden {} is no listed Map.wz "
                                     "field beside the chamber",
                                     garden_));
      return false;
    }
    if (!IsCygnusOnFloor(*garden, garden_x_, garden_y_)) {
      FailStart(context,
                std::format("({}, {}) is on no foothold of the garden {}",
                            garden_x_, garden_y_, garden_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareBoss(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    const wz::MobTemplate* stand_in = mobs.GetMobTemplate(stand_in_);
    if (stand_in == nullptr || stand_in->revives().size() != 1) {
      FailStart(context, std::format("the stand-in {} is no Mob.wz template "
                                     "with exactly one revive",
                                     stand_in_));
      return false;
    }
    boss_template_ = stand_in->revives().front();
    boss_ = mobs.GetMobTemplate(boss_template_);
    if (boss_ == nullptr) {
      FailStart(context, std::format("Mob.wz lacks the boss {}, the revive of "
                                     "stand-in {}",
                                     boss_template_, stand_in_));
      return false;
    }
    const std::span<const wz::MobBanMap> bans = boss_->ban_maps();
    if (bans.empty() || bans.front().field != garden_) {
      FailStart(context, std::format("the boss {} does not ban to the garden "
                                     "{}",
                                     boss_template_, garden_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareGenesis(EncounterContext& context) {
    const std::span<const wz::MobAttackInfo> attacks = boss_->attacks();
    if (std::cmp_greater_equal(genesis_attack_, attacks.size()) ||
        attacks[static_cast<size_t>(genesis_attack_)].only_fsm == 0) {
      FailStart(context, std::format("the boss {} has no onlyFsm attack {}",
                                     boss_template_, genesis_attack_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareHeal(EncounterContext& context) {
    if (!fsm_heal_) {
      return true;
    }
    const int32_t heal = mob::MobSkillIdValue(mob::MobSkillId::kHealM);
    const std::span<const wz::MobSkillInfo> skills = boss_->skills();
    const auto entry =
        std::ranges::find_if(skills, [heal](const wz::MobSkillInfo& skill) {
          return skill.skill == heal && skill.only_fsm != 0;
        });
    const wz::MobSkillLevelData* level =
        entry != skills.end()
            ? wz::SkillInfo::Get().GetMobSkillLevelData(entry->skill,
                                                        entry->level)
            : nullptr;
    if (level == nullptr || level->x <= 0 || level->GetInterval() <= 0) {
      FailStart(context,
                std::format("the boss {} has no onlyFsm {} slot with a heal "
                            "and an interval",
                            boss_template_, heal));
      return false;
    }
    heal_ = CygnusHealSlot{.skill = entry->skill,
                           .level = entry->level,
                           .hp_below = level->GetHpBelow(),
                           .amount = level->x,
                           .interval = std::chrono::seconds(
                               level->GetInterval())};
    return true;
  }

  [[nodiscard]] bool PrepareSummons(EncounterContext& context) {
    bool garden_level_found = false;
    for (const wz::MobSkillInfo& entry : boss_->skills()) {
      const wz::MobSkillLevelData* level = FindCygnusSummonLevel(entry);
      if (level == nullptr) {
        continue;
      }
      if (!AddCygnusLevelSummons(*level, leftovers_) ||
          (level->exchange_attack != 0 &&
           !AddCygnusLevelSummons(*level, knights_))) {
        return FailSummons(context, constants::kMaxCygnusLeftoverTemplates);
      }
      if (entry.level == constants::kCygnusGardenSummonLevel) {
        garden_level_found = true;
        if (!AddCygnusLevelSummons(*level, garden_templates_)) {
          return FailSummons(context, constants::kMaxCygnusGardenTemplates);
        }
      }
    }
    if (!AddCygnusSummonClosure(leftovers_)) {
      return FailSummons(context, constants::kMaxCygnusLeftoverTemplates);
    }
    for (const int32_t knight : garden_templates_.ids()) {
      static_cast<void>(garden_leftovers_.Add(knight));
    }
    if (!AddCygnusSummonClosure(garden_leftovers_)) {
      return FailSummons(context, constants::kMaxCygnusGardenTemplates);
    }
    if (knights_.size() == 0) {
      FailStart(context, std::format("the boss {} summons no exchangeAttack "
                                     "knights",
                                     boss_template_));
      return false;
    }
    if (!garden_level_found || garden_templates_.size() == 0) {
      FailStart(context, std::format("the boss {} has no summon level {} for "
                                     "the garden",
                                     boss_template_,
                                     constants::kCygnusGardenSummonLevel));
      return false;
    }
    return PrepareGardenWave(context);
  }

  [[nodiscard]] bool PrepareGardenWave(EncounterContext& context) {
    const size_t spawns =
        static_cast<size_t>(garden_wave_) * garden_templates_.size();
    if (spawns > constants::kMaxCygnusGardenSpawns) {
      FailStart(context,
                std::format("the garden wave {} x {} templates passes {} mobs",
                            garden_wave_, garden_templates_.size(),
                            constants::kMaxCygnusGardenSpawns));
      return false;
    }
    for (const int32_t knight : garden_templates_.ids()) {
      if (wz::MobInfo::Get().GetMobTemplate(knight) == nullptr) {
        FailStart(context, std::format("the garden knight {} is no Mob.wz "
                                       "template",
                                       knight));
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool FailSummons(EncounterContext& context,
                                 const size_t capacity) {
    FailStart(context,
              std::format("the summons of boss {} pass {} templates",
                          boss_template_, capacity));
    return false;
  }

  [[nodiscard]] bool PrepareWeather(EncounterContext& context) {
    if (!IsBlowWeatherItem(weather_item_)) {
      FailStart(context,
                std::format("the {} {} is no 512 weather item with a path",
                            constants::kCygnusWeatherItemParam,
                            weather_item_));
      return false;
    }
    return true;
  }

  bool ready_ = false;
  int32_t room_ = 0;
  int32_t garden_ = 0;
  uint8_t room_portal_ = 0;
  int32_t stand_in_ = 0;
  int32_t boss_template_ = 0;
  const wz::MobTemplate* boss_ = nullptr;
  int32_t boss_x_ = 0;
  int32_t boss_y_ = 0;
  int32_t weather_item_ = 0;
  std::chrono::milliseconds opening_{};
  int32_t genesis_attack_ = 0;
  std::chrono::milliseconds genesis_delay_{};
  bool fsm_heal_ = false;
  std::chrono::milliseconds fsm_tick_{};
  int32_t garden_wave_ = 0;
  int32_t garden_x_ = 0;
  int32_t garden_y_ = 0;
  std::optional<CygnusHealSlot> heal_;
  CygnusLeftoverList knights_;
  CygnusLeftoverList leftovers_;
  CygnusGardenList garden_templates_;
  CygnusGardenList garden_leftovers_;
  ObjectId boss_mob_id_ = 0;
  bool genesis_owed_ = false;
  std::optional<FieldClock::time_point> genesis_forced_at_;
  uint32_t genesis_taken_before_ = 0;
  uint32_t genesis_retries_ = 0;
  bool genesis_warned_ = false;
  std::optional<FieldClock::time_point> awake_since_;
  std::optional<FieldClock::time_point> next_heal_at_;
  bool garden_entered_ = false;
  std::optional<FieldClock::time_point> garden_wave_queued_at_;
  std::array<uint32_t, kMaxFieldInstanceMembers> garden_users_{};
};

}

LONEMS_ENCOUNTER(CygnusEncounter, kCygnusChamber);

}

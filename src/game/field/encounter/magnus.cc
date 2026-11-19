#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/obtacle_atom_rain.h"
#include "game/field/field_config.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "net/packets/field/field_packet.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/effect_art_info.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kMagnusHardRoom = 401060100;
constexpr int32_t kMagnusNormalRoom = 401060200;
constexpr int32_t kMagnusEasyRoom = 401060300;
constexpr int32_t kMagnusPlainFieldType = 0;
constexpr size_t kMagnusZoneCount = 4;
constexpr size_t kMagnusZoneThresholdCount = kMagnusZoneCount - 1;
constexpr size_t kMagnusMaxStoneKinds = kMaxObtacleAtomRainKinds;
constexpr auto kMagnusStageCount =
    static_cast<size_t>(kObtacleAtomRainStageCount);

constexpr std::string_view kMagnusBossParam = "boss";
constexpr std::string_view kMagnusBossXParam = "bossX";
constexpr std::array<std::string_view, kMagnusZoneThresholdCount>
    kMagnusZoneAtParams{"zone2At", "zone3At", "zone4At"};
constexpr std::array<std::string_view, kMagnusMaxStoneKinds>
    kMagnusStoneTypeParams{"stone1Type", "stone2Type", "stone3Type",
                           "stone4Type"};
constexpr std::array<std::string_view, kMagnusMaxStoneKinds>
    kMagnusStoneDamageParams{"stone1Damage", "stone2Damage", "stone3Damage",
                             "stone4Damage"};
constexpr std::array<std::string_view, kMagnusMaxStoneKinds>
    kMagnusStoneFromParams{"stone1From", "stone2From", "stone3From",
                           "stone4From"};
constexpr std::array<std::string_view, kMagnusStageCount>
    kMagnusStageIntervalParams{"stage1Interval", "stage2Interval",
                               "stage3Interval", "stage4Interval"};
constexpr std::array<std::string_view, kMagnusStageCount>
    kMagnusStageCountParams{"stage1Count", "stage2Count", "stage3Count",
                            "stage4Count"};
constexpr std::string_view kMagnusStoneSpeedParam = "stoneSpeed";
constexpr std::string_view kMagnusStoneSpeedFactorParam = "stoneSpeedFactor";
constexpr std::string_view kMagnusStoneSpreadParam = "stoneSpread";
constexpr std::string_view kMagnusGasVentsParam = "gasVents";
constexpr std::string_view kMagnusGasSkillParam = "gasSkill";
constexpr std::string_view kMagnusGasLevelParam = "gasLevel";
constexpr std::string_view kMagnusGasIgnoreResistParam = "gasIgnoreResist";
constexpr std::string_view kMagnusGasSecondsParam = "gasSeconds";
constexpr std::array<std::string_view, kMagnusStageCount>
    kMagnusGasIntervalParams{"gasInterval1", "gasInterval2", "gasInterval3",
                             "gasInterval4"};

struct MagnusParamRange {
  int64_t low = 0;
  int64_t high = 0;
};

constexpr MagnusParamRange kMagnusBossRange{.low = 1, .high = 9'999'999};
constexpr MagnusParamRange kMagnusZoneAtRange{.low = 1, .high = 99};
constexpr MagnusParamRange kMagnusStoneTypeRange{.low = 0, .high = 9'999};
constexpr MagnusParamRange kMagnusStoneDamageRange{.low = 0, .high = 100};
constexpr MagnusParamRange kMagnusStoneFromRange{
    .low = kObtacleAtomRainFirstStage, .high = kObtacleAtomRainStageCount};
constexpr MagnusParamRange kMagnusStageIntervalRange{.low = 500,
                                                     .high = 600'000};
constexpr MagnusParamRange kMagnusStageCountRange{
    .low = 1, .high = static_cast<int64_t>(kMaxObstacleAtomsPerPacket)};
constexpr MagnusParamRange kMagnusStoneSpeedRange{.low = 1, .high = 10'000};
constexpr MagnusParamRange kMagnusStoneSpeedFactorRange{.low = 1,
                                                        .high = 100};
constexpr MagnusParamRange kMagnusStoneSpreadRange{.low = 0, .high = 60'000};
constexpr MagnusParamRange kMagnusGasVentsRange{
    .low = 0, .high = static_cast<int64_t>(kMaxDebuffObjs)};
constexpr MagnusParamRange kMagnusGasSkillRange{.low = 1, .high = 999};
constexpr MagnusParamRange kMagnusGasLevelRange{.low = 1, .high = 999};
constexpr MagnusParamRange kMagnusGasIgnoreResistRange{.low = 0, .high = 1};
constexpr MagnusParamRange kMagnusGasSecondsRange{.low = 1, .high = 600};
constexpr MagnusParamRange kMagnusGasIntervalRange{.low = 1'000,
                                                   .high = 3'600'000};
constexpr MagnusParamRange kMagnusBossXRange{.low = -32'768, .high = 32'767};

[[nodiscard]] std::string MagnusParamError(const std::string_view key,
                                           const MagnusParamRange range) {
  return std::format("the event's {} param is missing or outside {} to {}",
                     key, range.low, range.high);
}

[[nodiscard]] std::optional<int32_t> MagnusRangedParam(
    const EncounterContext& context, const std::string_view key,
    const MagnusParamRange range) {
  const std::optional<int64_t> value = context.Param(key);
  if (!value || *value < range.low || *value > range.high) {
    return std::nullopt;
  }
  return static_cast<int32_t>(*value);
}

[[nodiscard]] FieldClock::duration MagnusMilliseconds(const int64_t ms) {
  return std::chrono::milliseconds(ms);
}

class MagnusEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    ready_ = true;
    if (!context.SpawnMob(room_, boss_template_, boss_x_, rain_.floor().y,
                          mob::MobAppearType::kNormal)) {
      ready_ = false;
      FailStart(context,
                std::format("Magnus {} was not queued", boss_template_));
      return;
    }
    const FieldClock::time_point now = context.now();
    stage_ = kObtacleAtomRainFirstStage;
    rain_.Start(stage_, now);
    last_gas_off_ = now;
    next_gas_at_ = gas_enabled() ? now + gas_interval() : kMagnusNever;
    RearmWake();
    util::LogInfo(
        "[Instance {}] magnus: Magnus {} in room {} at ({}, {}), floor {} to "
        "{}, stones from y {}, zones at {}/{}/{} %, {} stone kinds, {} gas "
        "vents of {}",
        context.instance_id(), boss_template_, room_, boss_x_,
        rain_.floor().y, rain_.floor().left, rain_.floor().right,
        rain_.start_y(), zone_at_[0], zone_at_[1], zone_at_[2], kind_count_,
        gas_vents_, vents_.size());
  }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running()) {
      return;
    }
    const FieldClock::time_point now = context.now();
    rain_.Fire(context, room_, now);
    if (gas_on_ && now >= gas_off_at_) {
      GasOff(context, now);
    } else if (!gas_on_ && gas_enabled() && now >= next_gas_at_) {
      GasOn(context, now);
    }
    RearmWake();
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() || field_id != room_ ||
        mob.template_id() != boss_template_ || boss_mob_id_ != 0) {
      return;
    }
    boss_mob_id_ = mob.object_id();
    if (!context.SetMobZone(room_, boss_mob_id_, stage_)) {
      util::LogWarn("[Instance {}] magnus: zone {} of Magnus {} not queued",
                    context.instance_id(), stage_, boss_mob_id_);
    }
    util::LogInfo("[Instance {}] magnus: Magnus {} is object {} in room {}",
                  context.instance_id(), boss_template_, boss_mob_id_, room_);
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (!ready_ || !running() || field_id != room_ || !IsBoss(mob)) {
      return;
    }
    const int32_t reached = StageAt(event.hp_percent_after);
    if (reached <= stage_) {
      return;
    }
    const FieldClock::time_point now = context.now();
    stage_ = reached;
    if (!context.SetMobZone(room_, mob.object_id(), stage_)) {
      util::LogWarn("[Instance {}] magnus: zone {} of Magnus {} not queued",
                    context.instance_id(), stage_, mob.object_id());
    }
    rain_.SetStage(stage_, now);
    if (gas_enabled() && !gas_on_) {
      next_gas_at_ = std::min(next_gas_at_, last_gas_off_ + gas_interval());
    }
    RearmWake();
    util::LogInfo(
        "[Instance {}] magnus: Magnus at {} % HP, stage {} and zone {}, {} "
        "stones every {} ms{}",
        context.instance_id(), event.hp_percent_after, stage_, stage_,
        stage_count(), stage_interval_ms(),
        gas_enabled() ? std::format(", gas every {} ms", gas_interval_ms())
                      : std::string());
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || field_id != room_ || !IsBoss(mob)) {
      return;
    }
    ClearHazards(context);
    util::LogInfo(
        "[Instance {}] magnus: Magnus {} fell to {} at stage {} after {} gas "
        "waves, cleared",
        context.instance_id(), boss_template_, event.last_hitter, stage_,
        gas_wave_);
    Clear(context, {}, {});
  }

  void OnDebuffObjCollision(EncounterContext& context,
                            const uint32_t character_id,
                            const int32_t field_id, const uint32_t key,
                            const uint32_t data_type) override {
    if (!ready_ || !running() || field_id != room_) {
      return;
    }
    if (!gas_on_ || data_type != constants::kUnknownDebuffObjDataType ||
        !std::ranges::contains(live_gas_keys(), key) ||
        !context.IsLivingUserIn(room_, character_id)) {
      util::LogDebug(
          "[Instance {}] magnus: gas contact of {} with key {} and data type "
          "{} matches no live gas, ignored",
          context.instance_id(), character_id, key, data_type);
      return;
    }
    if (!context.ApplyUserDisease(room_, character_id, gas_skill_, gas_level_,
                                  gas_ignore_resist_, true)) {
      util::LogWarn("[Instance {}] magnus: gas stun of {} not queued",
                    context.instance_id(), character_id);
      return;
    }
    util::LogDebug("[Instance {}] magnus: {} touched gas key {}, {}/{} stun",
                   context.instance_id(), character_id, key, gas_skill_,
                   gas_level_);
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    if (!ready_) {
      return;
    }
    ClearHazards(context);
    util::LogInfo("[Instance {}] magnus: the run ended at stage {}, stones "
                  "and gas cleared",
                  context.instance_id(), stage_);
  }

 private:
  static constexpr FieldClock::time_point kMagnusNever =
      FieldClock::time_point::max();

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    const std::span<const int32_t> rooms = context.field_ids();
    if (rooms.size() != 1 || rooms.front() != context.entry_field_id()) {
      FailStart(context,
                std::format("the event lists {} fields, it needs the throne "
                            "room alone",
                            rooms.size()));
      return false;
    }
    room_ = rooms.front();
    const wz::FieldTemplate* room = wz::FieldInfo::Get().GetField(room_);
    if (room == nullptr) {
      FailStart(context, std::format("Map.wz lacks the room {}", room_));
      return false;
    }
    if (room->field_type() != kMagnusPlainFieldType ||
        room->dec_interval() <= 0) {
      FailStart(context,
                std::format("the room {} has fieldType {} and decInterval {}, "
                            "it needs a plain field with a drain interval",
                            room_, room->field_type(), room->dec_interval()));
      return false;
    }
    return PrepareBoss(context) && PrepareZones(context) &&
           PrepareRain(context, *room) && PrepareGas(context, *room) &&
           PrepareBossX(context);
  }

  [[nodiscard]] bool PrepareBoss(EncounterContext& context) {
    const std::optional<int32_t> boss =
        MagnusRangedParam(context, kMagnusBossParam, kMagnusBossRange);
    if (!boss) {
      FailStart(context, MagnusParamError(kMagnusBossParam, kMagnusBossRange));
      return false;
    }
    const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(*boss);
    if (mob == nullptr || mob->hp_tag_color() == 0 ||
        mob->mob_zones().size() != kMagnusZoneCount ||
        !wz::MobZoneInfo::Get().IsHaveMobZoneInfo(*boss)) {
      FailStart(context,
                std::format("boss {} needs a Mob.wz template with an "
                            "hpTagColor, {} mobZone rects and a MobZoneInfo "
                            "entry",
                            *boss, kMagnusZoneCount));
      return false;
    }
    boss_template_ = *boss;
    return true;
  }

  [[nodiscard]] bool PrepareZones(EncounterContext& context) {
    int32_t previous = static_cast<int32_t>(kMagnusZoneAtRange.high) + 1;
    for (size_t index = 0; index < kMagnusZoneThresholdCount; ++index) {
      const std::string_view key = kMagnusZoneAtParams[index];
      const std::optional<int32_t> at =
          MagnusRangedParam(context, key, kMagnusZoneAtRange);
      if (!at) {
        FailStart(context, MagnusParamError(key, kMagnusZoneAtRange));
        return false;
      }
      if (*at >= previous) {
        FailStart(context,
                  std::format("the event's {} param {} does not fall below "
                              "the stage before it",
                              key, *at));
        return false;
      }
      zone_at_[index] = *at;
      previous = *at;
    }
    return true;
  }

  [[nodiscard]] bool ReadStoneKinds(EncounterContext& context,
                                    ObtacleAtomRainPlan& plan) {
    for (size_t index = 0; index < kMagnusMaxStoneKinds; ++index) {
      if (!context.Param(kMagnusStoneTypeParams[index])) {
        break;
      }
      const std::optional<int32_t> type = MagnusRangedParam(
          context, kMagnusStoneTypeParams[index], kMagnusStoneTypeRange);
      const std::optional<int32_t> damage = MagnusRangedParam(
          context, kMagnusStoneDamageParams[index], kMagnusStoneDamageRange);
      const std::optional<int32_t> from = MagnusRangedParam(
          context, kMagnusStoneFromParams[index], kMagnusStoneFromRange);
      if (!type || !damage || !from) {
        FailStart(context,
                  std::format("stone {} needs {} {} to {}, {} {} to {} and {} "
                              "{} to {}",
                              index + 1, kMagnusStoneTypeParams[index],
                              kMagnusStoneTypeRange.low,
                              kMagnusStoneTypeRange.high,
                              kMagnusStoneDamageParams[index],
                              kMagnusStoneDamageRange.low,
                              kMagnusStoneDamageRange.high,
                              kMagnusStoneFromParams[index],
                              kMagnusStoneFromRange.low,
                              kMagnusStoneFromRange.high));
        return false;
      }
      plan.kinds[plan.kind_count++] =
          ObtacleAtomKind{.type = static_cast<uint32_t>(*type),
                          .damage_r = static_cast<uint32_t>(*damage),
                          .from_stage = *from};
    }
    kind_count_ = plan.kind_count;
    return true;
  }

  [[nodiscard]] bool ReadStoneWaves(EncounterContext& context,
                                    ObtacleAtomRainPlan& plan) {
    for (size_t index = 0; index < kMagnusStageCount; ++index) {
      const std::optional<int32_t> interval =
          MagnusRangedParam(context, kMagnusStageIntervalParams[index],
                            kMagnusStageIntervalRange);
      if (!interval) {
        FailStart(context, MagnusParamError(kMagnusStageIntervalParams[index],
                                            kMagnusStageIntervalRange));
        return false;
      }
      const std::optional<int32_t> count = MagnusRangedParam(
          context, kMagnusStageCountParams[index], kMagnusStageCountRange);
      if (!count) {
        FailStart(context, MagnusParamError(kMagnusStageCountParams[index],
                                            kMagnusStageCountRange));
        return false;
      }
      plan.waves[index] =
          ObtacleAtomWave{.interval_ms = *interval, .count = *count};
    }
    return true;
  }

  [[nodiscard]] bool ReadStoneMotion(EncounterContext& context,
                                     ObtacleAtomRainPlan& plan) {
    const std::optional<int32_t> speed = MagnusRangedParam(
        context, kMagnusStoneSpeedParam, kMagnusStoneSpeedRange);
    const std::optional<int32_t> factor = MagnusRangedParam(
        context, kMagnusStoneSpeedFactorParam, kMagnusStoneSpeedFactorRange);
    const std::optional<int32_t> spread = MagnusRangedParam(
        context, kMagnusStoneSpreadParam, kMagnusStoneSpreadRange);
    if (!speed || !factor || !spread) {
      FailStart(context,
                std::format("the event needs {} {} to {}, {} {} to {} and {} "
                            "{} to {}",
                            kMagnusStoneSpeedParam, kMagnusStoneSpeedRange.low,
                            kMagnusStoneSpeedRange.high,
                            kMagnusStoneSpeedFactorParam,
                            kMagnusStoneSpeedFactorRange.low,
                            kMagnusStoneSpeedFactorRange.high,
                            kMagnusStoneSpreadParam,
                            kMagnusStoneSpreadRange.low,
                            kMagnusStoneSpreadRange.high));
      return false;
    }
    plan.speed = *speed;
    plan.speed_factor = *factor;
    plan.spread_ms = *spread;
    return true;
  }

  [[nodiscard]] bool PrepareRain(EncounterContext& context,
                                 const wz::FieldTemplate& room) {
    ObtacleAtomRainPlan plan;
    if (!ReadStoneKinds(context, plan) || !ReadStoneWaves(context, plan) ||
        !ReadStoneMotion(context, plan)) {
      return false;
    }
    std::expected<ObtacleAtomRain, std::string> rain =
        ObtacleAtomRain::Build(plan, room);
    if (!rain) {
      FailStart(context, rain.error());
      return false;
    }
    rain_ = *rain;
    for (size_t index = 0; index < kMagnusStageCount; ++index) {
      stage_waves_[index] = plan.waves[index];
    }
    return true;
  }

  [[nodiscard]] bool PrepareGas(EncounterContext& context,
                                const wz::FieldTemplate& room) {
    const std::optional<int32_t> vents =
        MagnusRangedParam(context, kMagnusGasVentsParam, kMagnusGasVentsRange);
    if (!vents) {
      FailStart(context,
                MagnusParamError(kMagnusGasVentsParam, kMagnusGasVentsRange));
      return false;
    }
    gas_vents_ = static_cast<size_t>(*vents);
    if (gas_vents_ == 0) {
      return true;
    }
    const std::span<const wz::TaggedObject> tagged = room.tagged_objects();
    vents_ = tagged.first(std::min(tagged.size(), kMaxTaggedObjectsPerField));
    if (vents_.size() < gas_vents_) {
      FailStart(context,
                std::format("{} gas vents wanted, the room {} tags {} objects",
                            gas_vents_, room_, vents_.size()));
      return false;
    }
    if (wz::EffectArtInfo::Get().GetDebuffObjArt(constants::kMagnusGasEffect) ==
        nullptr) {
      FailStart(context, std::format("Effect.wz has no DebuffObjEff/{}/ing art",
                                     constants::kMagnusGasEffect));
      return false;
    }
    return ReadGasDisease(context) && ReadGasTiming(context);
  }

  [[nodiscard]] bool ReadGasDisease(EncounterContext& context) {
    const std::optional<int32_t> skill =
        MagnusRangedParam(context, kMagnusGasSkillParam, kMagnusGasSkillRange);
    const std::optional<int32_t> level =
        MagnusRangedParam(context, kMagnusGasLevelParam, kMagnusGasLevelRange);
    const std::optional<int32_t> ignore_resist = MagnusRangedParam(
        context, kMagnusGasIgnoreResistParam, kMagnusGasIgnoreResistRange);
    if (!skill || !level || !ignore_resist ||
        wz::SkillInfo::Get().GetMobSkillLevelData(*skill, *level) == nullptr) {
      FailStart(context,
                std::format("the event's {} and {} params name no MobSkill "
                            "level, or {} is not 0 or 1",
                            kMagnusGasSkillParam, kMagnusGasLevelParam,
                            kMagnusGasIgnoreResistParam));
      return false;
    }
    gas_skill_ = *skill;
    gas_level_ = *level;
    gas_ignore_resist_ = *ignore_resist != 0;
    return true;
  }

  [[nodiscard]] bool ReadGasTiming(EncounterContext& context) {
    const std::optional<int32_t> seconds = MagnusRangedParam(
        context, kMagnusGasSecondsParam, kMagnusGasSecondsRange);
    if (!seconds) {
      FailStart(context, MagnusParamError(kMagnusGasSecondsParam,
                                          kMagnusGasSecondsRange));
      return false;
    }
    gas_ms_ = static_cast<int64_t>(*seconds) * 1000;
    for (size_t index = 0; index < kMagnusStageCount; ++index) {
      const std::optional<int32_t> interval =
          MagnusRangedParam(context, kMagnusGasIntervalParams[index],
                            kMagnusGasIntervalRange);
      if (!interval) {
        FailStart(context, MagnusParamError(kMagnusGasIntervalParams[index],
                                            kMagnusGasIntervalRange));
        return false;
      }
      gas_interval_ms_[index] = *interval;
    }
    return true;
  }

  [[nodiscard]] bool PrepareBossX(EncounterContext& context) {
    const ObtacleAtomRainFloor& floor = rain_.floor();
    if (!context.Param(kMagnusBossXParam)) {
      boss_x_ = floor.middle();
      return true;
    }
    const std::optional<int32_t> x =
        MagnusRangedParam(context, kMagnusBossXParam, kMagnusBossXRange);
    if (!x || !floor.Holds(*x)) {
      FailStart(context,
                std::format("the event's {} param is off the floor {} to {}",
                            kMagnusBossXParam, floor.left, floor.right));
      return false;
    }
    boss_x_ = *x;
    return true;
  }

  [[nodiscard]] bool IsBoss(const mob::Mob& mob) const {
    return boss_mob_id_ != 0 ? mob.object_id() == boss_mob_id_
                             : mob.template_id() == boss_template_;
  }

  [[nodiscard]] int32_t StageAt(const int32_t hp_percent) const {
    int32_t stage = kObtacleAtomRainFirstStage;
    for (size_t index = 0; index < kMagnusZoneThresholdCount; ++index) {
      if (hp_percent <= zone_at_[index]) {
        stage = kObtacleAtomRainFirstStage + static_cast<int32_t>(index) + 1;
      }
    }
    return stage;
  }

  [[nodiscard]] size_t stage_index() const {
    return static_cast<size_t>(stage_ - kObtacleAtomRainFirstStage);
  }
  [[nodiscard]] int32_t stage_count() const {
    return stage_waves_[stage_index()].count;
  }
  [[nodiscard]] int64_t stage_interval_ms() const {
    return stage_waves_[stage_index()].interval_ms;
  }
  [[nodiscard]] int64_t gas_interval_ms() const {
    return gas_interval_ms_[stage_index()];
  }
  [[nodiscard]] FieldClock::duration gas_interval() const {
    return MagnusMilliseconds(gas_interval_ms());
  }
  [[nodiscard]] bool gas_enabled() const { return gas_vents_ > 0; }
  [[nodiscard]] std::span<const uint32_t> live_gas_keys() const {
    return std::span(gas_keys_).first(gas_key_count_);
  }

  void RearmWake() {
    ClearWake();
    FieldClock::time_point next = rain_.next_wave();
    if (gas_enabled()) {
      next = std::min(next, gas_on_ ? gas_off_at_ : next_gas_at_);
    }
    WakeAt(next);
  }

  [[nodiscard]] uint32_t NextGasKey() {
    const uint32_t key = next_gas_key_;
    next_gas_key_ = next_gas_key_ == std::numeric_limits<uint32_t>::max()
                        ? 1
                        : next_gas_key_ + 1;
    return key;
  }

  [[nodiscard]] size_t PickVents(util::Rng* rng,
                                 std::span<size_t> picked) const {
    std::array<size_t, kMaxTaggedObjectsPerField> order{};
    const size_t total = vents_.size();
    for (size_t index = 0; index < total; ++index) {
      order[index] = index;
    }
    const size_t wanted = std::min({gas_vents_, total, picked.size()});
    for (size_t index = 0; index < wanted; ++index) {
      if (rng != nullptr) {
        const auto swap_with = static_cast<size_t>(
            rng->NextInt(static_cast<int32_t>(index),
                         static_cast<int32_t>(total) - 1));
        std::swap(order[index], order[swap_with]);
      }
      picked[index] = order[index];
    }
    return wanted;
  }

  void GasOn(EncounterContext& context, const FieldClock::time_point now) {
    std::array<size_t, kMaxDebuffObjs> picked{};
    const size_t count = PickVents(context.rng(), picked);
    std::array<EncounterDebuffObj, kMaxDebuffObjs> entries{};
    for (size_t index = 0; index < count; ++index) {
      const uint32_t key = NextGasKey();
      gas_keys_[index] = key;
      entries[index] = EncounterDebuffObj{
          .key = key,
          .data_type = constants::kUnknownDebuffObjDataType,
          .tag = vents_[picked[index]].tag,
          .effect = constants::kMagnusGasEffect,
          .kind = net::packets::field::DebuffObjKind::kPersistent,
          .duration_ms = static_cast<int32_t>(gas_ms_)};
    }
    ++gas_wave_;
    gas_on_ = true;
    gas_off_at_ = now + MagnusMilliseconds(gas_ms_);
    if (count == 0 ||
        !context.DebuffObjOn(room_, std::span(entries).first(count))) {
      gas_key_count_ = 0;
      util::LogWarn("[Instance {}] magnus: gas wave {} not queued",
                    context.instance_id(), gas_wave_);
      return;
    }
    gas_key_count_ = count;
    util::LogDebug(
        "[Instance {}] magnus: gas wave {} at stage {} from {} vents (first "
        "{}, keys {} to {}) for {} ms",
        context.instance_id(), gas_wave_, stage_, count,
        vents_[picked[0]].tag, gas_keys_[0], gas_keys_[count - 1], gas_ms_);
  }

  void GasOff(EncounterContext& context, const FieldClock::time_point now) {
    context.DebuffObjOff(room_);
    gas_on_ = false;
    gas_key_count_ = 0;
    last_gas_off_ = now;
    next_gas_at_ = now + gas_interval();
    util::LogDebug("[Instance {}] magnus: gas wave {} ended, next in {} ms",
                   context.instance_id(), gas_wave_, gas_interval_ms());
  }

  void ClearHazards(EncounterContext& context) {
    context.ClearObtacleAtoms(room_);
    if (gas_enabled()) {
      context.DebuffObjOff(room_);
    }
    gas_on_ = false;
    gas_key_count_ = 0;
    ClearWake();
  }

  bool ready_ = false;
  int32_t room_ = 0;
  int32_t boss_template_ = 0;
  ObjectId boss_mob_id_ = 0;
  int32_t boss_x_ = 0;
  int32_t stage_ = kObtacleAtomRainFirstStage;
  std::array<int32_t, kMagnusZoneThresholdCount> zone_at_{};
  size_t kind_count_ = 0;
  std::array<ObtacleAtomWave, kMagnusStageCount> stage_waves_{};
  ObtacleAtomRain rain_;
  std::span<const wz::TaggedObject> vents_;
  size_t gas_vents_ = 0;
  int32_t gas_skill_ = 0;
  int32_t gas_level_ = 0;
  bool gas_ignore_resist_ = false;
  int64_t gas_ms_ = 0;
  std::array<int64_t, kMagnusStageCount> gas_interval_ms_{};
  bool gas_on_ = false;
  FieldClock::time_point gas_off_at_ = kMagnusNever;
  FieldClock::time_point next_gas_at_ = kMagnusNever;
  FieldClock::time_point last_gas_off_;
  std::array<uint32_t, kMaxDebuffObjs> gas_keys_{};
  size_t gas_key_count_ = 0;
  uint32_t next_gas_key_ = 1;
  uint32_t gas_wave_ = 0;
};

}

LONEMS_ENCOUNTER(MagnusEncounter, kMagnusHardRoom, kMagnusNormalRoom,
                 kMagnusEasyRoom);

}

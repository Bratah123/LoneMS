#include "game/field/encounter/lotus/lotus.h"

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

#include "game/boss/boss_entry.h"
#include "game/character/timed_record.h"
#include "game/constants/boss/boss_constants.h"
#include "game/constants/boss/boss_entry_constants.h"
#include "game/constants/boss/lotus_constants.h"
#include "game/constants/instance/black_heaven_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/fsm_skill_driver.h"
#include "game/field/encounter/obtacle_atom_rain.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_instance.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kLotusEntryField = 350060400;
constexpr int64_t kLotusMaxId = std::numeric_limits<int32_t>::max();
constexpr int64_t kLotusMaxPoolHp = 1'000'000'000'000'000;
constexpr int64_t kLotusMaxShortMs = 60'000;
constexpr int64_t kLotusMaxLongMs = 600'000;
constexpr int64_t kLotusMaxSkillLevel = 255;
constexpr int64_t kLotusMaxLaserStep = 90;
constexpr int64_t kLotusMaxStunSeconds = 60;
constexpr int64_t kLotusMaxAtomType = 9'999;
constexpr int64_t kLotusMaxAtomSpeed = 10'000;
constexpr int64_t kLotusMaxSpeedFactor = 100;
constexpr int64_t kLotusMaxUltimateFirstSeconds = 3'600;
constexpr int64_t kLotusMaxWipeSeconds = 60;
constexpr int64_t kLotusMaxStrikeGraceMs = 5'000;
constexpr int64_t kLotusMaxBotSeconds = 600;
constexpr std::string_view kLotusEntryPortal = "sp";

constexpr EncounterParamSpec LotusIdParam(const std::string_view key) {
  return RequiredParam(key, 1, kLotusMaxId);
}

constexpr std::array<EncounterParamSpec, constants::kLotusRoomCount>
    kLotusRoomParams{LotusIdParam("room1"), LotusIdParam("room2"),
                     LotusIdParam("room3")};
constexpr std::array<EncounterParamSpec, constants::kLotusRoomCount>
    kLotusBodyParams{LotusIdParam("core"), LotusIdParam("body2"),
                     LotusIdParam("body3")};
constexpr std::array<EncounterParamSpec, constants::kLotusRoomCount>
    kLotusHpParams{RequiredParam("hp1", 0, kLotusMaxPoolHp),
                   RequiredParam("hp2", 0, kLotusMaxPoolHp),
                   RequiredParam("hp3", 0, kLotusMaxPoolHp)};
constexpr EncounterParamSpec kLotusFallenBodyParam = LotusIdParam("fallenBody");

constexpr EncounterParamSpec kLotusNoticeParam =
    RequiredParam("noticeMs", 0, kLotusMaxShortMs);
constexpr EncounterParamSpec kLotusLaserFallbackParam =
    RequiredParam("laserFallbackMs", 1'000, kLotusMaxLongMs);
constexpr EncounterParamSpec kLotusLaserChangeParam =
    RequiredParam("laserChange", 0, constants::kLotusPercent);
constexpr EncounterParamSpec kLotusLaserReverseParam =
    RequiredParam("laserReverse", 0, constants::kLotusPercent);
constexpr EncounterParamSpec kLotusLaserFasterParam =
    RequiredParam("laserFaster", 0, constants::kLotusPercent);
constexpr EncounterParamSpec kLotusLaserHoldParam =
    RequiredParam("laserHoldMs", 0, kLotusMaxShortMs);
constexpr EncounterParamSpec kLotusLaserMaxStepParam =
    RequiredParam("laserMaxStep", 1, kLotusMaxLaserStep);
constexpr EncounterParamSpec kLotusLaserReverseLevelParam =
    RequiredParam("laserReverseLevel", 1, kLotusMaxSkillLevel);
constexpr EncounterParamSpec kLotusLaserStepLowLevelParam =
    RequiredParam("laserStepLowLevel", 1, kLotusMaxSkillLevel);
constexpr EncounterParamSpec kLotusLaserStepHighLevelParam =
    RequiredParam("laserStepHighLevel", 1, kLotusMaxSkillLevel);
constexpr EncounterParamSpec kLotusBotSecondsParam =
    RequiredParam("botSeconds", 1, kLotusMaxBotSeconds);
constexpr EncounterParamSpec kLotusBotLimitParam = RequiredParam(
    "botLimit", 1, static_cast<int64_t>(kMaxSpawnedMobsPerField));
constexpr EncounterParamSpec kLotusBotFirstParam =
    RequiredParam("botFirstMs", 0, kLotusMaxLongMs);

constexpr EncounterParamSpec kLotusDebrisMsParam =
    RequiredParam("debrisMs", 100, kLotusMaxLongMs);
constexpr EncounterParamSpec kLotusDebrisCountParam = RequiredParam(
    "debrisCount", 1, static_cast<int64_t>(kMaxObstacleAtomsPerPacket));
constexpr EncounterParamSpec kLotusDebrisSpeedParam =
    RequiredParam("debrisSpeed", 1, kLotusMaxAtomSpeed);
constexpr EncounterParamSpec kLotusDebrisSpeedFactorParam =
    RequiredParam("debrisSpeedFactor", 1, kLotusMaxSpeedFactor);
constexpr EncounterParamSpec kLotusDebrisSpreadParam =
    RequiredParam("debrisSpread", 0, kLotusMaxShortMs);
constexpr EncounterParamSpec kLotusDebrisStunLevelParam =
    RequiredParam("debrisStunLevel", 1, kLotusMaxSkillLevel);

struct LotusDebrisKeys {
  std::string_view type;
  std::string_view damage;
  std::string_view stun;
  std::string_view from;
};

constexpr std::array<LotusDebrisKeys, constants::kMaxLotusDebrisKinds>
    kLotusDebrisKeys{
        LotusDebrisKeys{.type = "debris1Type",
                        .damage = "debris1Damage",
                        .stun = "debris1Stun",
                        .from = "debris1From"},
        LotusDebrisKeys{.type = "debris2Type",
                        .damage = "debris2Damage",
                        .stun = "debris2Stun",
                        .from = "debris2From"},
        LotusDebrisKeys{.type = "debris3Type",
                        .damage = "debris3Damage",
                        .stun = "debris3Stun",
                        .from = "debris3From"},
        LotusDebrisKeys{.type = "debris4Type",
                        .damage = "debris4Damage",
                        .stun = "debris4Stun",
                        .from = "debris4From"},
        LotusDebrisKeys{.type = "debris5Type",
                        .damage = "debris5Damage",
                        .stun = "debris5Stun",
                        .from = "debris5From"}};

constexpr EncounterParamSpec kLotusBeamCountParam = RequiredParam(
    "beamCount", 1, static_cast<int64_t>(constants::kMaxLotusDelayRects));
constexpr EncounterParamSpec kLotusSlabFallParam =
    RequiredParam("slabFallMs", 0, kLotusMaxShortMs);
constexpr EncounterParamSpec kLotusFloorDelayParam =
    RequiredParam("floorDelayMs", 0, kLotusMaxShortMs);
constexpr EncounterParamSpec kLotusSphereRehitParam =
    RequiredParam("sphereRehitMs", 0, kLotusMaxShortMs);
constexpr EncounterParamSpec kLotusUltimateFirstParam = RequiredParam(
    "ultimateFirstSeconds", 0, kLotusMaxUltimateFirstSeconds);
constexpr EncounterParamSpec kLotusSkillGapParam =
    RequiredParam("skillGapMs", 0, kLotusMaxShortMs);
constexpr EncounterParamSpec kLotusStrikeGraceParam =
    RequiredParam("strikeGraceMs", 0, kLotusMaxStrikeGraceMs);
constexpr EncounterParamSpec kLotusWipeParam =
    RequiredParam("wipeSeconds", 1, kLotusMaxWipeSeconds);
constexpr EncounterParamSpec kLotusWhiteOutParam =
    RequiredParam("whiteOutMs", 0, kLotusMaxShortMs);

[[nodiscard]] FieldClock::duration LotusDieLength(const int32_t template_id) {
  const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(template_id);
  return std::chrono::milliseconds(
      mob != nullptr ? std::max(mob->die1_duration(), 0) : 0);
}

[[nodiscard]] int64_t LotusSignalDetail(const int64_t value) {
  return value / constants::kEncounterSignalDetailUnit;
}

[[nodiscard]] int64_t LotusSignalSender(const int64_t value) {
  return value % constants::kEncounterSignalDetailUnit;
}

}

void LotusEncounter::OnStart(EncounterContext& context) {
  if (!Prepare(context)) {
    return;
  }
  LotusRoom& core_room = rooms_.front();
  const ObtacleAtomRainFloor& floor = core_room.rain.floor();
  if (!context.SpawnMob(core_room.field_id, core_room.body_template,
                        floor.middle(), floor.y, mob::MobAppearType::kNormal,
                        core_room.max_hp)) {
    FailStart(context, std::format("the Core {} was not queued",
                                   core_room.body_template));
    return;
  }
  ready_ = true;
  const FieldClock::time_point now = context.now();
  core_room.spawn_queued = true;
  core_room.spawn_attempts = 1;
  core_room.spawn_retry_at = now + constants::kLotusSpawnRetry;
  notice_at_ = now + pacing_.notice;
  RearmWake(now);
  util::LogInfo(
      "[Instance {}] lotus: rooms {}, {}, {}; bodies {}, {}, {} with {}, {} "
      "and {} HP; {} debris kinds, {} bots of 201/{}",
      context.instance_id(), rooms_[0].field_id, rooms_[1].field_id,
      rooms_[2].field_id, rooms_[0].body_template, rooms_[1].body_template,
      rooms_[2].body_template, rooms_[0].max_hp, rooms_[1].max_hp,
      rooms_[2].max_hp, debris_count_, bot_count_, bot_level_);
}

void LotusEncounter::OnUpdate(EncounterContext& context) {
  if (!ready_ || !running()) {
    return;
  }
  const FieldClock::time_point now = context.now();
  core_commanded_ = false;
  if (wipe_check_pending_) {
    wipe_check_pending_ = false;
    CheckWipe(context);
  }
  if (now >= notice_at_) {
    notice_at_ = kLotusNever;
    const int32_t room = rooms_.front().field_id;
    if (!context.FieldNotice(
            room, EncounterProgressNotice{
                      .text = constants::kLotusCoreStartNotice}) ||
        !context.FieldEffect(
            room, EncounterSound{.path = constants::kLotusCoreStartSound})) {
      util::LogWarn("[Instance {}] lotus: the Core's start notice not queued",
                    context.instance_id());
    }
  }
  StepFlow(context, now);
  if (!running()) {
    return;
  }
  LotusRoom& room = current_room();
  if (room.rain_on) {
    room.rain.Fire(context, room.field_id, now);
  }
  if (step_ == LotusStep::kFighting && room.body_id != 0) {
    if (room_index_ == 0) {
      UpdateCore(context, now);
    } else {
      UpdateBodyFsm(context, now);
    }
  }
  UpdateEffects(context, now);
  RearmWake(now);
}

void LotusEncounter::OnUserEnter(EncounterContext& context,
                                 const uint32_t character_id,
                                 const int32_t field_id) {
  if (!ready_ || !running()) {
    return;
  }
  const std::optional<size_t> room = RoomIndexOf(field_id);
  if (!room) {
    return;
  }
  const FieldClock::time_point now = context.now();
  if (step_ == LotusStep::kAwaitingRoom && *room == room_index_ &&
      !rooms_[*room].spawn_queued) {
    QueueBodySpawn(context, *room);
  }
  SendLiveSpheres(context, character_id, field_id, now);
  RearmWake(now);
}

void LotusEncounter::OnUserLeave(EncounterContext& context,
                                 [[maybe_unused]] const uint32_t character_id,
                                 [[maybe_unused]] const int32_t field_id) {
  if (ready_ && running()) {
    wipe_check_pending_ = true;
    RearmWake(context.now());
  }
}

void LotusEncounter::OnUserDie(EncounterContext& context,
                               [[maybe_unused]] const uint32_t character_id,
                               [[maybe_unused]] const int32_t field_id) {
  if (ready_ && running()) {
    CheckWipe(context);
  }
}

void LotusEncounter::OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                                const int32_t field_id) {
  if (!ready_ || !running()) {
    return;
  }
  const std::optional<size_t> room = RoomIndexOf(field_id);
  if (!room || *room != room_index_ || rooms_[*room].body_id != 0 ||
      mob.template_id() != rooms_[*room].body_template) {
    return;
  }
  BindBody(context, mob, *room);
}

void LotusEncounter::OnMobDie(EncounterContext& context, const mob::Mob& mob,
                              const int32_t field_id,
                              const mob::MobDeathEvent& event) {
  if (!ready_ || !running()) {
    return;
  }
  const std::optional<size_t> room = RoomIndexOf(field_id);
  if (!room || !IsBody(mob, *room)) {
    return;
  }
  util::LogInfo("[Instance {}] lotus: body {} fell to {} in room {}",
                context.instance_id(), mob.template_id(), event.last_hitter,
                field_id);
  OnBodyDied(context, mob, *room);
}

void LotusEncounter::OnMobSkillUsed(EncounterContext& context,
                                    const mob::Mob& mob, const int32_t field_id,
                                    const int32_t skill, const int32_t level) {
  if (!ready_ || !running() || step_ != LotusStep::kFighting) {
    return;
  }
  const std::optional<size_t> room = RoomIndexOf(field_id);
  if (!room || *room != room_index_ || !IsBody(mob, *room)) {
    return;
  }
  if (*room == 0) {
    if (skill == mob::MobSkillIdValue(mob::MobSkillId::kLaserControl)) {
      OnLaserControlCast(context, level, context.now());
      RearmWake(context.now());
    }
    return;
  }
  OnBodySkillUsed(context, mob, *room, skill, level);
  RearmWake(context.now());
}

bool LotusEncounter::OnSignal(EncounterContext& context,
                              [[maybe_unused]] const ObjectId mob_id,
                              const int32_t field_id, const int32_t signal,
                              const int64_t value) {
  if (!ready_ || !running()) {
    return false;
  }
  core_commanded_ = false;
  const std::optional<uint32_t> character_id =
      SignalingUser(context, field_id, LotusSignalSender(value));
  if (!character_id || RoomIndexOf(field_id) != room_index_) {
    util::LogDebug(
        "[Instance {}] lotus: signal {} from field {} names {}, no living "
        "user in the fighting room, ignored",
        context.instance_id(), signal, field_id, value);
    return false;
  }
  const int64_t detail = LotusSignalDetail(value);
  bool taken = true;
  switch (signal) {
    case constants::kLotusSkipSignal:
      SkipBody(context, *character_id);
      break;
    case constants::kLotusLaserSignal:
      if (detail == constants::kLotusLaserReverseDetail) {
        ForceLaserChange(context, LotusLaserChange::kReverse);
      } else if (detail == constants::kLotusLaserFasterDetail) {
        ForceLaserChange(context, LotusLaserChange::kFaster);
      } else if (detail == constants::kLotusLaserSlowerDetail) {
        ForceLaserChange(context, LotusLaserChange::kSlower);
      } else {
        taken = false;
      }
      break;
    case constants::kLotusCastSignal:
      CastBodySkill(
          context, *character_id,
          static_cast<int32_t>(detail / constants::kLotusCastSkillUnit),
          static_cast<int32_t>(detail % constants::kLotusCastSkillUnit));
      break;
    default:
      util::LogDebug("[Instance {}] lotus: unknown signal {}, ignored",
                     context.instance_id(), signal);
      taken = false;
      break;
  }
  RearmWake(context.now());
  return taken;
}

EncounterSkillObjectHitResult LotusEncounter::OnUserHitBySkillObject(
    EncounterContext& context, const EncounterSkillObjectHit& hit) {
  if (!ready_ || !running()) {
    return {};
  }
  return HitBySkillObject(context, hit);
}

void LotusEncounter::OnEnd(EncounterContext& context,
                           const FieldInstanceEndReason reason) {
  if (!ready_) {
    return;
  }
  for (size_t room = 0; room < rooms_.size(); ++room) {
    StopRoom(context, room);
  }
  effect_count_ = 0;
  delay_ = LotusDelayCast{};
  balls_.fill(LotusBall{});
  util::LogInfo("[Instance {}] lotus: the run ended (reason {}) in room {}{}",
                context.instance_id(), std::to_underlying(reason),
                current_room().field_id,
                step_ >= LotusStep::kFinalDeath ? ", after the final kill"
                                                : "");
  if (step_ >= LotusStep::kFinalDeath && running()) {
    FinishCleared(context);
  }
}

bool LotusEncounter::Prepare(EncounterContext& context) {
  return ReadRooms(context) && ReadBodies(context) && ReadPacing(context) &&
         PrepareRains(context) && PrepareCore(context) &&
         PrepareDrivers(context);
}

bool LotusEncounter::ReadRooms(EncounterContext& context) {
  for (size_t index = 0; index < rooms_.size(); ++index) {
    LotusRoom& room = rooms_[index];
    if (!ReadParam(context, kLotusRoomParams[index], room.field_id)) {
      return false;
    }
    const wz::FieldTemplate* field =
        wz::FieldInfo::Get().GetField(room.field_id);
    if (field == nullptr || !IsInstanceField(context, room.field_id)) {
      FailStart(context,
                std::format("room {} is no Map.wz field of the instance",
                            room.field_id));
      return false;
    }
    const wz::Portal* portal = field->GetPortalByName(kLotusEntryPortal);
    if (portal == nullptr || !std::in_range<uint8_t>(portal->sn)) {
      FailStart(context, std::format("room {} has no {} portal", room.field_id,
                                     kLotusEntryPortal));
      return false;
    }
    room.entry_portal = static_cast<uint8_t>(portal->sn);
    for (size_t earlier = 0; earlier < index; ++earlier) {
      if (rooms_[earlier].field_id == room.field_id) {
        FailStart(context,
                  std::format("room {} is listed twice", room.field_id));
        return false;
      }
    }
  }
  if (rooms_.front().field_id != context.entry_field_id()) {
    FailStart(context,
              std::format("room1 {} is not the entry field {}",
                          rooms_.front().field_id, context.entry_field_id()));
    return false;
  }
  return true;
}

bool LotusEncounter::ReadBodies(EncounterContext& context) {
  const wz::MobInfo& mobs = wz::MobInfo::Get();
  for (size_t index = 0; index < rooms_.size(); ++index) {
    LotusRoom& room = rooms_[index];
    if (!ReadParam(context, kLotusBodyParams[index], room.body_template) ||
        !ReadParam(context, kLotusHpParams[index], room.max_hp)) {
      return false;
    }
    if (mobs.GetMobTemplate(room.body_template) == nullptr) {
      FailStart(context,
                std::format("Mob.wz lacks body {}", room.body_template));
      return false;
    }
  }
  if (!ReadParam(context, kLotusFallenBodyParam, fallen_body_)) {
    return false;
  }
  const wz::MobTemplate* last =
      mobs.GetMobTemplate(rooms_.back().body_template);
  if (!std::ranges::contains(last->revives(), fallen_body_)) {
    FailStart(context, std::format("body {} does not revive into the fallen "
                                   "body {}",
                                   rooms_.back().body_template, fallen_body_));
    return false;
  }
  return true;
}

bool LotusEncounter::ReadPacing(EncounterContext& context) {
  return ReadParam(context, kLotusNoticeParam, pacing_.notice) &&
         ReadLaserPacing(context) && ReadSkillPacing(context);
}

bool LotusEncounter::ReadLaserPacing(EncounterContext& context) {
  int64_t bot_seconds = 0;
  if (!ReadParam(context, kLotusLaserFallbackParam, pacing_.laser_fallback) ||
      !ReadParam(context, kLotusLaserChangeParam, pacing_.laser_change) ||
      !ReadParam(context, kLotusLaserReverseParam, pacing_.laser_reverse) ||
      !ReadParam(context, kLotusLaserFasterParam, pacing_.laser_faster) ||
      !ReadParam(context, kLotusLaserHoldParam, pacing_.laser_hold) ||
      !ReadParam(context, kLotusLaserMaxStepParam, pacing_.laser_max_step) ||
      !ReadParam(context, kLotusLaserReverseLevelParam,
                 pacing_.laser_reverse_level) ||
      !ReadParam(context, kLotusLaserStepLowLevelParam,
                 pacing_.laser_step_low_level) ||
      !ReadParam(context, kLotusLaserStepHighLevelParam,
                 pacing_.laser_step_high_level) ||
      !ReadParam(context, kLotusBotSecondsParam, bot_seconds) ||
      !ReadParam(context, kLotusBotLimitParam, pacing_.bot_limit) ||
      !ReadParam(context, kLotusBotFirstParam, pacing_.bot_first)) {
    return false;
  }
  if (pacing_.laser_reverse + pacing_.laser_faster > constants::kLotusPercent) {
    FailStart(context,
              std::format("laserReverse {} and laserFaster {} pass {} %",
                          pacing_.laser_reverse, pacing_.laser_faster,
                          constants::kLotusPercent));
    return false;
  }
  pacing_.bot_interval = std::chrono::seconds(bot_seconds);
  return true;
}

bool LotusEncounter::ReadSkillPacing(EncounterContext& context) {
  int64_t ultimate_first = 0;
  int64_t wipe = 0;
  if (!ReadParam(context, kLotusBeamCountParam, pacing_.beam_count) ||
      !ReadParam(context, kLotusSlabFallParam, pacing_.slab_fall) ||
      !ReadParam(context, kLotusFloorDelayParam, pacing_.floor_delay) ||
      !ReadParam(context, kLotusSphereRehitParam, pacing_.sphere_rehit) ||
      !ReadParam(context, kLotusUltimateFirstParam, ultimate_first) ||
      !ReadParam(context, kLotusSkillGapParam, pacing_.skill_gap) ||
      !ReadParam(context, kLotusStrikeGraceParam, pacing_.strike_grace) ||
      !ReadParam(context, kLotusWipeParam, wipe) ||
      !ReadParam(context, kLotusWhiteOutParam, pacing_.white_out) ||
      !ReadParam(context, kLotusDebrisStunLevelParam,
                 pacing_.debris_stun_level)) {
    return false;
  }
  pacing_.ultimate_first = std::chrono::seconds(ultimate_first);
  pacing_.wipe = std::chrono::seconds(wipe);
  return true;
}

bool LotusEncounter::ReadDebrisKinds(EncounterContext& context,
                                     ObtacleAtomRainPlan& plan) {
  const size_t capacity =
      std::min(constants::kMaxLotusDebrisKinds, kMaxObtacleAtomRainKinds);
  for (size_t index = 0; index < kLotusDebrisKeys.size(); ++index) {
    const LotusDebrisKeys& keys = kLotusDebrisKeys[index];
    if (!context.Param(keys.type)) {
      break;
    }
    if (index >= capacity) {
      FailStart(context, std::format("{} is set, a rain holds {} kinds",
                                     keys.type, capacity));
      return false;
    }
    int64_t type = 0;
    int64_t damage = 0;
    int64_t stun = 0;
    int64_t from = 0;
    if (!ReadParam(context, RequiredParam(keys.type, 0, kLotusMaxAtomType),
                   type) ||
        !ReadParam(context,
                   RequiredParam(keys.damage, 0, constants::kLotusPercent),
                   damage) ||
        !ReadParam(context, RequiredParam(keys.stun, 0, kLotusMaxStunSeconds),
                   stun) ||
        !ReadParam(context,
                   RequiredParam(keys.from, kObtacleAtomRainFirstStage,
                                 static_cast<int64_t>(rooms_.size())),
                   from)) {
      return false;
    }
    plan.kinds[plan.kind_count++] =
        ObtacleAtomKind{.type = static_cast<uint32_t>(type),
                        .damage_r = static_cast<uint32_t>(damage),
                        .from_stage = static_cast<int32_t>(from)};
    debris_[debris_count_++] =
        LotusDebrisKind{.type = static_cast<uint32_t>(type),
                        .stun_seconds = static_cast<int32_t>(stun)};
  }
  if (plan.kind_count == 0) {
    FailStart(context, "the event sets no debris1Type");
    return false;
  }
  return true;
}

bool LotusEncounter::ReadDebrisMotion(EncounterContext& context,
                                      ObtacleAtomRainPlan& plan) {
  int64_t interval = 0;
  int64_t count = 0;
  if (!ReadParam(context, kLotusDebrisMsParam, interval) ||
      !ReadParam(context, kLotusDebrisCountParam, count) ||
      !ReadParam(context, kLotusDebrisSpeedParam, plan.speed) ||
      !ReadParam(context, kLotusDebrisSpeedFactorParam, plan.speed_factor) ||
      !ReadParam(context, kLotusDebrisSpreadParam, plan.spread_ms)) {
    return false;
  }
  plan.waves.fill(ObtacleAtomWave{.interval_ms = interval,
                                  .count = static_cast<int32_t>(count)});
  return true;
}

bool LotusEncounter::PrepareRains(EncounterContext& context) {
  ObtacleAtomRainPlan plan;
  if (!ReadDebrisKinds(context, plan) || !ReadDebrisMotion(context, plan)) {
    return false;
  }
  for (LotusRoom& room : rooms_) {
    const wz::FieldTemplate* field =
        wz::FieldInfo::Get().GetField(room.field_id);
    std::expected<ObtacleAtomRain, std::string> rain =
        ObtacleAtomRain::Build(plan, *field);
    if (!rain) {
      FailStart(context,
                std::format("room {}: {}", room.field_id, rain.error()));
      return false;
    }
    room.rain = *rain;
  }
  return true;
}

bool LotusEncounter::PrepareDrivers(EncounterContext& context) {
  for (LotusRoom& room : rooms_) {
    const wz::MobTemplate* body =
        wz::MobInfo::Get().GetMobTemplate(room.body_template);
    std::expected<FsmSkillDriver, std::string> driver =
        FsmSkillDriver::Build(*body);
    if (!driver) {
      FailStart(context, driver.error());
      return false;
    }
    room.driver = *driver;
  }
  return true;
}

std::optional<size_t> LotusEncounter::RoomIndexOf(
    const int32_t field_id) const {
  for (size_t index = 0; index < rooms_.size(); ++index) {
    if (rooms_[index].field_id == field_id) {
      return index;
    }
  }
  return std::nullopt;
}

bool LotusEncounter::IsBody(const mob::Mob& mob, const size_t room) const {
  return rooms_[room].body_id != 0 && mob.object_id() == rooms_[room].body_id;
}

void LotusEncounter::QueueBodySpawn(EncounterContext& context,
                                    const size_t room) {
  LotusRoom& target = rooms_[room];
  const ObtacleAtomRainFloor& floor = target.rain.floor();
  ++target.spawn_attempts;
  target.spawn_queued = true;
  target.spawn_retry_at = context.now() + constants::kLotusSpawnRetry;
  if (!context.SpawnMob(target.field_id, target.body_template, floor.middle(),
                        floor.y, mob::MobAppearType::kNormal, target.max_hp)) {
    util::LogWarn("[Instance {}] lotus: body {} in room {} not queued",
                  context.instance_id(), target.body_template,
                  target.field_id);
  }
}

void LotusEncounter::BindBody(EncounterContext& context, const mob::Mob& mob,
                              const size_t room) {
  LotusRoom& target = rooms_[room];
  const FieldClock::time_point now = context.now();
  target.body_id = mob.object_id();
  target.body_spawned_at = now;
  target.spawn_retry_at = kLotusNever;
  target.rain.Start(static_cast<int32_t>(room) + kObtacleAtomRainFirstStage,
                    now);
  target.rain_on = true;
  step_ = LotusStep::kFighting;
  if (room == 0) {
    OnCoreBound(context, now);
  } else {
    if (pacing_.skill_gap.count() > 0) {
      QueueBodyAction(context, room,
                      mob::SetSkillGapAction{.gap = pacing_.skill_gap});
    }
    const std::span<const wz::MobSkillInfo> skills =
        mob.mob_template().skills();
    for (size_t slot = 0; slot < skills.size(); ++slot) {
      if (skills[slot].skill !=
              mob::MobSkillIdValue(mob::MobSkillId::kSequencedAreaStrike) ||
          pacing_.ultimate_first.count() == 0 ||
          !std::in_range<uint8_t>(slot)) {
        continue;
      }
      QueueBodyAction(context, room,
                      mob::DelaySkillSlotAction{
                          .slot = static_cast<uint8_t>(slot),
                          .delay = pacing_.ultimate_first});
    }
  }
  util::LogInfo("[Instance {}] lotus: body {} is object {} in room {}",
                context.instance_id(), target.body_template, target.body_id,
                target.field_id);
}

void LotusEncounter::OnBodyDied(EncounterContext& context,
                                [[maybe_unused]] const mob::Mob& mob,
                                const size_t room) {
  const FieldClock::time_point now = context.now();
  LotusRoom& target = rooms_[room];
  StopRoom(context, room);
  if (room == 0) {
    for (const int32_t bot : std::span(bot_templates_).first(bot_count_)) {
      context.RemoveMobs(target.field_id, bot, mob::MobLeaveType::kDie);
    }
    laser_.pending = LotusLaserChange::kNone;
    laser_.next_roll = kLotusNever;
    laser_.resume_at = kLotusNever;
    laser_.apply_by = kLotusNever;
    context.FieldEffect(target.field_id,
                        EncounterSound{.path = constants::kLotusCoreEndSound});
  } else if (room + 1 < rooms_.size()) {
    context.FieldEffect(
        target.field_id,
        EncounterScreen{.path = constants::kLotusSecondDeathScreen});
  }
  target.body_id = 0;
  if (room + 1 < rooms_.size()) {
    step_ = LotusStep::kPhaseDelay;
    flow_at_ = now + LotusDieLength(target.body_template);
    util::LogInfo("[Instance {}] lotus: room {} cleared, the party moves on "
                  "in {} ms",
                  context.instance_id(), target.field_id,
                  std::chrono::duration_cast<std::chrono::milliseconds>(
                      flow_at_ - now)
                      .count());
  } else {
    step_ = LotusStep::kFinalDeath;
    flow_at_ = now + LotusDieLength(target.body_template);
    LockMembersForWeek(context);
    util::LogInfo("[Instance {}] lotus: the final body fell, the white-out "
                  "follows its death",
                  context.instance_id());
  }
  RearmWake(now);
}

void LotusEncounter::StopRoom(EncounterContext& context, const size_t room) {
  LotusRoom& target = rooms_[room];
  if (target.rain_on) {
    target.rain_on = false;
    context.ClearObtacleAtoms(target.field_id);
  }
  DropRoomEffects(target.field_id);
  if (delay_.field_id == target.field_id) {
    delay_ = LotusDelayCast{};
  }
  for (LotusBall& ball : balls_) {
    if (ball.field_id == target.field_id) {
      ball = LotusBall{};
    }
  }
}

void LotusEncounter::StepFlow(EncounterContext& context,
                              const FieldClock::time_point now) {
  LotusRoom& room = current_room();
  if (room.body_id == 0 && room.spawn_queued && now >= room.spawn_retry_at &&
      (step_ == LotusStep::kFighting || step_ == LotusStep::kAwaitingRoom)) {
    if (room.spawn_attempts >= constants::kMaxLotusSpawnAttempts) {
      util::LogError("[Instance {}] lotus: body {} never spawned in room {} "
                     "after {} attempts, ending the run",
                     context.instance_id(), room.body_template, room.field_id,
                     room.spawn_attempts);
      context.End(EncounterResult::kFailed);
      return;
    }
    QueueBodySpawn(context, room_index_);
  }
  if (now < flow_at_) {
    return;
  }
  flow_at_ = kLotusNever;
  switch (step_) {
    case LotusStep::kPhaseDelay:
      WarpToNextRoom(context);
      return;
    case LotusStep::kFinalDeath:
      StartWhiteOut(context, now);
      return;
    case LotusStep::kWhiteOut:
      FinishCleared(context);
      return;
    case LotusStep::kFighting:
    case LotusStep::kAwaitingRoom:
      return;
  }
}

void LotusEncounter::WarpToNextRoom(EncounterContext& context) {
  const LotusRoom& from = current_room();
  const LotusRoom& next = rooms_[room_index_ + 1];
  if (!context.WarpUsers(0, next.field_id, next.entry_portal, true, false,
                         from.field_id, true)) {
    util::LogWarn("[Instance {}] lotus: the warp from {} to {} not queued, "
                  "retried",
                  context.instance_id(), from.field_id, next.field_id);
    flow_at_ = context.now() + constants::kLotusPollPeriod;
    return;
  }
  ++room_index_;
  step_ = LotusStep::kAwaitingRoom;
  util::LogInfo("[Instance {}] lotus: the party moves from {} to {}",
                context.instance_id(), from.field_id, next.field_id);
}

void LotusEncounter::StartWhiteOut(EncounterContext& context,
                                   const FieldClock::time_point now) {
  const int32_t room = current_room().field_id;
  context.FieldEffect(
      room, EncounterScreen{.path = constants::kLotusFinalDeathScreen});
  context.FieldEffect(room,
                      EncounterSound{.path = constants::kLotusWhiteOutSound});
  step_ = LotusStep::kWhiteOut;
  flow_at_ = now + pacing_.white_out;
}

void LotusEncounter::FinishCleared(EncounterContext& context) {
  const int32_t room = rooms_.back().field_id;
  if (!context.ReviveUsers(room)) {
    util::LogWarn("[Instance {}] lotus: the revive in room {} not queued",
                  context.instance_id(), room);
  }
  const std::array leftovers{
      EncounterLeftover{.field_id = room,
                        .template_id = fallen_body_,
                        .leave = mob::MobLeaveType::kNoAnimation}};
  util::LogInfo("[Instance {}] lotus: cleared", context.instance_id());
  Clear(context, leftovers, {});
}

void LotusEncounter::CheckWipe(EncounterContext& context) {
  if (wiped_ || step_ >= LotusStep::kFinalDeath) {
    return;
  }
  const FieldInstance& instance = context.instance();
  size_t inside = 0;
  for (const user::User* user : instance.users()) {
    const uint32_t character_id = user->character_id();
    if (!instance.IsMember(character_id)) {
      continue;
    }
    const int32_t field_id =
        user->field() != nullptr ? user->field()->field_id() : 0;
    if (!user->dead() || !instance.IsOutOfLivesIn(character_id, field_id)) {
      return;
    }
    ++inside;
  }
  if (inside == 0) {
    return;
  }
  wiped_ = true;
  context.ShortenTimeLimit(pacing_.wipe);
  for (const LotusRoom& room : rooms_) {
    std::array<EncounterUserView, kMaxFieldInstanceMembers> users{};
    if (context.FindUsers(room.field_id, users) > 0) {
      context.FieldEffect(room.field_id,
                          EncounterScreen{.path = constants::kLotusFailScreen});
    }
  }
  util::LogInfo("[Instance {}] lotus: every member inside is dead and out "
                "of lives, the run closes in {} s",
                context.instance_id(), pacing_.wipe.count());
}

void LotusEncounter::LockMembersForWeek(EncounterContext& context) {
  const FieldInstance& instance = context.instance();
  const boss::BossEntryGroup* group = instance.boss_entry();
  if (group == nullptr || !group->weekly_clear_lock) {
    return;
  }
  const std::chrono::system_clock::time_point now =
      std::chrono::system_clock::now();
  size_t locked = 0;
  for (const uint32_t member : instance.members()) {
    user::User* user = instance.FindUser(member);
    if (user == nullptr) {
      continue;
    }
    if (!user->quests().SetTimedRecord(group->clear_lock_record_key,
                                       character::TimedRecordPeriod::kWeek,
                                       constants::kBossClearLockValue, now)) {
      util::LogWarn("[Instance {}] lotus: {} was not locked out of {} at the "
                    "final kill",
                    context.instance_id(), member, group->key);
      continue;
    }
    ++locked;
  }
  util::LogInfo("[Instance {}] lotus: {} members inside at the final kill are "
                "locked out of {} for the week",
                context.instance_id(), locked, group->key);
}

void LotusEncounter::SkipBody(EncounterContext& context,
                              const uint32_t character_id) {
  if (step_ != LotusStep::kFighting) {
    return;
  }
  const LotusRoom& room = current_room();
  const std::optional<mob::MobView> body =
      context.GetMob(room.field_id, room.body_id);
  if (!body || !body->alive) {
    return;
  }
  if (!context.DamageMob(room.field_id, room.body_id, body->hp,
                         character_id)) {
    util::LogWarn("[Instance {}] lotus: the skip of body {} not queued",
                  context.instance_id(), room.body_template);
    return;
  }
  util::LogInfo("[Instance {}] lotus: {} skips body {} in room {}",
                context.instance_id(), character_id, room.body_template,
                room.field_id);
}

void LotusEncounter::RearmWake(const FieldClock::time_point now) {
  if (!ready_ || !running()) {
    return;
  }
  FieldClock::time_point next = std::min({notice_at_, flow_at_,
                                          next_effect_due(),
                                          now + constants::kLotusPollPeriod});
  if (wipe_check_pending_) {
    next = now;
  }
  const LotusRoom& room = current_room();
  if (room.rain_on) {
    next = std::min(next, room.rain.next_wave());
  }
  if (room.spawn_queued && room.body_id == 0) {
    next = std::min(next, room.spawn_retry_at);
  }
  if (room_index_ == 0) {
    next = std::min(next, next_core_due());
  }
  WakeAt(std::max(next, now));
}

void LotusEncounter::QueueBodyAction(EncounterContext& context,
                                     const size_t room,
                                     const mob::MobActionBody& body) const {
  const LotusRoom& target = rooms_[room];
  if (!context.RunMobAction(target.field_id, target.body_id, body)) {
    util::LogWarn("[Instance {}] lotus: an action for body {} not queued",
                  context.instance_id(), target.body_template);
  }
}

LONEMS_ENCOUNTER(LotusEncounter, kLotusEntryField,
                 constants::kStoryLotusEntryField,
                 constants::kStoryLotusEasyEntryField);

}

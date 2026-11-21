#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "net/packets/user/user_packet.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/npc_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kArkariumNormalAltar = 272020200;
constexpr int32_t kArkariumEasyAltar = 272020210;
constexpr std::string_view kArkariumStartPortalName = "sp";
constexpr size_t kArkariumMaxMonkTemplates = 4;
constexpr int64_t kArkariumMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kArkariumMinCoordinate = std::numeric_limits<int16_t>::min();
constexpr int64_t kArkariumMaxCoordinate = std::numeric_limits<int16_t>::max();
constexpr std::string_view kArkariumRhinneSealedValue;
constexpr std::string_view kArkariumRhinneReleasedValue = "1";
constexpr std::chrono::seconds kArkariumPrisonArrivalWindow{10};

constexpr std::string_view kArkariumEntryText =
    "You who cannot tell courage from recklessness... If you do not value "
    "your lives, come at me.";
constexpr std::string_view kArkariumBanishText =
    "How does it feel to face the ugly self within you?";
constexpr std::string_view kArkariumLastWaveText =
    "You dare push me this far... Now I will deal with you properly.";
constexpr std::string_view kArkariumClearText =
    "Arkarium has been defeated. Please leave through the portal on the left "
    "of the altar.";
constexpr std::string_view kArkariumRhinneReleasedText =
    "Rhinne, the Goddess of Time, has been released from the seal.";
constexpr std::string_view kArkariumPrisonLockedText =
    "You must first defeat your twisted self to escape.";
constexpr net::packets::user::ChatLogType kArkariumPrisonLockedChat =
    net::packets::user::ChatLogType::kSystem;

constexpr std::array kArkariumClearedDiseases = {
    mob::MobSkillId::kLapidification, mob::MobSkillId::kDeathMark,
    mob::MobSkillId::kVenomSnake};

struct ArkariumParamSpec {
  std::string_view key;
  int64_t fallback = 0;
  int64_t low = 0;
  int64_t high = 0;
  bool required = false;
};

constexpr ArkariumParamSpec MakeArkariumTemplateParam(
    const std::string_view key) {
  return ArkariumParamSpec{.key = key,
                           .fallback = 0,
                           .low = 1,
                           .high = kArkariumMaxTemplateId,
                           .required = true};
}

constexpr ArkariumParamSpec MakeArkariumCoordinateParam(
    const std::string_view key, const int64_t fallback) {
  return ArkariumParamSpec{.key = key,
                           .fallback = fallback,
                           .low = kArkariumMinCoordinate,
                           .high = kArkariumMaxCoordinate};
}

constexpr ArkariumParamSpec MakeArkariumWeatherParam(const std::string_view key,
                                                     const int64_t fallback) {
  return ArkariumParamSpec{.key = key,
                           .fallback = fallback,
                           .low = 1,
                           .high = kArkariumMaxTemplateId};
}

constexpr ArkariumParamSpec kArkariumStandInParam =
    MakeArkariumTemplateParam("standIn");
constexpr ArkariumParamSpec kArkariumBossParam =
    MakeArkariumTemplateParam("boss");
constexpr ArkariumParamSpec kArkariumClearDummyParam =
    MakeArkariumTemplateParam("clearDummy");
constexpr ArkariumParamSpec kArkariumCloneParam =
    MakeArkariumTemplateParam("clone");
constexpr ArkariumParamSpec kArkariumSummonNpcParam =
    MakeArkariumTemplateParam("summonNpc");
constexpr ArkariumParamSpec kArkariumRhinneParam =
    MakeArkariumTemplateParam("rhinne");
constexpr ArkariumParamSpec kArkariumAltarParam =
    MakeArkariumTemplateParam("altar");
constexpr ArkariumParamSpec kArkariumBackInTimeParam =
    MakeArkariumTemplateParam("backInTime");
constexpr ArkariumParamSpec kArkariumPrisonBaseParam =
    MakeArkariumTemplateParam("prisonBase");
constexpr ArkariumParamSpec kArkariumPrisonCountParam{
    .key = "prisonCount",
    .fallback = 0,
    .low = 1,
    .high = static_cast<int64_t>(constants::kMaxArkariumPrisonCopies),
    .required = true};
constexpr ArkariumParamSpec kArkariumNpcXParam =
    MakeArkariumCoordinateParam("npcX", 320);
constexpr ArkariumParamSpec kArkariumNpcYParam =
    MakeArkariumCoordinateParam("npcY", -181);
constexpr ArkariumParamSpec kArkariumCloneXParam =
    MakeArkariumCoordinateParam("cloneX", 34);
constexpr ArkariumParamSpec kArkariumCloneYParam =
    MakeArkariumCoordinateParam("cloneY", 95);
constexpr ArkariumParamSpec kArkariumEntryWeatherParam =
    MakeArkariumWeatherParam("entryWeather", 5120056);
constexpr ArkariumParamSpec kArkariumBanishWeatherParam =
    MakeArkariumWeatherParam("banishWeather", 5120057);
constexpr ArkariumParamSpec kArkariumLastWaveWeatherParam =
    MakeArkariumWeatherParam("lastWaveWeather", 5120057);
constexpr ArkariumParamSpec kArkariumClearWeatherParam =
    MakeArkariumWeatherParam("clearWeather", 5120026);

struct ArkariumPrisonCopy {
  uint32_t owner = 0;
  ObjectId clone = 0;
  FieldClock::time_point routed_at;
  bool arrived = false;
};

struct ArkariumUserSpot {
  uint32_t character_id = 0;
  int32_t field_id = 0;
};

[[nodiscard]] bool IsArkariumPlayerDamage(const mob::MobDamageSource source) {
  switch (source) {
    case mob::MobDamageSource::kAttack:
    case mob::MobDamageSource::kSummonAttack:
    case mob::MobDamageSource::kFamiliarAttack:
    case mob::MobDamageSource::kInstantKill:
    case mob::MobDamageSource::kBurn:
      return true;
    case mob::MobDamageSource::kBehavior:
    case mob::MobDamageSource::kEncounter:
    case mob::MobDamageSource::kLinkHp:
    case mob::MobDamageSource::kExpired:
    case mob::MobDamageSource::kMob:
      return false;
  }
  return false;
}

[[nodiscard]] bool IsArkariumSummonSkill(const int32_t skill) {
  return skill == mob::MobSkillIdValue(mob::MobSkillId::kSummon) ||
         skill == mob::MobSkillIdValue(mob::MobSkillId::kSummon2);
}

[[nodiscard]] bool ArkariumRevivesInto(const wz::MobTemplate& mob,
                                       const int32_t revive_template_id) {
  return std::ranges::contains(mob.revives(), revive_template_id);
}

class ArkariumEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    if (!context.SpawnNpc(altar_, summon_npc_, npc_x_, npc_y_)) {
      FailStart(context,
                std::format("the summon NPC {} was not queued", summon_npc_));
      return;
    }
    context.NpcEnable(altar_, rhinne_, false);
    context.SetQuestRecord(altar_, 0, constants::kArkariumRhinneQuestRecord,
                           kArkariumRhinneSealedValue);
    context.BlowWeather(altar_, entry_weather_, kArkariumEntryText);
    ready_ = true;
    util::LogInfo(
        "[Instance {}] arkarium: altar {}, prisons {} to {}, back in time {}, "
        "stand-in {} wakes boss {} (clear dummy {}), clone {}, summon NPC {} "
        "at ({}, {}), {} monk templates",
        context.instance_id(), altar_, prison_base_,
        prison_base_ + static_cast<int32_t>(prison_count_) - 1, back_in_time_,
        stand_in_, boss_template_, clear_dummy_, clone_, summon_npc_, npc_x_,
        npc_y_, monk_count_);
  }

  void OnUserEnter(EncounterContext& context, const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_ || !running()) {
      return;
    }
    TrackUser(character_id, field_id);
    if (const std::optional<size_t> index = PrisonIndex(field_id)) {
      MarkArrived(*index, character_id);
    } else {
      ReleasePrisonLeftBy(context, character_id);
    }
    if (field_id == altar_) {
      context.SetQuestRecord(altar_, character_id,
                             constants::kArkariumRhinneQuestRecord,
                             kArkariumRhinneSealedValue);
    }
  }

  void OnUserLeave([[maybe_unused]] EncounterContext& context,
                   const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_) {
      return;
    }
    ForgetUser(character_id, field_id);
  }

  void OnUserDie([[maybe_unused]] EncounterContext& context,
                 const uint32_t character_id, const int32_t field_id) override {
    if (!ready_) {
      return;
    }
    TrackUser(character_id, field_id);
  }

  void OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (!ready_ || !running()) {
      return;
    }
    switch (signal) {
      case constants::kArkariumSummonSignal:
        OnSummonSignal(context, field_id, value);
        return;
      case constants::kArkariumPrisonEnterSignal:
        OnPrisonEnterSignal(context, field_id, value);
        return;
      case constants::kArkariumPrisonExitSignal:
        OnPrisonExitSignal(context, field_id, value);
        return;
      default:
        util::LogDebug("[Instance {}] arkarium: unknown signal {}, ignored",
                       context.instance_id(), signal);
        return;
    }
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running()) {
      return;
    }
    if (field_id == altar_ && mob.template_id() == boss_template_ &&
        boss_mob_id_ == 0) {
      boss_mob_id_ = mob.object_id();
      util::LogInfo("[Instance {}] arkarium: boss {} is object {} in altar {}",
                    context.instance_id(), boss_template_, boss_mob_id_,
                    altar_);
      return;
    }
    const std::optional<size_t> index = PrisonIndex(field_id);
    if (!index || mob.template_id() != clone_) {
      return;
    }
    prisons_[*index].clone = mob.object_id();
    util::LogInfo(
        "[Instance {}] arkarium: clone {} of {} is object {} with {} HP in "
        "prison {}",
        context.instance_id(), clone_, prisons_[*index].owner, mob.object_id(),
        mob.max_hp(), field_id);
  }

  int64_t AdjustMobDamage([[maybe_unused]] EncounterContext& context,
                          const mob::Mob& mob, const int32_t field_id,
                          const uint32_t attacker, const int64_t amount,
                          const mob::MobDamageSource source) override {
    if (!ready_) {
      return amount;
    }
    if (mob.template_id() == clear_dummy_) {
      return 0;
    }
    const std::optional<size_t> index = PrisonIndex(field_id);
    if (index && mob.template_id() == clone_ &&
        IsArkariumPlayerDamage(source) && attacker != prisons_[*index].owner) {
      return 0;
    }
    return amount;
  }

  void OnMobDamaged([[maybe_unused]] EncounterContext& context,
                    const mob::Mob& mob, const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (!ready_ || !running() || field_id != altar_ || !IsBoss(mob) ||
        event.attacker == 0 || !IsArkariumPlayerDamage(event.source)) {
      return;
    }
    TrackUser(event.attacker, field_id);
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running()) {
      return;
    }
    if (const std::optional<size_t> index = PrisonIndex(field_id);
        index && mob.object_id() == prisons_[*index].clone) {
      prisons_[*index].clone = 0;
      util::LogInfo(
          "[Instance {}] arkarium: {} defeated the clone in prison "
          "{}",
          context.instance_id(), event.last_hitter, field_id);
      return;
    }
    if (field_id != altar_ || !IsBoss(mob)) {
      return;
    }
    ClearAltar(context, event);
  }

  bool AllowRevive([[maybe_unused]] EncounterContext& context,
                   const mob::Mob& dead,
                   [[maybe_unused]] const int32_t field_id,
                   const int32_t revive_template_id) override {
    if (running()) {
      return true;
    }
    return ready_ && IsBoss(dead) && revive_template_id == clear_dummy_;
  }

  EncounterBanRoute RouteMobBan(EncounterContext& context,
                                [[maybe_unused]] const mob::Mob& caster,
                                const EncounterBanRequest& request) override {
    if (!ready_) {
      return EncounterBanRoute{};
    }
    constexpr EncounterBanRoute kRefused{.decision =
                                             EncounterBanDecision::kRefuse};
    const uint32_t character_id = request.character_id;
    if (!running() || request.lapidified || PrisonIndex(request.field_id) ||
        !context.IsLivingUserIn(request.field_id, character_id)) {
      util::LogDebug(
          "[Instance {}] arkarium: ban {}/{} of {} in field {} refused",
          context.instance_id(), request.skill, request.level, character_id,
          request.field_id);
      return kRefused;
    }
    ReleasePrisonOf(context, character_id);
    const std::optional<size_t> free = FindFreePrison(context);
    if (!free) {
      util::LogWarn(
          "[Instance {}] arkarium: all {} prison copies are taken, {} stays",
          context.instance_id(), prison_count_, character_id);
      return kRefused;
    }
    prisons_[*free] = ArkariumPrisonCopy{.owner = character_id,
                                         .clone = 0,
                                         .routed_at = context.now(),
                                         .arrived = false};
    const int32_t prison = PrisonField(*free);
    util::LogInfo("[Instance {}] arkarium: {} is banished to prison {}",
                  context.instance_id(), character_id, prison);
    return EncounterBanRoute{.decision = EncounterBanDecision::kRoute,
                             .field_id = prison,
                             .portal = prison_portals_[*free]};
  }

  void OnMobSkillUsed(EncounterContext& context, const mob::Mob& caster,
                      const int32_t field_id, const int32_t skill,
                      const int32_t level) override {
    if (!ready_ || !running() || field_id != altar_ || !IsBoss(caster) ||
        skill != mob::MobSkillIdValue(mob::MobSkillId::kDamage) || level < 1 ||
        std::cmp_greater(level, constants::kArkariumMarbleNames.size())) {
      return;
    }
    const std::string_view marble =
        constants::kArkariumMarbleNames[static_cast<size_t>(level) - 1];
    context.SetReactorState(altar_, marble,
                            constants::kArkariumBrokenReactorState);
    util::LogInfo("[Instance {}] arkarium: wave {}/{} breaks {}",
                  context.instance_id(), skill, level, marble);
    if (std::cmp_equal(level, constants::kArkariumMarbleNames.size())) {
      context.BlowWeather(altar_, last_wave_weather_, kArkariumLastWaveText);
    }
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    if (ready_) {
      util::LogInfo("[Instance {}] arkarium: the run ended",
                    context.instance_id());
    }
  }

 private:
  [[nodiscard]] bool IsBoss(const mob::Mob& mob) const {
    return boss_mob_id_ != 0 ? mob.object_id() == boss_mob_id_
                             : mob.template_id() == boss_template_;
  }

  [[nodiscard]] int32_t PrisonField(const size_t index) const {
    return prison_base_ + static_cast<int32_t>(index);
  }

  [[nodiscard]] std::optional<size_t> PrisonIndex(
      const int32_t field_id) const {
    const int64_t offset = int64_t{field_id} - prison_base_;
    if (offset < 0 || std::cmp_greater_equal(offset, prison_count_)) {
      return std::nullopt;
    }
    return static_cast<size_t>(offset);
  }

  [[nodiscard]] std::optional<size_t> FindPrisonOf(
      const uint32_t character_id) const {
    const std::span<const ArkariumPrisonCopy> copies =
        std::span(prisons_).first(prison_count_);
    const auto found =
        std::ranges::find(copies, character_id, &ArkariumPrisonCopy::owner);
    if (found == copies.end()) {
      return std::nullopt;
    }
    return static_cast<size_t>(found - copies.begin());
  }

  [[nodiscard]] bool IsPrisonAbandoned(const EncounterContext& context,
                                       const size_t index) const {
    const ArkariumPrisonCopy& copy = prisons_[index];
    if (context.GetUserPosition(PrisonField(index), copy.owner)) {
      return false;
    }
    return copy.arrived ||
           context.now() - copy.routed_at > kArkariumPrisonArrivalWindow;
  }

  [[nodiscard]] std::optional<size_t> FindFreePrison(
      EncounterContext& context) {
    for (size_t index = 0; index < prison_count_; ++index) {
      if (prisons_[index].owner == 0) {
        return index;
      }
    }
    for (size_t index = 0; index < prison_count_; ++index) {
      if (IsPrisonAbandoned(context, index)) {
        ReleasePrison(context, index);
        return index;
      }
    }
    return std::nullopt;
  }

  void MarkArrived(const size_t index, const uint32_t character_id) {
    if (prisons_[index].owner == character_id) {
      prisons_[index].arrived = true;
    }
  }

  void ReleasePrisonOf(EncounterContext& context, const uint32_t character_id) {
    if (const std::optional<size_t> index =
            character_id != 0 ? FindPrisonOf(character_id) : std::nullopt) {
      ReleasePrison(context, *index);
    }
  }

  void ReleasePrisonLeftBy(EncounterContext& context,
                           const uint32_t character_id) {
    const std::optional<size_t> index =
        character_id != 0 ? FindPrisonOf(character_id) : std::nullopt;
    if (index && prisons_[*index].arrived &&
        !context.GetUserPosition(PrisonField(*index), character_id)) {
      ReleasePrison(context, *index);
    }
  }

  void ReleasePrison(EncounterContext& context, const size_t index) {
    const int32_t prison = PrisonField(index);
    RemoveClone(context, index);
    util::LogInfo("[Instance {}] arkarium: prison {} of {} is free",
                  context.instance_id(), prison, prisons_[index].owner);
    prisons_[index] = ArkariumPrisonCopy{};
  }

  void RemoveClone(EncounterContext& context, const size_t index) {
    const int32_t prison = PrisonField(index);
    prisons_[index].clone = 0;
    if (context.CountMobs(prison, clone_) == 0) {
      return;
    }
    if (!context.RemoveMobs(prison, clone_, mob::MobLeaveType::kRemove)) {
      util::LogWarn(
          "[Instance {}] arkarium: clone removal in prison {} not "
          "queued",
          context.instance_id(), prison);
    }
  }

  void TrackUser(const uint32_t character_id, const int32_t field_id) {
    if (character_id == 0) {
      return;
    }
    auto found = std::ranges::find(users_, character_id,
                                   &ArkariumUserSpot::character_id);
    if (found == users_.end()) {
      found = std::ranges::find(users_, uint32_t{0},
                                &ArkariumUserSpot::character_id);
    }
    if (found != users_.end()) {
      *found =
          ArkariumUserSpot{.character_id = character_id, .field_id = field_id};
    }
  }

  void ForgetUser(const uint32_t character_id, const int32_t field_id) {
    for (ArkariumUserSpot& spot : users_) {
      if (spot.character_id == character_id && spot.field_id == field_id) {
        spot = ArkariumUserSpot{};
      }
    }
  }

  void OnSummonSignal(EncounterContext& context, const int32_t field_id,
                      const int64_t value) {
    const std::optional<uint32_t> character_id =
        field_id == altar_ ? SignalingUser(context, altar_, value)
                           : std::nullopt;
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] arkarium: summon from field {} names {}, who is no "
          "living user in the altar, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    if (!context.IsPartyLeaderIn(altar_, *character_id)) {
      util::LogDebug(
          "[Instance {}] arkarium: {} asked for the summon without leading "
          "a party, ignored",
          context.instance_id(), *character_id);
      return;
    }
    const std::array summoned_templates = {stand_in_, boss_template_};
    if (summoned_ || boss_mob_id_ != 0 ||
        context.CountMobs(altar_, summoned_templates) != 0) {
      util::LogDebug(
          "[Instance {}] arkarium: {} asked for the summon again, ignored",
          context.instance_id(), *character_id);
      return;
    }
    TrackUser(*character_id, altar_);
    if (!context.NpcEnable(altar_, summon_npc_, false)) {
      util::LogWarn("[Instance {}] arkarium: summon NPC {} vanish not queued",
                    context.instance_id(), summon_npc_);
    }
    if (!context.SpawnMob(altar_, stand_in_, npc_x_, npc_y_,
                          mob::MobAppearType::kRegen)) {
      util::LogWarn("[Instance {}] arkarium: stand-in {} not queued",
                    context.instance_id(), stand_in_);
      return;
    }
    summoned_ = true;
    util::LogInfo(
        "[Instance {}] arkarium: {} summoned stand-in {} at ({}, {}) in "
        "altar {}",
        context.instance_id(), *character_id, stand_in_, npc_x_, npc_y_,
        altar_);
  }

  void OnPrisonEnterSignal(EncounterContext& context, const int32_t field_id,
                           const int64_t value) {
    const std::optional<size_t> index = PrisonIndex(field_id);
    const std::optional<uint32_t> character_id =
        index ? SignalingUser(context, field_id, value) : std::nullopt;
    if (!character_id || prisons_[*index].owner != *character_id) {
      util::LogDebug(
          "[Instance {}] arkarium: prison entry from field {} names {}, who "
          "owns no copy there, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    MarkArrived(*index, *character_id);
    if (context.CountMobs(field_id, clone_) != 0) {
      return;
    }
    const std::optional<int64_t> user_max_hp =
        context.GetUserMaxHp(field_id, *character_id);
    if (!user_max_hp) {
      return;
    }
    const int64_t clone_hp = CopyCharacterHp(*clone_template_, *user_max_hp);
    if (!context.SpawnMob(field_id, clone_, clone_x_, clone_floors_[*index],
                          mob::MobAppearType::kRegen, clone_hp)) {
      util::LogWarn(
          "[Instance {}] arkarium: clone of {} in prison {} not "
          "queued",
          context.instance_id(), *character_id, field_id);
      return;
    }
    context.BlowWeather(field_id, banish_weather_, kArkariumBanishText);
    util::LogInfo(
        "[Instance {}] arkarium: {} meets a clone with {} HP ({} max HP) in "
        "prison {}",
        context.instance_id(), *character_id, clone_hp, *user_max_hp, field_id);
  }

  void OnPrisonExitSignal(EncounterContext& context, const int32_t field_id,
                          const int64_t value) {
    const std::optional<size_t> index = PrisonIndex(field_id);
    const std::optional<uint32_t> character_id =
        index ? SignalingUser(context, field_id, value) : std::nullopt;
    if (!character_id || prisons_[*index].owner != *character_id) {
      util::LogDebug(
          "[Instance {}] arkarium: prison exit from field {} names {}, who "
          "owns no copy there, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    if (context.CountMobs(field_id, clone_) != 0) {
      context.FieldNotice(
          field_id, EncounterTextNotice{.text = kArkariumPrisonLockedText,
                                        .type = kArkariumPrisonLockedChat});
      return;
    }
    if (!context.WarpUsers(*character_id, altar_, altar_portal_, true, true)) {
      util::LogWarn(
          "[Instance {}] arkarium: exit of {} from prison {} not "
          "queued",
          context.instance_id(), *character_id, field_id);
      return;
    }
    util::LogInfo("[Instance {}] arkarium: {} leaves prison {} for the altar",
                  context.instance_id(), *character_id, field_id);
  }

  void ClearAltar(EncounterContext& context, const mob::MobDeathEvent& event) {
    std::array<EncounterLeftover, kArkariumMaxMonkTemplates> leftovers{};
    for (size_t index = 0; index < monk_count_; ++index) {
      leftovers[index] =
          EncounterLeftover{.field_id = altar_,
                            .template_id = monk_templates_[index],
                            .leave = mob::MobLeaveType::kRemove};
    }
    Clear(context, std::span(leftovers).first(monk_count_), {});
    for (size_t index = 0; index < prison_count_; ++index) {
      RemoveClone(context, index);
    }
    context.SetReactorState(altar_, constants::kArkariumSealReactorName,
                            constants::kArkariumBrokenReactorState);
    context.SetQuestRecord(altar_, 0, constants::kArkariumRhinneQuestRecord,
                           kArkariumRhinneReleasedValue);
    context.NpcEnable(altar_, rhinne_, true);
    context.BlowWeather(altar_, clear_weather_, kArkariumClearText);
    context.FieldNotice(
        altar_, EncounterTextNotice{.text = kArkariumRhinneReleasedText});
    for (const ArkariumUserSpot& spot : users_) {
      if (spot.character_id != 0 && spot.field_id != altar_) {
        context.SetQuestRecord(spot.field_id, spot.character_id,
                               constants::kArkariumRhinneQuestRecord,
                               kArkariumRhinneReleasedValue);
      }
    }
    CancelClearedDiseasesIn(context, altar_);
    CancelClearedDiseasesIn(context, back_in_time_);
    for (size_t index = 0; index < prison_count_; ++index) {
      if (PrisonMayHoldUsers(context, index)) {
        CancelClearedDiseasesIn(context, PrisonField(index));
      }
    }
    util::LogInfo(
        "[Instance {}] arkarium: boss {} fell to {} in altar {}, cleared",
        context.instance_id(), boss_template_, event.last_hitter, altar_);
  }

  [[nodiscard]] bool PrisonMayHoldUsers(const EncounterContext& context,
                                        const size_t index) const {
    return prisons_[index].owner != 0 ||
           context.CountLivingUsers(PrisonField(index)) != 0;
  }

  static void CancelClearedDiseasesIn(EncounterContext& context,
                                      const int32_t field_id) {
    constexpr uint32_t kEveryUserInField = 0;
    for (const mob::MobSkillId disease : kArkariumClearedDiseases) {
      context.CancelUserDisease(field_id, kEveryUserInField,
                                mob::MobSkillIdValue(disease));
    }
  }

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    return ReadParams(context) && PrepareMobs(context) &&
           PrepareNpcs(context) && PrepareAltar(context) &&
           PreparePrisons(context) && PrepareWeather(context);
  }

  [[nodiscard]] bool ReadParam(EncounterContext& context,
                               const ArkariumParamSpec& spec, int64_t& out) {
    const std::optional<int64_t> value = context.Param(spec.key);
    if (!value && spec.required) {
      FailStart(context, std::format("the event lacks the {} param", spec.key));
      return false;
    }
    const int64_t read = value.value_or(spec.fallback);
    if (read < spec.low || read > spec.high) {
      FailStart(context,
                std::format("the event's {} param is {}, it must be {} to {}",
                            spec.key, read, spec.low, spec.high));
      return false;
    }
    out = read;
    return true;
  }

  [[nodiscard]] bool ReadInt32Param(EncounterContext& context,
                                    const ArkariumParamSpec& spec,
                                    int32_t& out) {
    int64_t read = 0;
    if (!ReadParam(context, spec, read)) {
      return false;
    }
    out = static_cast<int32_t>(read);
    return true;
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    int64_t prison_count = 0;
    if (!ReadInt32Param(context, kArkariumStandInParam, stand_in_) ||
        !ReadInt32Param(context, kArkariumBossParam, boss_template_) ||
        !ReadInt32Param(context, kArkariumClearDummyParam, clear_dummy_) ||
        !ReadInt32Param(context, kArkariumCloneParam, clone_) ||
        !ReadInt32Param(context, kArkariumSummonNpcParam, summon_npc_) ||
        !ReadInt32Param(context, kArkariumRhinneParam, rhinne_) ||
        !ReadInt32Param(context, kArkariumAltarParam, altar_) ||
        !ReadInt32Param(context, kArkariumBackInTimeParam, back_in_time_) ||
        !ReadInt32Param(context, kArkariumPrisonBaseParam, prison_base_) ||
        !ReadParam(context, kArkariumPrisonCountParam, prison_count) ||
        !ReadInt32Param(context, kArkariumNpcXParam, npc_x_) ||
        !ReadInt32Param(context, kArkariumNpcYParam, npc_y_) ||
        !ReadInt32Param(context, kArkariumCloneXParam, clone_x_) ||
        !ReadInt32Param(context, kArkariumCloneYParam, clone_y_) ||
        !ReadInt32Param(context, kArkariumEntryWeatherParam, entry_weather_) ||
        !ReadInt32Param(context, kArkariumBanishWeatherParam,
                        banish_weather_) ||
        !ReadInt32Param(context, kArkariumLastWaveWeatherParam,
                        last_wave_weather_) ||
        !ReadInt32Param(context, kArkariumClearWeatherParam, clear_weather_)) {
      return false;
    }
    prison_count_ = static_cast<size_t>(prison_count);
    return true;
  }

  [[nodiscard]] const wz::MobTemplate* RequireMob(EncounterContext& context,
                                                  const std::string_view role,
                                                  const int32_t template_id) {
    const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(template_id);
    if (mob == nullptr) {
      FailStart(context, std::format("the {} {} is no Mob.wz template", role,
                                     template_id));
    }
    return mob;
  }

  [[nodiscard]] bool PrepareMobs(EncounterContext& context) {
    const wz::MobTemplate* stand_in =
        RequireMob(context, kArkariumStandInParam.key, stand_in_);
    const wz::MobTemplate* boss =
        stand_in != nullptr
            ? RequireMob(context, kArkariumBossParam.key, boss_template_)
            : nullptr;
    const wz::MobTemplate* dummy =
        boss != nullptr
            ? RequireMob(context, kArkariumClearDummyParam.key, clear_dummy_)
            : nullptr;
    clone_template_ = dummy != nullptr
                          ? RequireMob(context, kArkariumCloneParam.key, clone_)
                          : nullptr;
    if (clone_template_ == nullptr) {
      return false;
    }
    if (!ArkariumRevivesInto(*stand_in, boss_template_)) {
      FailStart(context, std::format("the stand-in {} does not revive into "
                                     "the boss {}",
                                     stand_in_, boss_template_));
      return false;
    }
    if (!ArkariumRevivesInto(*boss, clear_dummy_)) {
      FailStart(context, std::format("the boss {} does not revive into the "
                                     "clear dummy {}",
                                     boss_template_, clear_dummy_));
      return false;
    }
    if (!clone_template_->has_copy_character()) {
      FailStart(context,
                std::format("the clone {} has no copyCharacter", clone_));
      return false;
    }
    return PrepareMonks(context, *boss);
  }

  [[nodiscard]] bool PrepareMonks(EncounterContext& context,
                                  const wz::MobTemplate& boss) {
    for (const wz::MobSkillInfo& skill : boss.skills()) {
      if (!IsArkariumSummonSkill(skill.skill)) {
        continue;
      }
      const wz::MobSkillLevelData* level =
          wz::SkillInfo::Get().GetMobSkillLevelData(skill.skill, skill.level);
      if (level == nullptr) {
        continue;
      }
      for (const int32_t summon : level->summons) {
        if (std::ranges::contains(std::span(monk_templates_).first(monk_count_),
                                  summon)) {
          continue;
        }
        if (monk_count_ == kArkariumMaxMonkTemplates) {
          FailStart(context,
                    std::format("the boss {} summons over {} templates",
                                boss_template_, kArkariumMaxMonkTemplates));
          return false;
        }
        monk_templates_[monk_count_++] = summon;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareNpcs(EncounterContext& context) {
    const wz::NpcInfo& npcs = wz::NpcInfo::Get();
    for (const auto& [role, npc] :
         {std::pair{kArkariumSummonNpcParam.key, summon_npc_},
          std::pair{kArkariumRhinneParam.key, rhinne_}}) {
      if (npcs.GetNpcTemplate(npc) == nullptr) {
        FailStart(context,
                  std::format("the {} {} is no Npc.wz template", role, npc));
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareAltar(EncounterContext& context) {
    const wz::FieldTemplate* altar = wz::FieldInfo::Get().GetField(altar_);
    if (altar_ != context.entry_field_id() || altar == nullptr) {
      FailStart(context, std::format("the altar {} is not the entry field {}",
                                     altar_, context.entry_field_id()));
      return false;
    }
    if (altar->return_map() != back_in_time_ ||
        !IsInstanceField(context, back_in_time_)) {
      FailStart(context, std::format("the altar's returnMap {} is not the "
                                     "listed back in time room {}",
                                     altar->return_map(), back_in_time_));
      return false;
    }
    const wz::Portal* portal = altar->GetPortalByName(kArkariumStartPortalName);
    if (portal == nullptr || !std::in_range<uint8_t>(portal->sn)) {
      FailStart(context, std::format("the altar {} has no {} portal", altar_,
                                     kArkariumStartPortalName));
      return false;
    }
    altar_portal_ = static_cast<uint8_t>(portal->sn);
    const std::optional<FootholdPoint> floor =
        GetFootholdUnderneath(*altar, npc_x_, npc_y_);
    if (!floor) {
      FailStart(context, std::format("the altar {} has no floor under ({}, {})",
                                     altar_, npc_x_, npc_y_));
      return false;
    }
    npc_y_ = floor->y;
    return PrepareReactors(context);
  }

  [[nodiscard]] bool PrepareReactors(EncounterContext& context) {
    for (const std::string_view name : constants::kArkariumMarbleNames) {
      if (FindFieldReactor(altar_, name) == nullptr) {
        FailStart(context, std::format("the altar {} places no reactor {}",
                                       altar_, name));
        return false;
      }
    }
    if (FindFieldReactor(altar_, constants::kArkariumSealReactorName) ==
        nullptr) {
      FailStart(context,
                std::format("the altar {} places no reactor {}", altar_,
                            constants::kArkariumSealReactorName));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PreparePrisons(EncounterContext& context) {
    for (size_t index = 0; index < prison_count_; ++index) {
      const int32_t prison_id = PrisonField(index);
      const wz::FieldTemplate* prison =
          wz::FieldInfo::Get().GetField(prison_id);
      if (prison == nullptr || prison_id == altar_ ||
          prison_id == back_in_time_ || !IsInstanceField(context, prison_id)) {
        FailStart(context, std::format("the prison copy {} is not a listed "
                                       "instance field",
                                       prison_id));
        return false;
      }
      const wz::Portal* portal =
          prison->GetPortalByName(kArkariumStartPortalName);
      if (portal == nullptr || !std::in_range<uint8_t>(portal->sn)) {
        FailStart(context, std::format("the prison copy {} has no {} portal",
                                       prison_id, kArkariumStartPortalName));
        return false;
      }
      prison_portals_[index] = static_cast<uint8_t>(portal->sn);
      const std::optional<FootholdPoint> floor =
          GetFootholdUnderneath(*prison, clone_x_, clone_y_);
      if (!floor) {
        FailStart(context,
                  std::format("the prison copy {} has no floor under ({}, {})",
                              prison_id, clone_x_, clone_y_));
        return false;
      }
      clone_floors_[index] = floor->y;
    }
    return true;
  }

  [[nodiscard]] bool PrepareWeather(EncounterContext& context) {
    for (const auto& [role, item] :
         {std::pair{kArkariumEntryWeatherParam.key, entry_weather_},
          std::pair{kArkariumBanishWeatherParam.key, banish_weather_},
          std::pair{kArkariumLastWaveWeatherParam.key, last_wave_weather_},
          std::pair{kArkariumClearWeatherParam.key, clear_weather_}}) {
      if (!IsBlowWeatherItem(item)) {
        FailStart(context,
                  std::format("the {} {} is no 512 weather item with a path",
                              role, item));
        return false;
      }
    }
    return true;
  }

  bool ready_ = false;
  bool summoned_ = false;
  int32_t stand_in_ = 0;
  int32_t boss_template_ = 0;
  int32_t clear_dummy_ = 0;
  int32_t clone_ = 0;
  const wz::MobTemplate* clone_template_ = nullptr;
  int32_t summon_npc_ = 0;
  int32_t rhinne_ = 0;
  int32_t altar_ = 0;
  uint8_t altar_portal_ = 0;
  int32_t back_in_time_ = 0;
  int32_t prison_base_ = 0;
  size_t prison_count_ = 0;
  int32_t npc_x_ = 0;
  int32_t npc_y_ = 0;
  int32_t clone_x_ = 0;
  int32_t clone_y_ = 0;
  int32_t entry_weather_ = 0;
  int32_t banish_weather_ = 0;
  int32_t last_wave_weather_ = 0;
  int32_t clear_weather_ = 0;
  std::array<int32_t, kArkariumMaxMonkTemplates> monk_templates_{};
  size_t monk_count_ = 0;
  ObjectId boss_mob_id_ = 0;
  std::array<ArkariumPrisonCopy, constants::kMaxArkariumPrisonCopies>
      prisons_{};
  std::array<uint8_t, constants::kMaxArkariumPrisonCopies> prison_portals_{};
  std::array<int32_t, constants::kMaxArkariumPrisonCopies> clone_floors_{};
  std::array<ArkariumUserSpot, kMaxFieldInstanceMembers> users_{};
};

}  // namespace

LONEMS_ENCOUNTER(ArkariumEncounter, kArkariumNormalAltar, kArkariumEasyAltar);

}  // namespace lonems::game::field

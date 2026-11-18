#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/boss_stage_plan.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/hp_sink.h"
#include "game/field/encounter/staged_hp_sink.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kPinkBeanNormalFightRoom = 270050100;
constexpr int32_t kPinkBeanChaosFightRoom = 270051100;
constexpr size_t kPinkBeanFightRoomIndex = 0;
constexpr size_t kPinkBeanBanRoomIndex = 1;
constexpr std::string_view kPinkBeanFightRoomPortalName = "sp";
constexpr std::string_view kPinkBeanSpawnerParam = "spawner";
constexpr std::string_view kPinkBeanKirstonParam = "kirston";
constexpr std::string_view kPinkBeanKirstonXParam = "kirstonX";
constexpr std::string_view kPinkBeanKirstonYParam = "kirstonY";
constexpr std::array<std::string_view, kMaxBossStages> kPinkBeanBridgeParams{
    "bridge1", "bridge2", "bridge3", "bridge4",
    "bridge5", "bridge6", "bridge7", "bridge8"};
constexpr size_t kPinkBeanMaxDummyMobsPerTemplate = 8;

enum class PinkBeanPhase : uint8_t {
  kWaitingSummon,
  kStages,
  kFinalBoss,
};

[[nodiscard]] std::optional<int32_t> PinkBeanInt32Param(
    const EncounterContext& context, const std::string_view key) {
  const std::optional<int64_t> value = context.Param(key);
  if (!value || !std::in_range<int32_t>(*value)) {
    return std::nullopt;
  }
  return static_cast<int32_t>(*value);
}

[[nodiscard]] bool IsPinkBeanPlayerDamage(const mob::MobDamageSource source) {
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

class PinkBeanEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    if (!context.SpawnNpc(room_, kirston_, kirston_x_, kirston_y_)) {
      FailStart(context, std::format("Kirston {} was not queued", kirston_));
      return;
    }
    ready_ = true;
    fight_phase_ = PinkBeanPhase::kWaitingSummon;
    util::LogInfo(
        "[Instance {}] pink_bean: {} mode in {} (ban room {}), spawner {}, {} "
        "stages, final boss {} with {} lives, anchor ({}, {}), Kirston {} "
        "waits",
        context.instance_id(),
        room_ == kPinkBeanChaosFightRoom ? "chaos" : "normal", room_, ban_room_,
        plan_.spawner(), plan_.stage_count(), plan_.FinalBoss(),
        plan_.final_lives().size(), anchor_x_, anchor_y_, kirston_);
  }

  void OnUpdate(EncounterContext& context) override {
    if (const std::optional<uint32_t> attacker = sink_.TakePendingSync()) {
      SyncBar(context, *attacker);
    }
  }

  void OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (!ready_ || !running()) {
      return;
    }
    switch (signal) {
      case constants::kPinkBeanSummonSignal:
        OnSummonSignal(context, field_id, value);
        return;
      case constants::kPinkBeanBackSignal:
        OnBackSignal(context, field_id, value);
        return;
      default:
        util::LogDebug("[Instance {}] pink_bean: unknown signal {}, ignored",
                       context.instance_id(), signal);
        return;
    }
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (ready_ && sink_.OnSpawn(mob, field_id) == HpSinkMember::kStage) {
      SyncBar(context, sink_.last_attacker());
    }
  }

  int64_t AdjustMobDamage([[maybe_unused]] EncounterContext& context,
                          const mob::Mob& mob, const int32_t field_id,
                          [[maybe_unused]] const uint32_t attacker,
                          const int64_t amount,
                          const mob::MobDamageSource source) override {
    if (!ready_ || field_id != room_) {
      return amount;
    }
    const int32_t template_id = mob.template_id();
    if (IsPinkBeanPlayerDamage(source) &&
        (plan_.IsCore(template_id) || plan_.IsDummy(template_id) ||
         plan_.IsBar(template_id))) {
      return 0;
    }
    return sink_.AdjustSinkDamage(mob, field_id, amount, source);
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (ready_ && sink_.OnDamaged(context, mob, field_id, event)) {
      SyncBar(context, event.attacker);
    }
  }

  void OnMobHealed(EncounterContext& context, const mob::Mob& mob,
                   const int32_t field_id, const int64_t healed) override {
    if (ready_ && sink_.OnHealed(mob, field_id, healed)) {
      SyncBar(context, 0);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || field_id != room_) {
      return;
    }
    if (sink_.OnDie(context, mob, field_id, event) == HpSinkMember::kPart) {
      SyncBar(context, event.last_hitter);
    }
    const int32_t template_id = mob.template_id();
    if (template_id == plan_.spawner()) {
      ReconcileDummies(context, plan_.spawner_dummies());
      util::LogInfo("[Instance {}] pink_bean: spawner {} died, {} rises",
                    context.instance_id(), template_id, plan_.stage_spawner());
    }
    if (const std::optional<size_t> stage = plan_.StageOfBar(template_id)) {
      OnBarDie(context, *stage);
    }
    if (const std::optional<size_t> list = plan_.ListOpenedBy(template_id)) {
      OpenList(context, template_id, *list);
    }
    if (template_id == plan_.FinalBoss()) {
      FinishCleared(context, event.last_hitter);
    }
  }

  bool AllowRevive(EncounterContext& context, const mob::Mob& dead,
                   const int32_t field_id,
                   const int32_t revive_template_id) override {
    if (!running()) {
      return false;
    }
    if (!ready_ || field_id != room_ || !plan_.IsDummy(revive_template_id) ||
        context.CountMobs(room_, revive_template_id) == 0) {
      return true;
    }
    util::LogDebug(
        "[Instance {}] pink_bean: dummy {} from {} already stands, not doubled",
        context.instance_id(), revive_template_id, dead.template_id());
    return false;
  }

  void OnReactorChanged(EncounterContext& context, const int32_t field_id,
                        const std::string_view name, const int32_t old_state,
                        const int32_t new_state) override {
    util::LogInfo(
        "[Instance {}] pink_bean: reactor '{}' in field {} went from state {} "
        "to {}",
        context.instance_id(), name, field_id, old_state, new_state);
  }

 private:
  [[nodiscard]] bool Prepare(EncounterContext& context) {
    room_ = context.entry_field_id();
    if (room_ != kPinkBeanNormalFightRoom && room_ != kPinkBeanChaosFightRoom) {
      FailStart(context,
                std::format("the entry field {} is no Pink Bean fight room",
                            room_));
      return false;
    }
    const std::span<const int32_t> rooms = context.field_ids();
    if (rooms.size() <= kPinkBeanFightRoomIndex ||
        rooms[kPinkBeanFightRoomIndex] != room_) {
      FailStart(context,
                std::format("the first field is not the fight room {}", room_));
      return false;
    }
    ban_room_ =
        rooms.size() > kPinkBeanBanRoomIndex ? rooms[kPinkBeanBanRoomIndex] : 0;
    return ReadParams(context) && BuildPlan(context) && FindAnchor(context) &&
           FindFightRoomPortal(context);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    const std::optional<int32_t> spawner =
        PinkBeanInt32Param(context, kPinkBeanSpawnerParam);
    const std::optional<int32_t> kirston =
        PinkBeanInt32Param(context, kPinkBeanKirstonParam);
    const std::optional<int32_t> kirston_x =
        PinkBeanInt32Param(context, kPinkBeanKirstonXParam);
    const std::optional<int32_t> kirston_y =
        PinkBeanInt32Param(context, kPinkBeanKirstonYParam);
    if (!spawner || *spawner <= 0 || !kirston || *kirston <= 0 || !kirston_x ||
        !kirston_y) {
      FailStart(context,
                std::format("the event lacks valid {}, {}, {} or {} params",
                            kPinkBeanSpawnerParam, kPinkBeanKirstonParam,
                            kPinkBeanKirstonXParam, kPinkBeanKirstonYParam));
      return false;
    }
    spawner_ = *spawner;
    kirston_ = *kirston;
    kirston_x_ = *kirston_x;
    kirston_y_ = *kirston_y;
    if (room_ != kPinkBeanChaosFightRoom) {
      return true;
    }
    for (const std::string_view key : kPinkBeanBridgeParams) {
      const std::optional<int32_t> bridge = PinkBeanInt32Param(context, key);
      if (!bridge) {
        break;
      }
      if (*bridge <= 0) {
        FailStart(context,
                  std::format("the event's {} param is {}", key, *bridge));
        return false;
      }
      bridges_[bridge_count_++] = *bridge;
    }
    return true;
  }

  [[nodiscard]] bool BuildPlan(EncounterContext& context) {
    std::expected<BossStagePlan, std::string> plan = BossStagePlan::Build(
        spawner_, std::span(bridges_).first(bridge_count_));
    if (!plan) {
      FailStart(context, plan.error());
      return false;
    }
    plan_ = *plan;
    const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(room_);
    if (field == nullptr) {
      FailStart(context, std::format("Map.wz lacks the fight room {}", room_));
      return false;
    }
    for (const wz::FieldLife& life : field->lives()) {
      const wz::MobTemplate* mob =
          life.type == wz::LifeType::kMob
              ? wz::MobInfo::Get().GetMobTemplate(life.id)
              : nullptr;
      if (mob != nullptr && mob->boss() == 0 && !plan_.AddDummy(life.id)) {
        FailStart(context, std::format("the room's life dummies pass {}",
                                       kMaxBossDummies));
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool FindAnchor(EncounterContext& context) {
    const wz::FieldLife* anchor = FindLifePoint(room_, plan_.spawner_dummies());
    if (anchor == nullptr) {
      FailStart(context,
                std::format("the room {} places none of the spawner's dummies",
                            room_));
      return false;
    }
    anchor_x_ = anchor->x;
    anchor_y_ = anchor->y;
    return true;
  }

  [[nodiscard]] bool FindFightRoomPortal(EncounterContext& context) {
    const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(room_);
    const wz::Portal* portal =
        field != nullptr ? field->GetPortalByName(kPinkBeanFightRoomPortalName)
                         : nullptr;
    if (portal == nullptr || !std::in_range<uint8_t>(portal->sn)) {
      FailStart(context, std::format("the room {} has no {} portal", room_,
                                     kPinkBeanFightRoomPortalName));
      return false;
    }
    fight_room_portal_ = static_cast<uint8_t>(portal->sn);
    return true;
  }

  void OnSummonSignal(EncounterContext& context, const int32_t field_id,
                      const int64_t value) {
    if (fight_phase_ != PinkBeanPhase::kWaitingSummon) {
      return;
    }
    const std::optional<uint32_t> character_id =
        field_id == room_ ? SignalingUser(context, room_, value)
                          : std::nullopt;
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] pink_bean: summon from field {} names {}, who is no "
          "living user in the fight room, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    if (!context.SpawnMob(room_, plan_.spawner(), anchor_x_, anchor_y_,
                          mob::MobAppearType::kNormal)) {
      util::LogWarn("[Instance {}] pink_bean: spawner {} not queued",
                    context.instance_id(), plan_.spawner());
      return;
    }
    context.RemoveNpc(room_, kirston_);
    fight_phase_ = PinkBeanPhase::kStages;
    util::LogInfo("[Instance {}] pink_bean: {} summoned, spawner {} in {}",
                  context.instance_id(), *character_id, plan_.spawner(),
                  room_);
  }

  void OnBackSignal(EncounterContext& context, const int32_t field_id,
                    const int64_t value) const {
    const std::optional<uint32_t> character_id =
        ban_room_ != 0 && field_id == ban_room_
            ? SignalingUser(context, ban_room_, value)
            : std::nullopt;
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] pink_bean: back from field {} names {}, who is no "
          "living user in the ban room {}, ignored",
          context.instance_id(), field_id, value, ban_room_);
      return;
    }
    if (!context.WarpUsers(*character_id, room_, fight_room_portal_, true)) {
      util::LogWarn("[Instance {}] pink_bean: back warp of {} not queued",
                    context.instance_id(), *character_id);
      return;
    }
    util::LogInfo("[Instance {}] pink_bean: {} returns from {} to {}",
                  context.instance_id(), *character_id, ban_room_, room_);
  }

  void OnBarDie(EncounterContext& context, const size_t stage) const {
    const BossStage& bar = plan_.stage(stage);
    util::LogInfo("[Instance {}] pink_bean: stage {} bar {} fell",
                  context.instance_id(), stage + 1, bar.bar);
    if (stage + 1 == plan_.stage_count()) {
      context.RemoveMobs(room_, plan_.core(), mob::MobLeaveType::kDie);
    }
    if (bar.advance != BossStageAdvance::kBridge) {
      return;
    }
    if (!context.SpawnMob(room_, bar.bridge, anchor_x_, anchor_y_,
                          mob::MobAppearType::kNormal)) {
      util::LogError(
          "[Instance {}] pink_bean: bridge {} after stage {} not queued, the "
          "fight cannot go on",
          context.instance_id(), bar.bridge, stage + 1);
    }
  }

  void OpenList(EncounterContext& context, const int32_t opener,
                const size_t list) {
    if (opener != plan_.stage_spawner()) {
      ReconcileDummies(context, plan_.ListDummies(list));
    }
    if (list == plan_.stage_count()) {
      fight_phase_ = PinkBeanPhase::kFinalBoss;
      util::LogInfo(
          "[Instance {}] pink_bean: {} died, final boss {} rises with {} lives",
          context.instance_id(), opener, plan_.final_lives().front(),
          plan_.final_lives().size());
      return;
    }
    if (!sink_.BeginStage(plan_, list, room_)) {
      util::LogError("[Instance {}] pink_bean: stage {} sink not built",
                     context.instance_id(), list + 1);
      return;
    }
    util::LogInfo(
        "[Instance {}] pink_bean: {} died, stage {} of {}: bar {}, {} statue "
        "lives",
        context.instance_id(), opener, list + 1, plan_.stage_count(),
        plan_.stage(list).bar, plan_.StageLives(list).size());
  }

  void ReconcileDummies(EncounterContext& context,
                        const std::span<const int32_t> kept) const {
    for (const int32_t dummy : plan_.dummies()) {
      if (std::ranges::contains(kept, dummy)) {
        continue;
      }
      std::array<ObjectId, kPinkBeanMaxDummyMobsPerTemplate> standing{};
      const size_t count = context.FindMobs(room_, dummy, standing);
      for (const ObjectId mob_id : std::span(standing).first(count)) {
        context.RemoveMob(room_, mob_id, mob::MobLeaveType::kDie);
      }
    }
  }

  void FinishCleared(EncounterContext& context, const uint32_t last_hitter) {
    if (!running()) {
      return;
    }
    util::LogInfo("[Instance {}] pink_bean: final boss {} fell to {}, cleared",
                  context.instance_id(), plan_.FinalBoss(), last_hitter);
    context.FieldNotice(
        room_, EncounterTextNotice{.text = constants::kPinkBeanClearText});
    const std::array leftovers{EncounterLeftover{
        .field_id = room_, .template_id = 0, .leave = mob::MobLeaveType::kDie}};
    const std::array clocks{room_};
    Clear(context, leftovers, clocks);
  }

  void SyncBar(EncounterContext& context, const uint32_t attacker) {
    if (!running()) {
      return;
    }
    if (!sink_.Sync(context, attacker)) {
      WakeAt(context.now());
    }
  }

  bool ready_ = false;
  PinkBeanPhase fight_phase_ = PinkBeanPhase::kWaitingSummon;
  int32_t room_ = 0;
  int32_t ban_room_ = 0;
  uint8_t fight_room_portal_ = 0;
  int32_t spawner_ = 0;
  std::array<int32_t, kMaxBossStages> bridges_{};
  size_t bridge_count_ = 0;
  int32_t kirston_ = 0;
  int32_t kirston_x_ = 0;
  int32_t kirston_y_ = 0;
  int32_t anchor_x_ = 0;
  int32_t anchor_y_ = 0;
  BossStagePlan plan_;
  StagedHpSink sink_;
};

}

LONEMS_ENCOUNTER(PinkBeanEncounter, kPinkBeanNormalFightRoom,
                 kPinkBeanChaosFightRoom);

}

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/hp_sink.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_stat_flag.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kBalrogNormalTomb = 105100300;
constexpr int32_t kBalrogEasyTomb = 105100400;

constexpr int64_t kBalrogMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kBalrogMinCoordinate = std::numeric_limits<int16_t>::min();
constexpr int64_t kBalrogMaxCoordinate = std::numeric_limits<int16_t>::max();
constexpr int64_t kBalrogMaxSealSeconds =
    std::chrono::seconds{std::chrono::hours{1}}.count();
constexpr int64_t kBalrogMaxFormSeconds =
    std::chrono::seconds{std::chrono::minutes{10}}.count();
constexpr int64_t kBalrogMaxLootSeconds =
    std::chrono::seconds{std::chrono::minutes{1}}.count();
constexpr int64_t kBalrogMaxSealMinDamage = std::numeric_limits<int32_t>::max();
constexpr int32_t kBalrogSecondsPerMinute = 60;
constexpr int32_t kBalrogMsPerSecond = 1000;

constexpr size_t kBalrogAltarCount = 3;
constexpr size_t kBalrogMinionCount = 3;
constexpr size_t kBalrogLeftoverCount = 9;

constexpr int32_t kBalrogBodyShell = 0;
constexpr int32_t kBalrogSealRunningState = 0;
constexpr int32_t kBalrogSealHeldState = 1;
constexpr int32_t kBalrogSealSpentState = 2;
constexpr int32_t kBalrogAltarDormantState = 0;
constexpr int32_t kBalrogAltarLitState = 1;
constexpr int32_t kBalrogAltarBrokenState = 4;
constexpr int32_t kBalrogAltarFadedState = 5;

constexpr size_t kBalrogInvincibleExtra = 0;
constexpr size_t kBalrogDisableExtra = 1;
constexpr int32_t kBalrogSinkVulnerable = 0;
constexpr int32_t kBalrogSinkShown = 0;
constexpr int32_t kBalrogSinkHidden = 1;

constexpr std::chrono::milliseconds kBalrogSinkBindWait{2000};
constexpr std::chrono::milliseconds kBalrogSinkSpawnRetry{500};
constexpr std::chrono::seconds kBalrogFormRetry{5};
constexpr std::chrono::seconds kBalrogFormAltarAnswerWait{60};

constexpr std::string_view kBalrogMainReactorName = "mainReactor";
constexpr std::array<std::string_view, kBalrogAltarCount> kBalrogAltarNames{
    "totem1", "totem2", "totem3"};
constexpr std::string_view kBalrogClearScreen = "balog/clear/stone";
constexpr std::string_view kBalrogSealHeldText =
    "Mu Young: The seal is holding! Now strike Balrog down!";
constexpr std::string_view kBalrogSealFailedText =
    "Mu Young: You could not hold Balrog's attention... the seal has failed. "
    "Leave this place at once!";
constexpr std::string_view kBalrogLootText =
    "Mu Young: Balrog has fallen! Gather what he left behind before the clock "
    "runs out, then I will take you to where he vanished.";

constexpr std::string_view kBalrogSealWarningText =
    "Mu Young: That was a close call!! I can't believe you tried to fight "
    "Balrog when you are so weak...";

struct BalrogSealLine {
  int32_t minutes = 0;
  std::string_view text;
};

constexpr std::array<BalrogSealLine, 2> kBalrogSealLines{{
    {.minutes = 10,
     .text = "Mu Young: Draw Balrog's attention and continue hitting him for 10 "
             "minutes while I seal him up."},
    {.minutes = 5,
     .text = "Mu Young: Draw Balrog's attention and continue hitting him for 5 "
             "minutes while I seal him up."},
}};

constexpr EncounterParamSpec MakeBalrogIdParam(const std::string_view key) {
  return RequiredParam(key, 1, kBalrogMaxTemplateId);
}

constexpr EncounterParamSpec MakeBalrogCoordinateParam(
    const std::string_view key) {
  return RequiredParam(key, kBalrogMinCoordinate, kBalrogMaxCoordinate);
}

constexpr EncounterParamSpec kBalrogBodyParam = MakeBalrogIdParam("body");
constexpr EncounterParamSpec kBalrogArmAParam = MakeBalrogIdParam("armA");
constexpr EncounterParamSpec kBalrogArmBParam = MakeBalrogIdParam("armB");
constexpr EncounterParamSpec kBalrogSinkParam = MakeBalrogIdParam("sink");
constexpr EncounterParamSpec kBalrogSpawnerParam = MakeBalrogIdParam("spawner");
constexpr EncounterParamSpec kBalrogChestParam = MakeBalrogIdParam("chest");
constexpr EncounterParamSpec kBalrogBonusFieldParam =
    MakeBalrogIdParam("bonusField");
constexpr EncounterParamSpec kBalrogAnchorXParam =
    MakeBalrogCoordinateParam("anchorX");
constexpr EncounterParamSpec kBalrogAnchorYParam =
    MakeBalrogCoordinateParam("anchorY");
constexpr EncounterParamSpec kBalrogSealSecondsParam =
    RequiredParam("sealSeconds", 1, kBalrogMaxSealSeconds);
constexpr EncounterParamSpec kBalrogFormSecondsParam =
    RequiredParam("formSeconds", 1, kBalrogMaxFormSeconds);
constexpr EncounterParamSpec kBalrogLootSecondsParam =
    RequiredParam("lootSeconds", 1, kBalrogMaxLootSeconds);
constexpr EncounterParamSpec kBalrogSealMinDamageParam =
    RequiredParam("sealMinDamage", 0, kBalrogMaxSealMinDamage);
constexpr std::array<EncounterParamSpec, kBalrogMinionCount>
    kBalrogMinionParams{MakeBalrogIdParam("minion1"),
                        MakeBalrogIdParam("minion2"),
                        MakeBalrogIdParam("minion3")};
constexpr std::array<EncounterParamSpec, kBalrogAltarCount> kBalrogAltarParams{
    MakeBalrogIdParam("totem1"), MakeBalrogIdParam("totem2"),
    MakeBalrogIdParam("totem3")};

enum class BalrogPhase : uint8_t {
  kSealing,
  kSealFailed,
  kFighting,
  kForm,
  kCleared,
};

[[nodiscard]] std::string_view BalrogPhaseName(const BalrogPhase phase) {
  switch (phase) {
    case BalrogPhase::kSealing:
      return "sealing";
    case BalrogPhase::kSealFailed:
      return "seal failed";
    case BalrogPhase::kFighting:
      return "fighting";
    case BalrogPhase::kForm:
      return "special form";
    case BalrogPhase::kCleared:
      return "cleared";
  }
  return "unknown";
}

struct BalrogLitAltar {
  size_t index = 0;
  ObjectId object_id = 0;
};

struct BalrogFormHeal {
  ObjectId mob_id = 0;
  int64_t amount = 0;
};

[[nodiscard]] mob::SetMobStatsAction BalrogSinkStats(const ObjectId sink,
                                                     const int32_t disable) {
  mob::SetMobStatsAction action{.target = sink};
  action.entries[0] =
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kBalogDisable,
                                 .value = 0,
                                 .reason = 0,
                                 .expire = mob::kIndefiniteMobStatExpiry,
                                 .extra = {}};
  action.entries[0].extra[kBalrogInvincibleExtra] = kBalrogSinkVulnerable;
  action.entries[0].extra[kBalrogDisableExtra] = disable;
  action.count = 1;
  return action;
}

[[nodiscard]] const wz::ReactorState* FindBalrogReactorState(
    const wz::ReactorTemplate& reactor, const int32_t state) {
  const std::span<const wz::ReactorState> states = reactor.states();
  const auto found = std::ranges::find(states, state, &wz::ReactorState::state);
  return found != states.end() ? &*found : nullptr;
}

class BalrogEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context) || !SpawnParts(context)) {
      return;
    }
    ready_ = true;
    context.Clock(entry_, seal_seconds_);
    ShowSealLine(context);
    util::LogInfo(
        "[Instance {}] balrog: tomb {}, bonus {}, body {}, arms {} / {} "
        "(shells {} / {}), spawner {}, sink {} at ({}, {}), seal {} s needing "
        "{} damage, form every {} s",
        context.instance_id(), entry_, bonus_field_, body_, arm_a_, arm_b_,
        shell_a_, shell_b_, spawner_, sink_template_, anchor_x_, anchor_y_,
        seal_seconds_, seal_min_damage_, form_period_.count());
  }

  [[nodiscard]] bool KeepsReactorHooksAfterClear() const override {
    return true;
  }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running()) {
      return;
    }
    ApplyFormHeals(context);
    if (const std::optional<uint32_t> attacker = sink_.TakePendingSync()) {
      SyncSink(context, *attacker);
    }
    const FieldClock::time_point now = context.now();
    if (sink_requested_ && sink_mob_id_ == 0 && now >= sink_bind_by_) {
      RetrySinkSpawn(context);
    }
    if (phase_ == BalrogPhase::kFighting && now >= next_form_at_) {
      StartForm(context);
    } else if (phase_ == BalrogPhase::kForm && now >= form_deadline_) {
      EndForm(context, false, "the altar never answered");
    }
    ScheduleWake();
  }

  void OnUserEnter(EncounterContext& context,
                   [[maybe_unused]] const uint32_t character_id,
                   const int32_t field_id) override {
    if (ready_ && running() && phase_ == BalrogPhase::kSealing &&
        field_id == entry_) {
      ShowSealLine(context);
    }
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() ||
        sink_.OnSpawn(mob, field_id) != HpSinkMember::kStage) {
      return;
    }
    BindSink(context, mob);
  }

  int64_t AdjustMobDamage(EncounterContext& context, const mob::Mob& mob,
                          const int32_t field_id, const uint32_t attacker,
                          const int64_t amount,
                          const mob::MobDamageSource source) override {
    if (!ready_ || field_id != entry_) {
      return amount;
    }
    const int32_t template_id = mob.template_id();
    const bool from_encounter = source == mob::MobDamageSource::kEncounter;
    if ((template_id == shell_a_ || template_id == shell_b_) &&
        !from_encounter) {
      return 0;
    }
    if (IsBalrogPart(template_id)) {
      if (phase_ == BalrogPhase::kForm) {
        if (!from_encounter) {
          QueueFormHeal(context, mob, amount);
        }
        return 0;
      }
      if (phase_ == BalrogPhase::kSealing && !from_encounter) {
        NoteSealDamage(attacker, amount);
        return 0;
      }
    }
    return sink_.AdjustSinkDamage(mob, field_id, amount, source);
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (ready_ && sink_.OnDamaged(context, mob, field_id, event)) {
      SyncSink(context, event.attacker);
    }
  }

  void OnMobHealed(EncounterContext& context, const mob::Mob& mob,
                   const int32_t field_id, const int64_t healed) override {
    if (ready_ && sink_.OnHealed(mob, field_id, healed)) {
      SyncSink(context, 0);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running()) {
      return;
    }
    switch (sink_.OnDie(context, mob, field_id, event)) {
      case HpSinkMember::kPart:
        OnPartLost(context, mob, event.last_hitter);
        return;
      case HpSinkMember::kLastStage:
        FinishCleared(context, event.last_hitter);
        return;
      case HpSinkMember::kNone:
      case HpSinkMember::kStage:
        return;
    }
  }

  bool AllowRevive(EncounterContext& context, const mob::Mob& dead,
                   const int32_t field_id,
                   const int32_t revive_template_id) override {
    if (!running()) {
      return false;
    }
    if (!ready_) {
      return true;
    }
    return sink_.AllowShellRevive(context, dead, field_id, revive_template_id);
  }

  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override {
    if (!ready_) {
      return;
    }
    if (phase_ == BalrogPhase::kCleared) {
      if (event.field_id == bonus_field_ && event.template_id == chest_ &&
          event.destroyed) {
        DropChestReward(context, event);
      }
      return;
    }
    if (!running() || event.field_id != entry_) {
      return;
    }
    if (event.name == kBalrogMainReactorName) {
      OnSealChanged(context, event);
      return;
    }
    if (phase_ == BalrogPhase::kForm &&
        event.object_id == lit_altar_.object_id &&
        event.old_state != event.state) {
      OnLitAltarChanged(context, event);
    }
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    ClearWake();
    if (ready_) {
      util::LogInfo("[Instance {}] balrog: the run ended uncleared while {}",
                    context.instance_id(), BalrogPhaseName(phase_));
    }
  }

 private:
  [[nodiscard]] bool Prepare(EncounterContext& context) {
    return ReadParams(context) && PrepareFields(context) &&
           PrepareSink(context) && PrepareMinions(context) &&
           PrepareAltars(context) && PrepareSeal(context) &&
           PrepareChest(context);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    int64_t form_seconds = 0;
    if (!ReadParam(context, kBalrogBodyParam, body_) ||
        !ReadParam(context, kBalrogArmAParam, arm_a_) ||
        !ReadParam(context, kBalrogArmBParam, arm_b_) ||
        !ReadParam(context, kBalrogSinkParam, sink_template_) ||
        !ReadParam(context, kBalrogSpawnerParam, spawner_) ||
        !ReadParam(context, kBalrogChestParam, chest_) ||
        !ReadParam(context, kBalrogBonusFieldParam, bonus_field_) ||
        !ReadParam(context, kBalrogAnchorXParam, anchor_x_) ||
        !ReadParam(context, kBalrogAnchorYParam, anchor_y_) ||
        !ReadParam(context, kBalrogSealSecondsParam, seal_seconds_) ||
        !ReadParam(context, kBalrogFormSecondsParam, form_seconds) ||
        !ReadParam(context, kBalrogLootSecondsParam, loot_seconds_) ||
        !ReadParam(context, kBalrogSealMinDamageParam, seal_min_damage_)) {
      return false;
    }
    form_period_ = std::chrono::seconds(form_seconds);
    for (size_t index = 0; index < kBalrogMinionCount; ++index) {
      if (!ReadParam(context, kBalrogMinionParams[index], minions_[index])) {
        return false;
      }
    }
    for (size_t index = 0; index < kBalrogAltarCount; ++index) {
      if (!ReadParam(context, kBalrogAltarParams[index], altars_[index])) {
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareFields(EncounterContext& context) {
    entry_ = context.entry_field_id();
    if (bonus_field_ == entry_ || !IsInstanceField(context, bonus_field_) ||
        wz::FieldInfo::Get().GetField(bonus_field_) == nullptr) {
      FailStart(context, std::format("the bonus field {} is no Map.wz field "
                                     "of the instance beside the tomb {}",
                                     bonus_field_, entry_));
      return false;
    }
    const auto line = std::ranges::find(
        kBalrogSealLines, seal_seconds_ / kBalrogSecondsPerMinute,
        &BalrogSealLine::minutes);
    if (line == kBalrogSealLines.end()) {
      FailStart(context, std::format("the seal of {} s matches no Mu Young "
                                     "line of 10 or 5 minutes",
                                     seal_seconds_));
      return false;
    }
    seal_line_ = line->text;
    return true;
  }

  [[nodiscard]] bool PrepareSink(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    const wz::MobTemplate* body = mobs.GetMobTemplate(body_);
    const wz::MobTemplate* arm_a = mobs.GetMobTemplate(arm_a_);
    const wz::MobTemplate* arm_b = mobs.GetMobTemplate(arm_b_);
    const wz::MobTemplate* sink = mobs.GetMobTemplate(sink_template_);
    const wz::MobTemplate* spawner = mobs.GetMobTemplate(spawner_);
    if (body == nullptr || arm_a == nullptr || arm_b == nullptr ||
        sink == nullptr || spawner == nullptr) {
      FailStart(context, std::format("Mob.wz lacks one of body {}, arms {} / "
                                     "{}, sink {} or spawner {}",
                                     body_, arm_a_, arm_b_, sink_template_,
                                     spawner_));
      return false;
    }
    if (arm_a->revives().size() != 1 || arm_b->revives().size() != 1 ||
        mobs.GetMobTemplate(arm_a->revives().front()) == nullptr ||
        mobs.GetMobTemplate(arm_b->revives().front()) == nullptr) {
      FailStart(context, std::format("arms {} / {} need one Mob.wz shell "
                                     "revive each",
                                     arm_a_, arm_b_));
      return false;
    }
    if (spawner->revives().size() != 1 ||
        spawner->revives().front() != arm_a_) {
      FailStart(context, std::format("spawner {} does not revive into arm {}",
                                     spawner_, arm_a_));
      return false;
    }
    shell_a_ = arm_a->revives().front();
    shell_b_ = arm_b->revives().front();
    if (MobFullHp(*body) <= 0 || MobFullHp(*arm_a) <= 0 ||
        MobFullHp(*arm_b) <= 0 || MobFullHp(*sink) <= 0) {
      FailStart(context, std::format("body {}, arms {} / {} or sink {} has "
                                     "no max HP",
                                     body_, arm_a_, arm_b_, sink_template_));
      return false;
    }
    sink_.set_field_id(entry_);
    if (!sink_.AddPart(body_, kBalrogBodyShell, MobFullHp(*body)) ||
        !sink_.AddPart(arm_a_, shell_a_, MobFullHp(*arm_a)) ||
        !sink_.AddPart(arm_b_, shell_b_, MobFullHp(*arm_b)) ||
        !sink_.AddStage(sink_template_, MobFullHp(*sink))) {
      FailStart(context, "the HP sink refused a part or its stage");
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareMinions(EncounterContext& context) {
    for (const int32_t minion : minions_) {
      if (wz::MobInfo::Get().GetMobTemplate(minion) == nullptr) {
        FailStart(context,
                  std::format("the minion {} is no Mob.wz template", minion));
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareAltars(EncounterContext& context) {
    for (size_t index = 0; index < kBalrogAltarCount; ++index) {
      const wz::FieldReactor* placed =
          FindFieldReactor(entry_, kBalrogAltarNames[index]);
      const wz::ReactorTemplate* altar =
          wz::ReactorInfo::Get().GetReactorTemplate(altars_[index]);
      if (placed == nullptr || placed->id != altars_[index] ||
          altar == nullptr ||
          FindBalrogReactorState(*altar, kBalrogAltarLitState) == nullptr) {
        FailStart(context, std::format("the tomb {} places no '{}' altar {} "
                                       "with a state {}",
                                       entry_, kBalrogAltarNames[index],
                                       altars_[index], kBalrogAltarLitState));
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareSeal(EncounterContext& context) {
    const wz::FieldReactor* placed =
        FindFieldReactor(entry_, kBalrogMainReactorName);
    const wz::ReactorTemplate* seal =
        placed != nullptr
            ? wz::ReactorInfo::Get().GetReactorTemplate(placed->id)
            : nullptr;
    const wz::ReactorState* sealing =
        seal != nullptr
            ? FindBalrogReactorState(*seal, kBalrogSealRunningState)
            : nullptr;
    if (sealing == nullptr ||
        sealing->timeout != seal_seconds_ * kBalrogMsPerSecond) {
      FailStart(context, std::format("the tomb {} places no '{}' whose state "
                                     "{} lasts the {} s seal",
                                     entry_, kBalrogMainReactorName,
                                     kBalrogSealRunningState, seal_seconds_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareChest(EncounterContext& context) {
    const wz::FieldTemplate* bonus =
        wz::FieldInfo::Get().GetField(bonus_field_);
    const std::span<const wz::FieldReactor> placed = bonus->reactors();
    if (wz::ReactorInfo::Get().GetReactorTemplate(chest_) == nullptr ||
        !std::ranges::contains(placed, chest_, &wz::FieldReactor::id)) {
      FailStart(context, std::format("the bonus field {} places no chest {}",
                                     bonus_field_, chest_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool SpawnParts(EncounterContext& context) {
    for (const int32_t part : {body_, spawner_, arm_b_}) {
      if (!context.SpawnMob(entry_, part, anchor_x_, anchor_y_,
                            mob::MobAppearType::kRegen)) {
        FailStart(context, std::format("the spawn of {} was not queued", part));
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool IsBalrogPart(const int32_t template_id) const {
    return template_id == body_ || template_id == arm_a_ ||
           template_id == arm_b_ || template_id == spawner_;
  }

  void NoteSealDamage(const uint32_t attacker, const int64_t amount) {
    if (attacker != 0 && amount > 0) {
      seal_damage_ =
          std::min(seal_damage_ + std::min(amount, kBalrogMaxSealMinDamage),
                   kBalrogMaxSealMinDamage);
    }
  }

  void QueueFormHeal(EncounterContext& context, const mob::Mob& part,
                     const int64_t amount) {
    const std::span<const HpSinkPart> parts = sink_.parts();
    const auto found =
        std::ranges::find(parts, part.object_id(), &HpSinkPart::mob_id);
    if (found == parts.end() || amount <= 0) {
      return;
    }
    BalrogFormHeal& heal =
        form_heals_[static_cast<size_t>(std::distance(parts.begin(), found))];
    if (heal.mob_id != part.object_id()) {
      heal = BalrogFormHeal{.mob_id = part.object_id(), .amount = 0};
    }
    heal.amount = std::min(heal.amount + std::min(amount, found->max_hp),
                           found->max_hp);
    WakeAt(context.now());
  }

  void ApplyFormHeals(EncounterContext& context) {
    for (BalrogFormHeal& pending : form_heals_) {
      const BalrogFormHeal heal = std::exchange(pending, BalrogFormHeal{});
      if (heal.amount <= 0) {
        continue;
      }
      const std::optional<mob::MobView> view =
          context.GetMob(entry_, heal.mob_id);
      if (!view || !view->alive || view->hp >= view->max_hp) {
        continue;
      }
      const int64_t healed_hp =
          view->hp + std::min(heal.amount, view->max_hp - view->hp);
      if (!context.SetMobHp(entry_, heal.mob_id, healed_hp, 0, false)) {
        util::LogWarn("[Instance {}] balrog: form heal of part {} not queued",
                      context.instance_id(), heal.mob_id);
        continue;
      }
      util::LogDebug("[Instance {}] balrog: part {} healed by {} hit during "
                     "the form, {} / {}",
                     context.instance_id(), heal.mob_id, heal.amount,
                     healed_hp, view->max_hp);
    }
  }

  void ShowSealLine(EncounterContext& context) const {
    if (!context.FieldNotice(
            entry_, EncounterProgressNotice{.text = kBalrogSealWarningText}) ||
        !context.FieldNotice(entry_,
                             EncounterProgressNotice{.text = seal_line_})) {
      util::LogWarn("[Instance {}] balrog: Mu Young's seal line not queued",
                    context.instance_id());
    }
  }

  void ScheduleWake() {
    if (sink_requested_ && sink_mob_id_ == 0) {
      WakeAt(sink_bind_by_);
    }
    if (phase_ == BalrogPhase::kFighting) {
      WakeAt(next_form_at_);
    } else if (phase_ == BalrogPhase::kForm) {
      WakeAt(form_deadline_);
    }
  }

  void SyncSink(EncounterContext& context, const uint32_t attacker) {
    if (running() && !sink_.Sync(context, attacker)) {
      WakeAt(context.now());
    }
  }

  void RequestSink(EncounterContext& context) {
    if (sink_requested_) {
      return;
    }
    sink_requested_ = true;
    QueueSinkSpawn(context);
  }

  void QueueSinkSpawn(EncounterContext& context) {
    if (context.SpawnMob(entry_, sink_template_, anchor_x_, anchor_y_,
                         mob::MobAppearType::kNormal)) {
      sink_bind_by_ = context.now() + kBalrogSinkBindWait;
    } else {
      sink_bind_by_ = context.now() + kBalrogSinkSpawnRetry;
      util::LogWarn("[Instance {}] balrog: sink {} not queued, retried",
                    context.instance_id(), sink_template_);
    }
    ScheduleWake();
  }

  void RetrySinkSpawn(EncounterContext& context) {
    if (context.FindMob(entry_, sink_template_)) {
      sink_bind_by_ = context.now() + kBalrogSinkBindWait;
      return;
    }
    util::LogWarn("[Instance {}] balrog: sink {} never appeared, spawned again",
                  context.instance_id(), sink_template_);
    QueueSinkSpawn(context);
  }

  void BindSink(EncounterContext& context, const mob::Mob& mob) {
    if (sink_mob_id_ != 0 && sink_mob_id_ != mob.object_id()) {
      context.RemoveMob(entry_, mob.object_id(),
                        mob::MobLeaveType::kNoAnimation);
      context.ShowMobHpTag(entry_, sink_mob_id_);
      util::LogWarn("[Instance {}] balrog: a second sink {} (object {}) "
                    "removed, the sink is object {}",
                    context.instance_id(), sink_template_, mob.object_id(),
                    sink_mob_id_);
      return;
    }
    sink_mob_id_ = mob.object_id();
    util::LogInfo("[Instance {}] balrog: sink {} rose as object {} with {} "
                  "part HP left",
                  context.instance_id(), sink_template_, sink_mob_id_,
                  sink_.RemainingPartHp(context));
    SyncSink(context, sink_.last_attacker());
  }

  void OnPartLost(EncounterContext& context, const mob::Mob& part,
                  const uint32_t attacker) {
    util::LogInfo("[Instance {}] balrog: part {} fell to {}, {} part HP left",
                  context.instance_id(), part.template_id(), attacker,
                  sink_.RemainingPartHp(context));
    SyncSink(context, attacker);
  }

  void OnSealChanged(EncounterContext& context,
                     const EncounterReactorEvent& event) {
    if (event.state == kBalrogSealSpentState) {
      util::LogInfo("[Instance {}] balrog: the seal reactor reached state {}",
                    context.instance_id(), event.state);
      return;
    }
    if (event.state != kBalrogSealHeldState ||
        phase_ != BalrogPhase::kSealing) {
      return;
    }
    context.DestroyClock(entry_);
    if (seal_damage_ < seal_min_damage_) {
      FailSeal(context);
      return;
    }
    phase_ = BalrogPhase::kFighting;
    next_form_at_ = context.now() + form_period_;
    if (!context.FieldNotice(
            entry_, EncounterProgressNotice{.text = kBalrogSealHeldText})) {
      util::LogWarn("[Instance {}] balrog: the seal notice not queued",
                    context.instance_id());
    }
    RequestSink(context);
    FreeSealedArm(context);
    ScheduleWake();
    util::LogInfo("[Instance {}] balrog: the seal holds in tomb {} with {} of "
                  "the {} damage it needs, sink {} summoned, first form in {} "
                  "s",
                  context.instance_id(), entry_, seal_damage_,
                  seal_min_damage_, sink_template_, form_period_.count());
  }

  void FailSeal(EncounterContext& context) {
    phase_ = BalrogPhase::kSealFailed;
    ClearWake();
    if (!context.FieldNotice(
            entry_, EncounterProgressNotice{.text = kBalrogSealFailedText}) ||
        !context.FieldNotice(
            entry_, EncounterTextNotice{.text = kBalrogSealFailedText})) {
      util::LogWarn("[Instance {}] balrog: the seal failure notice not queued",
                    context.instance_id());
    }
    util::LogInfo("[Instance {}] balrog: the seal held in tomb {} with only {} "
                  "of the {} damage it needs, everyone is expelled",
                  context.instance_id(), entry_, seal_damage_,
                  seal_min_damage_);
    if (!context.End(EncounterResult::kFailed)) {
      util::LogWarn("[Instance {}] balrog: the seal failure end not queued",
                    context.instance_id());
    }
  }

  void FreeSealedArm(EncounterContext& context) const {
    const std::optional<ObjectId> spawner = context.FindMob(entry_, spawner_);
    const std::optional<mob::MobView> view =
        spawner ? context.GetMob(entry_, *spawner) : std::nullopt;
    if (!view || !view->alive) {
      util::LogWarn("[Instance {}] balrog: spawner {} is gone, arm {} cannot "
                    "revive",
                    context.instance_id(), spawner_, arm_a_);
      return;
    }
    if (!context.DamageMob(entry_, view->object_id,
                           std::max<int64_t>(1, view->hp), 0)) {
      util::LogWarn("[Instance {}] balrog: spawner {} kill not queued",
                    context.instance_id(), spawner_);
    }
  }

  [[nodiscard]] std::optional<BalrogLitAltar> PickDormantAltar(
      EncounterContext& context) const {
    std::array<BalrogLitAltar, kBalrogAltarCount> dormant{};
    size_t count = 0;
    for (size_t index = 0; index < kBalrogAltarCount; ++index) {
      std::array<EncounterReactorView, 1> view{};
      if (context.FindReactors(entry_, altars_[index], view) != 0 &&
          view[0].state == kBalrogAltarDormantState) {
        dormant[count++] =
            BalrogLitAltar{.index = index, .object_id = view[0].object_id};
      }
    }
    if (count == 0) {
      return std::nullopt;
    }
    util::Rng* rng = context.rng();
    const size_t pick =
        rng != nullptr ? static_cast<size_t>(
                             rng->NextInt(0, static_cast<int32_t>(count) - 1))
                       : 0;
    return dormant[pick];
  }

  void StartForm(EncounterContext& context) {
    const FieldClock::time_point now = context.now();
    const std::optional<mob::MobView> sink =
        sink_mob_id_ != 0 ? context.GetMob(entry_, sink_mob_id_)
                          : std::nullopt;
    const std::optional<BalrogLitAltar> altar = PickDormantAltar(context);
    if (!sink || !sink->alive || sink_.RemainingPartHp(context) == 0 ||
        !altar) {
      next_form_at_ = now + kBalrogFormRetry;
      util::LogDebug("[Instance {}] balrog: form deferred, sink {} or a "
                     "dormant altar missing",
                     context.instance_id(), sink_mob_id_);
      return;
    }
    if (!context.RunMobAction(
            entry_, sink_mob_id_,
            BalrogSinkStats(sink_mob_id_, kBalrogSinkShown)) ||
        !context.SetReactorState(entry_, kBalrogAltarNames[altar->index],
                                 kBalrogAltarLitState)) {
      next_form_at_ = now + kBalrogFormRetry;
      util::LogWarn("[Instance {}] balrog: form not queued, retried",
                    context.instance_id());
      return;
    }
    phase_ = BalrogPhase::kForm;
    lit_altar_ = *altar;
    form_deadline_ = now + kBalrogFormAltarAnswerWait;
    util::LogInfo("[Instance {}] balrog: special form begins, altar '{}' "
                  "(object {}) lit",
                  context.instance_id(), kBalrogAltarNames[altar->index],
                  altar->object_id);
  }

  void OnLitAltarChanged(EncounterContext& context,
                         const EncounterReactorEvent& event) {
    if (event.state == kBalrogAltarBrokenState) {
      EndForm(context, false, "the altar was broken");
    } else if (event.state == kBalrogAltarFadedState) {
      form_heals_ = {};
      HealParts(context);
      EndForm(context, true, "the altar faded");
    }
  }

  void HealParts(EncounterContext& context) const {
    for (const HpSinkPart& part : sink_.parts()) {
      if (!part.alive) {
        continue;
      }
      const std::optional<mob::MobView> view =
          context.GetMob(entry_, part.mob_id);
      if (!view || !view->alive || view->hp >= view->max_hp) {
        continue;
      }
      if (!context.SetMobHp(entry_, part.mob_id, view->max_hp, 0, false)) {
        util::LogWarn("[Instance {}] balrog: heal of part {} not queued",
                      context.instance_id(), part.mob_id);
      }
    }
  }

  void EndForm(EncounterContext& context, const bool healed,
               const std::string_view why) {
    if (!context.RunMobAction(
            entry_, sink_mob_id_,
            BalrogSinkStats(sink_mob_id_, kBalrogSinkHidden))) {
      util::LogWarn("[Instance {}] balrog: hiding the sink {} not queued",
                    context.instance_id(), sink_mob_id_);
    }
    util::LogInfo("[Instance {}] balrog: special form ends at altar '{}', {}{}",
                  context.instance_id(), kBalrogAltarNames[lit_altar_.index],
                  why, healed ? ", every part healed" : "");
    phase_ = BalrogPhase::kFighting;
    lit_altar_ = {};
    next_form_at_ = context.now() + form_period_;
    ScheduleWake();
  }

  void FinishCleared(EncounterContext& context, const uint32_t killer) {
    phase_ = BalrogPhase::kCleared;
    form_heals_ = {};
    ClearWake();
    context.FieldEffect(entry_, EncounterScreen{.path = kBalrogClearScreen});
    const std::array<EncounterLeftover, kBalrogLeftoverCount> leftovers{{
        {.field_id = entry_, .template_id = shell_a_},
        {.field_id = entry_, .template_id = shell_b_},
        {.field_id = entry_, .template_id = spawner_},
        {.field_id = entry_, .template_id = minions_[0]},
        {.field_id = entry_, .template_id = minions_[1]},
        {.field_id = entry_, .template_id = minions_[2]},
        {.field_id = entry_, .template_id = body_},
        {.field_id = entry_, .template_id = arm_a_},
        {.field_id = entry_, .template_id = arm_b_},
    }};
    const std::array clock_fields{entry_};
    Clear(context, leftovers, clock_fields);
    context.Clock(entry_, loot_seconds_);
    if (!context.FieldNotice(entry_,
                             EncounterProgressNotice{.text = kBalrogLootText})) {
      util::LogWarn("[Instance {}] balrog: the loot notice not queued",
                    context.instance_id());
    }
    if (!context.CreditMobKill(entry_, sink_template_)) {
      util::LogWarn("[Instance {}] balrog: the kill credit of {} not queued",
                    context.instance_id(), sink_template_);
    }
    util::LogInfo("[Instance {}] balrog: sink {} fell to {} in tomb {}, "
                  "cleared",
                  context.instance_id(), sink_template_, killer, entry_);
  }

  void DropChestReward(EncounterContext& context,
                       const EncounterReactorEvent& event) {
    if (chest_opened_) {
      return;
    }
    if (!context.DropReactorReward(bonus_field_, event.object_id)) {
      util::LogWarn("[Instance {}] balrog: the reward of chest {} not queued",
                    context.instance_id(), event.object_id);
      return;
    }
    chest_opened_ = true;
    util::LogInfo("[Instance {}] balrog: {} broke chest {} ({}) in field {}, "
                  "its reward drops",
                  context.instance_id(), event.character_id, event.object_id,
                  chest_, bonus_field_);
  }

  bool ready_ = false;
  bool sink_requested_ = false;
  bool chest_opened_ = false;
  BalrogPhase phase_ = BalrogPhase::kSealing;
  int32_t entry_ = 0;
  int32_t bonus_field_ = 0;
  int32_t body_ = 0;
  int32_t arm_a_ = 0;
  int32_t arm_b_ = 0;
  int32_t shell_a_ = 0;
  int32_t shell_b_ = 0;
  int32_t sink_template_ = 0;
  int32_t spawner_ = 0;
  int32_t chest_ = 0;
  int32_t anchor_x_ = 0;
  int32_t anchor_y_ = 0;
  int32_t seal_seconds_ = 0;
  int32_t loot_seconds_ = 0;
  int64_t seal_min_damage_ = 0;
  int64_t seal_damage_ = 0;
  std::array<BalrogFormHeal, kMaxHpSinkParts> form_heals_{};
  std::chrono::seconds form_period_{};
  std::array<int32_t, kBalrogMinionCount> minions_{};
  std::array<int32_t, kBalrogAltarCount> altars_{};
  std::string_view seal_line_;
  ObjectId sink_mob_id_ = 0;
  FieldClock::time_point sink_bind_by_ = FieldClock::time_point::max();
  FieldClock::time_point next_form_at_ = FieldClock::time_point::max();
  FieldClock::time_point form_deadline_ = FieldClock::time_point::max();
  BalrogLitAltar lit_altar_;
  HpSink sink_{HpSinkPolicy::kSyncFromParts};
};

}

LONEMS_ENCOUNTER(BalrogEncounter, kBalrogNormalTomb, kBalrogEasyTomb);

}

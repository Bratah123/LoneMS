#include "script/event_script.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "game/constants/instance/party_quest_constants.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "script/script_engine.h"
#include "user/user.h"

namespace lonems::script {

namespace {

// The LP 371 code name a failed exitCheck answers with
constexpr std::string_view kExitCheckFailed = "portalClosed";

void CallHook(ScriptEngine& engine, const EventScript& script,
              game::field::FieldInstance& instance, const EventHook hook,
              user::User* user, const std::span<const EventValue> args) {
  if (!engine.CallEvent(script, hook, instance, user, args)) {
    instance.Finish(game::field::FieldInstanceEndReason::kScriptError);
  }
}

}  // namespace

EventScriptOwner::EventScriptOwner(ScriptEngine& engine, EventScript script)
    : engine_(&engine), script_(std::move(script)) {}

EventScriptOwner::~EventScriptOwner() { engine_->ReleaseEvent(script_); }

void EventScriptOwner::Call(game::field::FieldInstance& instance,
                            const std::string_view hook, user::User* user,
                            const std::span<const EventValue> args) {
  if (!engine_->CallEvent(script_, hook, instance, user, args)) {
    instance.Finish(game::field::FieldInstanceEndReason::kScriptError);
  }
}

void EventScriptOwner::OnStart(game::field::FieldInstance& instance) {
  if (!script_.HasHook(EventHook::kStart)) {
    return;
  }
  CallHook(*engine_, script_, instance, EventHook::kStart, nullptr, {});
}

void EventScriptOwner::OnEnter(game::field::FieldInstance& instance,
                               user::User& user, const int32_t field_id) {
  if (!script_.HasHook(EventHook::kEnter)) {
    return;
  }
  const std::array<EventValue, 1> args{int64_t{field_id}};
  CallHook(*engine_, script_, instance, EventHook::kEnter, &user, args);
}

void EventScriptOwner::OnLeave(game::field::FieldInstance& instance,
                               const uint32_t character_id,
                               const int32_t field_id) {
  if (!script_.HasHook(EventHook::kLeave)) {
    return;
  }
  const std::array<EventValue, 2> args{int64_t{character_id},
                                       int64_t{field_id}};
  CallHook(*engine_, script_, instance, EventHook::kLeave, nullptr, args);
}

void EventScriptOwner::OnMobDie(game::field::FieldInstance& instance,
                                const game::field::InstanceMobDied& mob) {
  if (!script_.HasHook(EventHook::kMobDie)) {
    return;
  }
  const std::array<EventValue, 7> args{
      int64_t{mob.template_id},     int64_t{mob.field_id}, int64_t{mob.killer},
      int64_t{mob.mob_id},          int64_t{mob.x},        int64_t{mob.y},
      int64_t{mob.rewarded ? 1 : 0}};
  CallHook(*engine_, script_, instance, EventHook::kMobDie, nullptr, args);
}

void EventScriptOwner::OnMobDamaged(game::field::FieldInstance& instance,
                                    const uint32_t attacker,
                                    const int64_t damage) {
  if (game::field::PartyQuestRun* run = instance.party_quest()) {
    run->OnMobDamaged(instance, attacker, damage);
  }
}

void EventScriptOwner::OnEscortNode(game::field::FieldInstance& instance,
                                    const uint32_t mob_id, const int32_t index,
                                    const bool arrived) {
  if (!script_.HasHook(EventHook::kEscort)) {
    return;
  }
  const std::array<EventValue, 3> args{int64_t{mob_id}, int64_t{index},
                                       int64_t{arrived ? 1 : 0}};
  CallHook(*engine_, script_, instance, EventHook::kEscort, nullptr, args);
}

void EventScriptOwner::OnItemDrop(game::field::FieldInstance& instance,
                                  user::User& user,
                                  const int32_t reactor_template_id,
                                  const int32_t item_id) {
  if (!script_.HasHook(EventHook::kItemDrop)) {
    return;
  }
  const std::array<EventValue, 2> args{int64_t{reactor_template_id},
                                       int64_t{item_id}};
  CallHook(*engine_, script_, instance, EventHook::kItemDrop, &user, args);
}

void EventScriptOwner::OnPickUp(game::field::FieldInstance& instance,
                                user::User& user, const int32_t item_id,
                                const bool from_mob) {
  if (!script_.HasHook(EventHook::kPickUp)) {
    return;
  }
  const std::array<EventValue, 2> args{int64_t{item_id},
                                       int64_t{from_mob ? 1 : 0}};
  CallHook(*engine_, script_, instance, EventHook::kPickUp, &user, args);
}

void EventScriptOwner::OnTimer(game::field::FieldInstance& instance,
                               const std::string_view name) {
  if (!script_.HasHook(EventHook::kTimer)) {
    return;
  }
  const std::array<EventValue, 1> args{name};
  CallHook(*engine_, script_, instance, EventHook::kTimer, nullptr, args);
}

void EventScriptOwner::OnEnd(game::field::FieldInstance& instance,
                             const game::field::FieldInstanceEndReason reason) {
  if (!script_.HasHook(EventHook::kEnd)) {
    return;
  }
  const std::array<EventValue, 1> args{
      game::field::FieldInstanceEndReasonName(reason)};
  CallHook(*engine_, script_, instance, EventHook::kEnd, nullptr, args);
}

void EventScriptOwner::OnStageEnter(game::field::FieldInstance& instance,
                                    user::User& user, const int32_t stage) {
  if (!script_.HasHook(EventHook::kStageEnter)) {
    return;
  }
  const std::array<EventValue, 1> args{int64_t{stage}};
  CallHook(*engine_, script_, instance, EventHook::kStageEnter, &user, args);
}

void EventScriptOwner::OnStageClear(game::field::FieldInstance& instance,
                                    const int32_t stage) {
  if (!script_.HasHook(EventHook::kStageClear)) {
    return;
  }
  const std::array<EventValue, 1> args{int64_t{stage}};
  CallHook(*engine_, script_, instance, EventHook::kStageClear, nullptr, args);
}

void EventScriptOwner::OnReactorHit(
    game::field::FieldInstance& instance,
    const game::field::InstanceReactorChanged& reactor) {
  if (!script_.HasHook(EventHook::kReactorHit)) {
    return;
  }
  const std::array<EventValue, 7> args{int64_t{reactor.template_id},
                                       reactor.name,
                                       int64_t{reactor.field_id},
                                       int64_t{reactor.character_id},
                                       int64_t{reactor.state},
                                       int64_t{reactor.x},
                                       int64_t{reactor.y}};
  CallHook(*engine_, script_, instance, EventHook::kReactorHit, nullptr, args);
}

void EventScriptOwner::OnReactorDestroy(
    game::field::FieldInstance& instance,
    const game::field::InstanceReactorChanged& reactor) {
  if (!script_.HasHook(EventHook::kReactorDestroy)) {
    return;
  }
  const std::array<EventValue, 6> args{
      int64_t{reactor.template_id}, reactor.name,
      int64_t{reactor.field_id},    int64_t{reactor.character_id},
      int64_t{reactor.x},           int64_t{reactor.y}};
  CallHook(*engine_, script_, instance, EventHook::kReactorDestroy, nullptr,
           args);
}

bool EventScriptOwner::OnBanMap(game::field::FieldInstance& instance,
                                const uint32_t character_id,
                                const int32_t mob_template_id,
                                const int32_t field_id) {
  if (!script_.HasHook(EventHook::kBanMap)) {
    return false;
  }
  const std::array<EventValue, 3> args{
      int64_t{character_id}, int64_t{mob_template_id}, int64_t{field_id}};
  const std::optional<bool> handled =
      engine_->CallEventPredicate(script_, EventHook::kBanMap, instance, args);
  if (!handled) {
    instance.Finish(game::field::FieldInstanceEndReason::kScriptError);
    return false;
  }
  return *handled;
}

void EventScriptOwner::OnShooter(game::field::FieldInstance& instance,
                                 const uint32_t character_id,
                                 const game::field::ShooterOutcome outcome) {
  if (!script_.HasHook(EventHook::kShooter)) {
    return;
  }
  const std::array<EventValue, 2> args{
      int64_t{character_id}, game::field::ShooterOutcomeName(outcome)};
  CallHook(*engine_, script_, instance, EventHook::kShooter, nullptr, args);
}

void EventScriptOwner::OnSignal(game::field::FieldInstance& instance,
                                const game::field::PartyQuestSignal& signal) {
  if (!script_.HasHook(EventHook::kSignal)) {
    return;
  }
  std::array<EventValue, 2 + game::constants::kMaxPartyQuestSignalArgs> args{};
  args[0] = std::string_view(signal.name);
  args[1] = int64_t{signal.character_id};
  for (size_t index = 0; index < signal.arg_count; ++index) {
    const game::field::PartyQuestSignalArg& arg = signal.args[index];
    if (const int64_t* number = std::get_if<int64_t>(&arg)) {
      args[2 + index] = *number;
    } else {
      args[2 + index] = std::string_view(std::get<std::string>(arg));
    }
  }
  CallHook(*engine_, script_, instance, EventHook::kSignal, nullptr,
           std::span(args).first(2 + signal.arg_count));
}

void EventScriptOwner::OnFail(game::field::FieldInstance& instance,
                              const std::string_view reason) {
  if (!script_.HasHook(EventHook::kFail)) {
    return;
  }
  const std::array<EventValue, 1> args{reason};
  CallHook(*engine_, script_, instance, EventHook::kFail, nullptr, args);
}

std::optional<std::string> EventScriptOwner::ExitCheck(
    game::field::FieldInstance& instance, const int32_t stage,
    const uint32_t character_id) {
  if (!script_.HasHook(EventHook::kExitCheck)) {
    return std::nullopt;
  }
  const std::array<EventValue, 2> args{int64_t{stage}, int64_t{character_id}};
  std::string refusal;
  if (!engine_->CallEvent(script_, EventHook::kExitCheck, instance, nullptr,
                          args, &refusal)) {
    instance.Finish(game::field::FieldInstanceEndReason::kScriptError);
    return std::string(kExitCheckFailed);
  }
  if (refusal.empty()) {
    return std::nullopt;
  }
  return refusal;
}

void EventScriptOwner::OnEncounterEnd(
    game::field::FieldInstance& instance,
    const game::field::EncounterResult result) {
  if (!script_.HasHook(EventHook::kEncounterEnd)) {
    return;
  }
  const std::array<EventValue, 1> args{
      game::field::EncounterResultName(result)};
  CallHook(*engine_, script_, instance, EventHook::kEncounterEnd, nullptr,
           args);
}

void EventScriptOwner::OnDefenseEnd(
    game::field::FieldInstance& instance,
    const game::field::InstanceDefenseEnded& defense) {
  if (!script_.HasHook(EventHook::kDefenseEnd)) {
    return;
  }
  const std::array<EventValue, 4> args{
      int64_t{defense.field_id},
      std::string_view(defense.cleared ? "cleared" : "failed"),
      int64_t{defense.waves_cleared}, int64_t{defense.life}};
  CallHook(*engine_, script_, instance, EventHook::kDefenseEnd, nullptr, args);
}

void EventScriptOwner::OnLivesGone(game::field::FieldInstance& instance) {
  if (script_.HasHook(EventHook::kLivesGone)) {
    CallHook(*engine_, script_, instance, EventHook::kLivesGone, nullptr, {});
    return;
  }
  instance.Finish(game::field::FieldInstanceEndReason::kFinished);
}

}  // namespace lonems::script

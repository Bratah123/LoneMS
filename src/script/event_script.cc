#include "script/event_script.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/field/field_instance.h"
#include "script/script_engine.h"
#include "user/user.h"

namespace lonems::script {

EventScriptOwner::EventScriptOwner(ScriptEngine& engine, EventScript script)
    : engine_(&engine), script_(std::move(script)) {}

EventScriptOwner::~EventScriptOwner() { engine_->ReleaseEvent(script_); }

void EventScriptOwner::Call(game::field::FieldInstance& instance,
                            const EventHook hook, user::User* user,
                            const std::span<const EventValue> args) {
  if (!engine_->CallEvent(script_, hook, instance, user, args)) {
    instance.Finish(game::field::FieldInstanceEndReason::kScriptError);
  }
}

void EventScriptOwner::OnStart(game::field::FieldInstance& instance) {
  Call(instance, EventHook::kStart, nullptr, {});
}

void EventScriptOwner::OnEnter(game::field::FieldInstance& instance,
                               user::User& user, const int32_t field_id) {
  const std::array<EventValue, 1> args{int64_t{field_id}};
  Call(instance, EventHook::kEnter, &user, args);
}

void EventScriptOwner::OnLeave(game::field::FieldInstance& instance,
                               const uint32_t character_id,
                               const int32_t field_id) {
  const std::array<EventValue, 2> args{int64_t{character_id},
                                       int64_t{field_id}};
  Call(instance, EventHook::kLeave, nullptr, args);
}

void EventScriptOwner::OnMobDie(game::field::FieldInstance& instance,
                                const game::field::InstanceMobDied& mob) {
  const std::array<EventValue, 4> args{
      int64_t{mob.template_id}, int64_t{mob.field_id}, int64_t{mob.killer},
      int64_t{mob.mob_id}};
  Call(instance, EventHook::kMobDie, nullptr, args);
}

void EventScriptOwner::OnTimer(game::field::FieldInstance& instance,
                               const std::string_view name) {
  const std::array<EventValue, 1> args{name};
  Call(instance, EventHook::kTimer, nullptr, args);
}

void EventScriptOwner::OnEnd(game::field::FieldInstance& instance,
                             const game::field::FieldInstanceEndReason reason) {
  const std::array<EventValue, 1> args{
      game::field::FieldInstanceEndReasonName(reason)};
  Call(instance, EventHook::kEnd, nullptr, args);
}

void EventScriptOwner::OnEncounterEnd(
    game::field::FieldInstance& instance,
    const game::field::EncounterResult result) {
  const std::array<EventValue, 1> args{
      game::field::EncounterResultName(result)};
  Call(instance, EventHook::kEncounterEnd, nullptr, args);
}

}  // namespace lonems::script

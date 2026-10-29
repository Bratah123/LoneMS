#ifndef LONEMS_SCRIPT_EVENT_SCRIPT_H_
#define LONEMS_SCRIPT_EVENT_SCRIPT_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/field/field_instance.h"
#include "script/script_engine.h"

namespace lonems::script {

// Runs an instance's hooks from its scripts/event module. A failing hook
// closes the instance, so a broken script never strands its users
class EventScriptOwner final : public game::field::FieldInstanceOwner {
 public:
  EventScriptOwner(ScriptEngine& engine, EventScript script);
  ~EventScriptOwner() override;
  EventScriptOwner(const EventScriptOwner&) = delete;
  EventScriptOwner& operator=(const EventScriptOwner&) = delete;
  EventScriptOwner(EventScriptOwner&&) = delete;
  EventScriptOwner& operator=(EventScriptOwner&&) = delete;

  void OnStart(game::field::FieldInstance& instance) override;
  void OnEnter(game::field::FieldInstance& instance, user::User& user,
               int32_t field_id) override;
  void OnLeave(game::field::FieldInstance& instance, uint32_t character_id,
               int32_t field_id) override;
  void OnMobDie(game::field::FieldInstance& instance,
                const game::field::InstanceMobDied& mob) override;
  void OnTimer(game::field::FieldInstance& instance,
               std::string_view name) override;
  void OnEnd(game::field::FieldInstance& instance,
             game::field::FieldInstanceEndReason reason) override;
  void OnEncounterEnd(game::field::FieldInstance& instance,
                      game::field::EncounterResult result) override;

 private:
  void Call(game::field::FieldInstance& instance, std::string_view hook,
            user::User* user, std::span<const EventValue> args);

  ScriptEngine* engine_;
  EventScript script_;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_EVENT_SCRIPT_H_

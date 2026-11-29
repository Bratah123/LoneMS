#ifndef LONEMS_SCRIPT_EVENT_SCRIPT_H_
#define LONEMS_SCRIPT_EVENT_SCRIPT_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string>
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

  // The event's own state table, for a script that reaches the run
  [[nodiscard]] int state_ref() const { return script_.state_ref; }

  void OnStart(game::field::FieldInstance& instance) override;
  void OnEnter(game::field::FieldInstance& instance, user::User& user,
               int32_t field_id) override;
  void OnLeave(game::field::FieldInstance& instance, uint32_t character_id,
               int32_t field_id) override;
  void OnMobDie(game::field::FieldInstance& instance,
                const game::field::InstanceMobDied& mob) override;
  void OnMobDamaged(game::field::FieldInstance& instance, uint32_t attacker,
                    int64_t damage) override;
  void OnEscortNode(game::field::FieldInstance& instance, uint32_t mob_id,
                    int32_t index, bool arrived) override;
  void OnItemDrop(game::field::FieldInstance& instance, user::User& user,
                  int32_t reactor_template_id, int32_t item_id) override;
  [[nodiscard]] bool HasPickUpHook() const override {
    return script_.has_pick_up_hook;
  }
  void OnPickUp(game::field::FieldInstance& instance, user::User& user,
                int32_t item_id, bool from_mob) override;
  void OnTimer(game::field::FieldInstance& instance,
               std::string_view name) override;
  void OnEnd(game::field::FieldInstance& instance,
             game::field::FieldInstanceEndReason reason) override;
  void OnEncounterEnd(game::field::FieldInstance& instance,
                      game::field::EncounterResult result) override;
  void OnDefenseEnd(game::field::FieldInstance& instance,
                    const game::field::InstanceDefenseEnded& defense) override;
  void OnStageEnter(game::field::FieldInstance& instance, user::User& user,
                    int32_t stage) override;
  void OnStageClear(game::field::FieldInstance& instance,
                    int32_t stage) override;
  void OnReactorHit(
      game::field::FieldInstance& instance,
      const game::field::InstanceReactorChanged& reactor) override;
  void OnReactorDestroy(
      game::field::FieldInstance& instance,
      const game::field::InstanceReactorChanged& reactor) override;
  void OnSignal(game::field::FieldInstance& instance,
                const game::field::PartyQuestSignal& signal) override;
  [[nodiscard]] bool HasReactorHooks() const override {
    return script_.HasHook(EventHook::kReactorHit) ||
           script_.HasHook(EventHook::kReactorDestroy);
  }
  [[nodiscard]] bool OnBanMap(game::field::FieldInstance& instance,
                              uint32_t character_id, int32_t mob_template_id,
                              int32_t field_id) override;
  [[nodiscard]] bool HasShooterHook() const override {
    return script_.HasHook(EventHook::kShooter);
  }
  void OnShooter(game::field::FieldInstance& instance, uint32_t character_id,
                 game::field::ShooterOutcome outcome) override;
  void OnFail(game::field::FieldInstance& instance,
              std::string_view reason) override;
  std::optional<std::string> ExitCheck(game::field::FieldInstance& instance,
                                       int32_t stage,
                                       uint32_t character_id) override;
  void OnLivesGone(game::field::FieldInstance& instance) override;

 private:
  void Call(game::field::FieldInstance& instance, std::string_view hook,
            user::User* user, std::span<const EventValue> args);

  ScriptEngine* engine_;
  EventScript script_;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_EVENT_SCRIPT_H_

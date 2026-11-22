#ifndef LONEMS_GAME_FIELD_ENCOUNTER_STAGED_HP_SINK_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_STAGED_HP_SINK_H_

#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/field/encounter/boss_stage_plan.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/hp_sink.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::field {

class StagedHpSink {
 public:
  bool BeginStage(const BossStagePlan& plan, size_t stage, int32_t field_id);

  [[nodiscard]] std::optional<size_t> stage() const { return stage_; }
  [[nodiscard]] const HpSink& sink() const { return sink_; }
  [[nodiscard]] uint32_t last_attacker() const { return sink_.last_attacker(); }

  HpSinkMember OnSpawn(const mob::Mob& mob, int32_t field_id);
  [[nodiscard]] int64_t AdjustSinkDamage(const mob::Mob& mob, int32_t field_id,
                                         int64_t amount,
                                         mob::MobDamageSource source) const;
  [[nodiscard]] bool OnDamaged(EncounterContext& context, const mob::Mob& mob,
                               int32_t field_id,
                               const mob::MobDamagedEvent& event) const;
  [[nodiscard]] bool OnHealed(const mob::Mob& mob, int32_t field_id,
                              int64_t healed) const;
  HpSinkMember OnDie(EncounterContext& context, const mob::Mob& mob,
                     int32_t field_id, const mob::MobDeathEvent& event);
  [[nodiscard]] bool Sync(EncounterContext& context, uint32_t attacker);
  [[nodiscard]] std::optional<uint32_t> TakePendingSync();

 private:
  HpSink sink_{HpSinkPolicy::kSyncFromParts};
  std::optional<size_t> stage_;
};

}  // namespace lonems::game::field

#endif

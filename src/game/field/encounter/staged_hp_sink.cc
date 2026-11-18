#include "game/field/encounter/staged_hp_sink.h"

#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/field/encounter/boss_stage_plan.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/hp_sink.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::field {

bool StagedHpSink::BeginStage(const BossStagePlan& plan, const size_t stage,
                              const int32_t field_id) {
  sink_.Reset();
  stage_.reset();
  if (stage >= plan.stage_count()) {
    return false;
  }
  sink_.set_field_id(field_id);
  sink_.set_last_stage_rewards(false);
  for (const BossStageLife& life : plan.StageLives(stage)) {
    if (!sink_.AddPart(life.template_id, 0, life.full_hp)) {
      sink_.Reset();
      return false;
    }
  }
  const BossStage& bar = plan.stage(stage);
  if (!sink_.AddStage(bar.bar, bar.bar_max_hp)) {
    sink_.Reset();
    return false;
  }
  stage_ = stage;
  return true;
}

HpSinkMember StagedHpSink::OnSpawn(const mob::Mob& mob,
                                   const int32_t field_id) {
  return sink_.OnSpawn(mob, field_id);
}

int64_t StagedHpSink::AdjustSinkDamage(
    const mob::Mob& mob, const int32_t field_id, const int64_t amount,
    const mob::MobDamageSource source) const {
  return sink_.AdjustSinkDamage(mob, field_id, amount, source);
}

bool StagedHpSink::OnDamaged(EncounterContext& context, const mob::Mob& mob,
                             const int32_t field_id,
                             const mob::MobDamagedEvent& event) const {
  return sink_.OnDamaged(context, mob, field_id, event);
}

bool StagedHpSink::OnHealed(const mob::Mob& mob, const int32_t field_id,
                            const int64_t healed) const {
  return sink_.OnHealed(mob, field_id, healed);
}

HpSinkMember StagedHpSink::OnDie(EncounterContext& context,
                                 const mob::Mob& mob, const int32_t field_id,
                                 const mob::MobDeathEvent& event) {
  return sink_.OnDie(context, mob, field_id, event);
}

bool StagedHpSink::Sync(EncounterContext& context, const uint32_t attacker) {
  return sink_.Sync(context, attacker);
}

std::optional<uint32_t> StagedHpSink::TakePendingSync() {
  return sink_.TakePendingSync();
}

}

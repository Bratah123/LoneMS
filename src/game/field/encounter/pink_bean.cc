#include "game/mob/behavior/pink_bean.h"

#include <array>
#include <cstdint>
#include <format>
#include <optional>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/hp_sink.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kTwilightOfGodsField = 270050100;
constexpr int32_t kPinkBeanTemple = 0;
constexpr int32_t kPinkBeanEveryMob = 0;

class PinkBeanEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    const wz::FieldReactor* spawn_reactor = FindFieldReactor(
        context.entry_field_id(), constants::kPinkBeanSpawnReactorName);
    if (spawn_reactor == nullptr) {
      FailStart(context, std::format("field {} has no {} reactor",
                                     context.entry_field_id(),
                                     constants::kPinkBeanSpawnReactorName));
      return;
    }
    for (const int32_t guardian : mob::kPinkBeanGuardians) {
      static_cast<void>(sink_.AddPart(guardian, 0, 0));
    }
    for (const int32_t stage : mob::kPinkBeanStages) {
      static_cast<void>(sink_.AddStage(stage, 0));
    }
    context.RemoveMobs(kPinkBeanTemple, kPinkBeanEveryMob,
                       mob::MobLeaveType::kRemove);
    context.SpawnMob(kPinkBeanTemple, mob::kPinkBeanSpawner, spawn_reactor->x,
                     spawn_reactor->y, mob::MobAppearType::kNormal);
    context.ShowTimeLeft(kPinkBeanTemple, std::nullopt);
  }

  void OnMobSpawn([[maybe_unused]] EncounterContext& context,
                  const mob::Mob& mob, const int32_t field_id) override {
    static_cast<void>(sink_.OnSpawn(mob, field_id));
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    static_cast<void>(sink_.OnDamaged(context, mob, field_id, event));
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (sink_.OnDie(context, mob, field_id, event) == HpSinkMember::kPart) {
      return;
    }
    const int32_t template_id = mob.template_id();
    if (template_id == mob::kPinkBeanLastStage) {
      context.RemoveMobs(field_id, mob::kPinkBeanCore, mob::MobLeaveType::kDie);
      return;
    }
    if (template_id != mob::kPinkBean) {
      return;
    }
    const std::array leftovers{
        EncounterLeftover{.field_id = field_id,
                          .template_id = kPinkBeanEveryMob,
                          .leave = mob::MobLeaveType::kRemove}};
    const std::array clocks{field_id};
    Clear(context, leftovers, clocks);
  }

 private:
  HpSink sink_{HpSinkPolicy::kForwardDealt};
};

}

LONEMS_ENCOUNTER(PinkBeanEncounter, kTwilightOfGodsField);

}

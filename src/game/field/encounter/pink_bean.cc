#include "game/mob/behavior/pink_bean.h"

#include <algorithm>
#include <cstdint>
#include <optional>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kTwilightOfGodsField = 270050100;
// The entry field, as encounter actions name it
constexpr int32_t kTemple = 0;
// RemoveMobs with no template takes every mob of the field
constexpr int32_t kEveryMob = 0;

// What a guardian loses comes off the live stage, the stages chain by revive
class PinkBeanEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    // The Map.wz statues stand before the fight, the spawner brings its own
    context.RemoveMobs(kTemple, kEveryMob, mob::MobLeaveType::kRemove);
    context.SpawnMob(kTemple, mob::kPinkBeanSpawner, constants::kPinkBeanSpawnX,
                     constants::kPinkBeanSpawnY, mob::MobAppearType::kNormal);
    context.ShowTimeLeft(kTemple, std::nullopt);
  }

  void OnMobSpawn([[maybe_unused]] EncounterContext& context,
                  const mob::Mob& mob, const int32_t field_id) override {
    if (std::ranges::contains(mob::kPinkBeanStages, mob.template_id())) {
      stage_ = mob.object_id();
      stage_field_ = field_id;
    }
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    [[maybe_unused]] const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (std::ranges::contains(mob::kPinkBeanGuardians, mob.template_id())) {
      ToStage(context, event.dealt, event.attacker);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    const int32_t template_id = mob.template_id();
    if (std::ranges::contains(mob::kPinkBeanGuardians, template_id)) {
      ToStage(context, event.dealt, event.last_hitter);
      return;
    }
    if (mob.object_id() == stage_) {
      stage_ = 0;
    }
    if (template_id == mob::kPinkBeanLastStage) {
      context.RemoveMobs(field_id, mob::kPinkBeanCore, mob::MobLeaveType::kDie);
      return;
    }
    if (template_id != mob::kPinkBean || finished_) {
      return;
    }
    finished_ = true;
    context.RemoveMobs(field_id, kEveryMob, mob::MobLeaveType::kRemove);
    context.DestroyClock(field_id);
    context.End(EncounterResult::kCleared);
  }

  bool AllowRevive([[maybe_unused]] EncounterContext& context,
                   [[maybe_unused]] const mob::Mob& dead,
                   [[maybe_unused]] const int32_t field_id,
                   [[maybe_unused]] const int32_t revive_template_id) override {
    return !finished_;
  }

 private:
  void ToStage(EncounterContext& context, const int64_t dealt,
               const uint32_t attacker) const {
    if (stage_ != 0 && dealt > 0) {
      context.DamageMob(stage_field_, stage_, dealt, attacker);
    }
  }

  ObjectId stage_ = 0;
  int32_t stage_field_ = 0;
  bool finished_ = false;
};

}  // namespace

LONEMS_ENCOUNTER(PinkBeanEncounter, kTwilightOfGodsField);

}  // namespace lonems::game::field

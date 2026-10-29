#include "game/mob/behavior/zakum.h"

#include <cstdint>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kZakumAltarField = 280030100;
// The entry field, as encounter actions name it
constexpr int32_t kAltar = 0;

// Body and arms rise together, the bodies chain by revive, the last one clears
class ZakumEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    // CMob::Init plays the screen tremble of appear -4 for 8800000 only
    context.SpawnMob(kAltar, mob::kZakumFirstBody, constants::kZakumSpawnX,
                     constants::kZakumSpawnY,
                     mob::MobAppearType::kTrembleRegen);
    for (const int32_t arm : mob::kZakumArms) {
      context.SpawnMob(kAltar, arm, constants::kZakumSpawnX,
                       constants::kZakumSpawnY, mob::MobAppearType::kRegen);
    }
    context.ShowTimeLeft(kAltar, EncounterNotice::kZakumTimer);
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                [[maybe_unused]] const mob::MobDeathEvent& event) override {
    if (mob.template_id() != mob::kZakumLastBody) {
      return;
    }
    for (const int32_t arm : mob::kZakumArms) {
      context.RemoveMobs(field_id, arm, mob::MobLeaveType::kRemove);
    }
    context.DestroyClock(field_id);
    context.End(EncounterResult::kCleared);
  }
};

}  // namespace

LONEMS_ENCOUNTER(ZakumEncounter, kZakumAltarField);

}  // namespace lonems::game::field

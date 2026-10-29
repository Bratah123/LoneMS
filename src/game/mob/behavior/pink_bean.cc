#include "game/mob/behavior/pink_bean.h"

#include <cstdint>

#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::mob {

namespace {

// The core takes no damage while a stage or a guardian still stands
class PinkBeanCoreBehavior final : public MobBehavior {
 public:
  using MobBehavior::MobBehavior;

  int64_t AdjustDamage([[maybe_unused]] const Mob& self,
                       MobBehaviorContext& context,
                       [[maybe_unused]] const uint32_t attacker,
                       const int64_t amount) override {
    const bool guarded = context.CountMobs(kPinkBeanStageSpawner) > 0 ||
                         context.CountMobs(kPinkBeanStages) > 0 ||
                         context.CountMobs(kPinkBeanGuardians) > 0;
    return guarded ? 0 : amount;
  }
};

}  // namespace

LONEMS_MOB_BEHAVIOR(PinkBeanCoreBehavior, kPinkBeanCore);

}  // namespace lonems::game::mob

#include "game/mob/behavior/pink_bean.h"

#include <cstdint>

#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::mob {

namespace {

class PinkBeanCoreBehavior final : public MobBehavior {
 public:
  using MobBehavior::MobBehavior;

  int64_t AdjustDamage([[maybe_unused]] const Mob& self,
                       MobBehaviorContext& context,
                       [[maybe_unused]] const uint32_t attacker,
                       const int64_t amount) override {
    return context.CountMobs(kPinkBeanCoreGuards) > 0 ? 0 : amount;
  }
};

}

LONEMS_MOB_BEHAVIOR(PinkBeanCoreBehavior, kPinkBeanCore);

}

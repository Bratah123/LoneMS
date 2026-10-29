#include "game/mob/behavior/zakum.h"

#include <cstdint>

#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::mob {

namespace {

// The body takes no damage while one of the eight arms lives
class ZakumBodyBehavior final : public MobBehavior {
 public:
  using MobBehavior::MobBehavior;

  int64_t AdjustDamage([[maybe_unused]] const Mob& self,
                       MobBehaviorContext& context,
                       [[maybe_unused]] const uint32_t attacker,
                       const int64_t amount) override {
    return context.CountMobs(kZakumArms) > 0 ? 0 : amount;
  }
};

}  // namespace

LONEMS_MOB_BEHAVIOR(ZakumBodyBehavior, kZakumFirstBody, kZakumSecondBody,
                    kZakumLastBody);

}  // namespace lonems::game::mob

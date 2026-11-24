#include <cstdint>

#include "game/constants/boss/poison_golem_constants.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::mob {

namespace {

class PoisonGolemBehavior final : public MobBehavior {
 public:
  using MobBehavior::MobBehavior;

  MobReviveChoice ChooseRevive(
      [[maybe_unused]] const Mob& self,
      [[maybe_unused]] MobBehaviorContext& context,
      [[maybe_unused]] const int32_t revive_template_id) override {
    return MobReviveChoice::kSuppress;
  }
};

}  // namespace

LONEMS_MOB_BEHAVIOR(PoisonGolemBehavior, constants::kSuperChargedPoisonGolem);

}  // namespace lonems::game::mob

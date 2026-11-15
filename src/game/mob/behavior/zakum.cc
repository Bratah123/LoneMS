#include "game/mob/behavior/zakum.h"

#include <cstdint>

#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::mob {

namespace {

class ZakumBodyBehavior final : public MobBehavior {
 public:
  using MobBehavior::MobBehavior;

  int64_t AdjustDamage(const Mob& self, MobBehaviorContext& context,
                       [[maybe_unused]] const uint32_t attacker,
                       const int64_t amount) override {
    const ZakumVariant* variant = FindZakumByBody(self.template_id());
    if (variant == nullptr) {
      return amount;
    }
    return context.CountMobs(variant->arms) > 0 ? 0 : amount;
  }
};

}  // namespace

LONEMS_MOB_BEHAVIOR(ZakumBodyBehavior, kEasyZakum.first_body,
                    kEasyZakum.second_body, kEasyZakum.last_body,
                    kNormalZakum.first_body, kNormalZakum.second_body,
                    kNormalZakum.last_body, kChaosZakum.first_body,
                    kChaosZakum.second_body, kChaosZakum.last_body);

}  // namespace lonems::game::mob

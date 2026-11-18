#include "game/mob/behavior/zakum.h"

#include <array>
#include <cstdint>

#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::mob {

namespace {

constexpr std::array kZakumVariants{&kEasyZakum, &kNormalZakum, &kChaosZakum};

const ZakumVariant* FindZakumVariantByBody(const int32_t template_id) {
  for (const ZakumVariant* variant : kZakumVariants) {
    if (template_id == variant->first_body ||
        template_id == variant->second_body ||
        template_id == variant->last_body) {
      return variant;
    }
  }
  return nullptr;
}

class ZakumBodyBehavior final : public MobBehavior {
 public:
  using MobBehavior::MobBehavior;

  int64_t AdjustDamage(const Mob& self, MobBehaviorContext& context,
                       [[maybe_unused]] const uint32_t attacker,
                       const int64_t amount) override {
    const ZakumVariant* variant = FindZakumVariantByBody(self.template_id());
    if (variant == nullptr) {
      return amount;
    }
    return context.CountMobs(variant->arms) > 0 ? 0 : amount;
  }
};

}

LONEMS_MOB_BEHAVIOR(ZakumBodyBehavior, kEasyZakum.first_body,
                    kEasyZakum.second_body, kEasyZakum.last_body,
                    kNormalZakum.first_body, kNormalZakum.second_body,
                    kNormalZakum.last_body, kChaosZakum.first_body,
                    kChaosZakum.second_body, kChaosZakum.last_body);

}

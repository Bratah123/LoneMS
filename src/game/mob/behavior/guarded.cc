#include "game/mob/behavior/guarded.h"

#include <algorithm>
#include <array>
#include <cstdint>

#include "game/mob/behavior/pink_bean.h"
#include "game/mob/behavior/zakum.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

constexpr std::array kGuardedMobs{
    GuardedMob{.guarded_template = kEasyZakum.first_body,
               .guards = kEasyZakum.arms},
    GuardedMob{.guarded_template = kEasyZakum.second_body,
               .guards = kEasyZakum.arms},
    GuardedMob{.guarded_template = kEasyZakum.last_body,
               .guards = kEasyZakum.arms},
    GuardedMob{.guarded_template = kNormalZakum.first_body,
               .guards = kNormalZakum.arms},
    GuardedMob{.guarded_template = kNormalZakum.second_body,
               .guards = kNormalZakum.arms},
    GuardedMob{.guarded_template = kNormalZakum.last_body,
               .guards = kNormalZakum.arms},
    GuardedMob{.guarded_template = kChaosZakum.first_body,
               .guards = kChaosZakum.arms},
    GuardedMob{.guarded_template = kChaosZakum.second_body,
               .guards = kChaosZakum.arms},
    GuardedMob{.guarded_template = kChaosZakum.last_body,
               .guards = kChaosZakum.arms},
    GuardedMob{.guarded_template = kPinkBeanCore,
               .guards = kPinkBeanCoreGuards},
};

[[maybe_unused]] const bool kGuardedMobBehaviorsRegistered = [] {
  for (const GuardedMob& guarded : kGuardedMobs) {
    RegisterMobBehavior(guarded.guarded_template,
                        &MakeMobBehavior<GuardedMobBehavior>,
                        "GuardedMobBehavior");
  }
  return true;
}();

}

const GuardedMob* FindGuardedMob(const int32_t template_id) {
  const auto found = std::ranges::find(kGuardedMobs, template_id,
                                       &GuardedMob::guarded_template);
  return found == kGuardedMobs.end() ? nullptr : &*found;
}

GuardedMobBehavior::GuardedMobBehavior(const wz::MobTemplate& mob_template)
    : MobBehavior(mob_template),
      guarded_(FindGuardedMob(mob_template.template_id())) {}

int64_t GuardedMobBehavior::AdjustDamage(
    [[maybe_unused]] const Mob& self, MobBehaviorContext& context,
    [[maybe_unused]] const uint32_t attacker, const int64_t amount) {
  if (guarded_ == nullptr) {
    return amount;
  }
  return context.CountMobs(guarded_->guards) > 0 ? 0 : amount;
}

}

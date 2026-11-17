#ifndef LONEMS_GAME_MOB_BEHAVIOR_GUARDED_H_
#define LONEMS_GAME_MOB_BEHAVIOR_GUARDED_H_

#include <cstdint>
#include <span>

#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

struct GuardedMob {
  int32_t guarded_template = 0;
  std::span<const int32_t> guards;
};

[[nodiscard]] const GuardedMob* FindGuardedMob(int32_t template_id);

class GuardedMobBehavior final : public MobBehavior {
 public:
  explicit GuardedMobBehavior(const wz::MobTemplate& mob_template);

  int64_t AdjustDamage(const Mob& self, MobBehaviorContext& context,
                       uint32_t attacker, int64_t amount) override;

 private:
  const GuardedMob* guarded_;
};

}

#endif

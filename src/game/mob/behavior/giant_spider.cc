#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/mob/behavior/the_seed_guardians.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "util/log.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

// MobSkill.img 214 level 2, the cocoon's hatch into Spiderlings (201 level 96)
constexpr int32_t kCocoonHatchLevel = 2;
constexpr int32_t kCocoonSpiderling = 9309202;
// The cocoons hatch only while fewer Spiderlings than this live on the floor
constexpr size_t kMaxFloorSpiderlings = 30;

// The server times 214, which it cannot command, then commands the summon
class SpiderlingCocoonBehavior final : public MobBehavior {
 public:
  explicit SpiderlingCocoonBehavior(const wz::MobTemplate& mob_template)
      : MobBehavior(mob_template),
        hatch_(FindCastingBar(mob_template, kCocoonHatchLevel)) {}

  void OnSpawn([[maybe_unused]] const Mob& self,
               MobBehaviorContext& context) override {
    if (!hatch_.has_value() || !hatch_->bar().succeed_slot.has_value()) {
      return;
    }
    hatch_->Begin(context.now());
    WakeAt(hatch_->due());
  }

  void OnUpdate(const Mob& self, MobBehaviorContext& context) override {
    if (!hatch_.has_value()) {
      return;
    }
    if (hatch_->Advance(context.now(), self.hp_percent()) !=
        CastingBarStep::kSucceeded) {
      WakeAt(hatch_->due());
      return;
    }
    const auto slot = hatch_->bar().succeed_slot;
    if (!slot.has_value()) {
      return;
    }
    if (context.CountMobs(kCocoonSpiderling) >= kMaxFloorSpiderlings) {
      util::LogDebug("[TheSeed] cocoon {} stays shut: {} Spiderlings live",
                     self.object_id(), kMaxFloorSpiderlings);
      return;
    }
    static_cast<void>(context.CommandSkill(*slot));
  }

 private:
  std::optional<CastingBarCycle> hatch_;
};

}  // namespace

LONEMS_MOB_BEHAVIOR(SpiderlingCocoonBehavior, kTheSeedSpiderlingCocoon);

}  // namespace lonems::game::mob

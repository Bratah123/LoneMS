#include <cstdint>
#include <optional>

#include "game/mob/behavior/the_seed_guardians.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_stat_flag.h"
#include "util/log.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

// MobSkill.img 214 level 1: Dorothy's illusion oils him, then 216 (one-hit)
constexpr int32_t kWoodmanOilingLevel = 1;

class TinWoodmanBehavior final : public MobBehavior {
 public:
  explicit TinWoodmanBehavior(const wz::MobTemplate& mob_template)
      : MobBehavior(mob_template),
        oiling_(FindCastingBar(mob_template, kWoodmanOilingLevel)) {}

  void OnSpawn([[maybe_unused]] const Mob& self,
               MobBehaviorContext& context) override {
    if (!oiling_.has_value() || !oiling_->bar().succeed_slot.has_value()) {
      return;
    }
    oiling_->Rest(context.now());
    WakeAt(oiling_->due());
  }

  void OnUpdate(const Mob& self, MobBehaviorContext& context) override {
    if (!oiling_.has_value()) {
      return;
    }
    switch (oiling_->Advance(context.now(), self.hp_percent())) {
      case CastingBarStep::kStarted:
        StartOiling(self, context);
        break;
      case CastingBarStep::kSucceeded:
        if (const auto slot = oiling_->bar().succeed_slot; slot.has_value()) {
          util::LogInfo("[TheSeed] Tin Woodman {} is oiled", self.object_id());
          static_cast<void>(context.CommandSkill(*slot));
        }
        break;
      case CastingBarStep::kNone:
        break;
    }
    WakeAt(oiling_->due());
  }

  void OnDamaged(const Mob& self, MobBehaviorContext& context,
                 const MobDamagedEvent& event) override {
    if (oiling_.has_value() &&
        oiling_->TakeDamage(event.dealt, self.max_hp(), context.now())) {
      Stopped(self, oiling_->due());
    }
  }

  void OnStatusChanged(const Mob& self, MobBehaviorContext& context,
                       const MobStatFlags& set,
                       [[maybe_unused]] const MobStatFlags& reset) override {
    if (oiling_.has_value() && oiling_->TakeStatus(set, context.now())) {
      Stopped(self, oiling_->due());
    }
  }

 private:
  // He retreats to the far mobTeleport point to be oiled
  static void StartOiling(const Mob& self, MobBehaviorContext& context) {
    util::LogInfo("[TheSeed] Tin Woodman {} starts oiling", self.object_id());
    const std::optional<int32_t> point =
        FarthestMobTeleportPoint(context.field_id(), self.x(), self.y());
    if (point.has_value()) {
      static_cast<void>(context.TeleportToMapPoint(*point));
    }
  }

  void Stopped(const Mob& self, const MobStatClock::time_point due) {
    util::LogInfo("[TheSeed] Tin Woodman {}: the oiling was stopped",
                  self.object_id());
    WakeAt(due);
  }

  std::optional<CastingBarCycle> oiling_;
};

}  // namespace

LONEMS_MOB_BEHAVIOR(TinWoodmanBehavior, kTheSeedTinWoodman);

}  // namespace lonems::game::mob

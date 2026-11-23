#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/mob/behavior/the_seed_guardians.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "util/log.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {

namespace {

// Each run away is one courage potion, the next info/buff tier
constexpr size_t kLionPotionsPerRun = 1;
// Spamming the amplifier would keep him at no courage for the whole fight
constexpr MobStatClock::duration kFearAmplifierCooldown =
    std::chrono::seconds(60);

[[nodiscard]] std::optional<uint8_t> FindLionRunSlot(
    const wz::MobTemplate& mob_template) {
  const std::span<const wz::MobSkillInfo> skills = mob_template.skills();
  const size_t count = std::min(skills.size(), constants::kMaxMobSkillSlots);
  for (size_t index = 0; index < count; ++index) {
    if (skills[index].skill == MobSkillIdValue(MobSkillId::kTeleport)) {
      return static_cast<uint8_t>(index);
    }
  }
  return std::nullopt;
}

// The courage meter: 0 is the WZ attacks, n is info/buff/<n - 1> fixedDamR
class CowardlyLionBehavior final : public MobBehavior {
 public:
  explicit CowardlyLionBehavior(const wz::MobTemplate& mob_template)
      : MobBehavior(mob_template),
        tier_count_(ReadGuardianBuffTiers(mob_template, tiers_)),
        run_slot_(FindLionRunSlot(mob_template)) {
    const wz::MobSkillLevelData* teleport =
        FindOwnSkillLevel(mob_template, MobSkillIdValue(MobSkillId::kTeleport));
    if (teleport != nullptr && teleport->GetInterval() > 0) {
      run_interval_ = std::chrono::seconds(teleport->GetInterval());
    }
  }

  void OnSpawn([[maybe_unused]] const Mob& self,
               MobBehaviorContext& context) override {
    if (run_interval_.has_value() && tier_count_ > 0) {
      WakeAt(context.now() + *run_interval_);
    }
  }

  void OnUpdate(const Mob& self, MobBehaviorContext& context) override {
    const std::optional<MobStatClock::duration> interval = run_interval_;
    if (!interval.has_value()) {
      return;
    }
    const std::optional<int32_t> point =
        FarthestMobTeleportPoint(context.field_id(), self.x(), self.y());
    if (point.has_value()) {
      static_cast<void>(context.TeleportToMapPoint(*point));
    }
    SetCourage(self, context,
               std::min(courage_ + kLionPotionsPerRun, tier_count_));
    WakeAt(context.now() + *interval);
  }

  std::optional<MobSkillCommand> PickNextSkill(
      const Mob& self, MobBehaviorContext& context,
      const MobSkillPickContext& pick) override {
    if (!run_slot_.has_value()) {
      return WzPickNextSkill(self, context, pick);
    }
    MobSkillPickContext without_run = pick;
    without_run.allowed.reset(*run_slot_);
    return WzPickNextSkill(self, context, without_run);
  }

  void OnSignal(const Mob& self, MobBehaviorContext& context,
                const int32_t signal,
                [[maybe_unused]] const int64_t value) override {
    if (signal != kFearAmplifierSignal) {
      return;
    }
    const MobStatClock::time_point now = context.now();
    if (now < next_fear_) {
      util::LogDebug("[TheSeed] Cowardly Lion {}: the amplifier is cooling",
                     self.object_id());
      return;
    }
    next_fear_ = now + kFearAmplifierCooldown;
    SetCourage(self, context, 0);
  }

 private:
  void SetCourage(const Mob& self, MobBehaviorContext& context,
                  const size_t courage) {
    if (courage == courage_) {
      return;
    }
    courage_ = courage;
    util::LogInfo("[TheSeed] Cowardly Lion {} courage {} / {}",
                  self.object_id(), courage_, tier_count_);
    if (courage_ == 0) {
      MobStatFlags flags;
      flags.Set(MobStatFlag::kFixDamRBuff);
      static_cast<void>(context.ResetMobStats(self.object_id(), flags));
      return;
    }
    const std::array entries{
        MakeGuardianFixDamR(tiers_[courage_ - 1].fixed_dam_r)};
    static_cast<void>(context.SetMobStats(self.object_id(), entries));
  }

  GuardianBuffTiers tiers_{};
  size_t tier_count_ = 0;
  size_t courage_ = 0;
  std::optional<uint8_t> run_slot_;
  std::optional<MobStatClock::duration> run_interval_;
  MobStatClock::time_point next_fear_;
};

}  // namespace

LONEMS_MOB_BEHAVIOR(CowardlyLionBehavior, kTheSeedCowardlyLion);

}  // namespace lonems::game::mob

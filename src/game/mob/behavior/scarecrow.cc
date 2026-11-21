#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/mob/behavior/the_seed_guardians.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {

namespace {

// Mob.wz info/mobZone/1 sits far above him: only the zone's out rates apply
constexpr int32_t kScarecrowCalmZone = 1;
// info/mobZone/2 is around him: MobZoneInfo.img autoDec in 2000 burns users
constexpr int32_t kScarecrowAngryZone = 2;
// How often he checks the fire when no tier names a selfDotTime
constexpr MobStatClock::duration kScarecrowFireCheck = std::chrono::seconds(1);
// The clones he leaves at the other mobTeleport points each time he moves
constexpr size_t kScarecrowClonesPerMove = 2;

// The info/buff addRect fire (map coordinates) lights him. Burns leave 1 HP
class ScarecrowBehavior final : public MobBehavior {
 public:
  explicit ScarecrowBehavior(const wz::MobTemplate& mob_template)
      : MobBehavior(mob_template),
        tier_count_(ReadGuardianBuffTiers(mob_template, tiers_)),
        move_(FindOwnSkillLevel(mob_template,
                                MobSkillIdValue(MobSkillId::kTeleport))) {}

  void OnSpawn([[maybe_unused]] const Mob& self,
               MobBehaviorContext& context) override {
    static_cast<void>(context.SetZone(kScarecrowCalmZone));
    const MobStatClock::time_point now = context.now();
    if (move_ != nullptr && move_->GetInterval() > 0) {
      next_move_ = now + std::chrono::seconds(move_->GetInterval());
    }
    WakeAt(std::min(now + Tick(), next_move_));
  }

  void OnDamaged([[maybe_unused]] const Mob& self,
                 [[maybe_unused]] MobBehaviorContext& context,
                 const MobDamagedEvent& event) override {
    if (event.attacker != 0 && event.source != MobDamageSource::kBehavior) {
      last_attacker_ = event.attacker;
    }
  }

  void OnUpdate(const Mob& self, MobBehaviorContext& context) override {
    const MobStatClock::time_point now = context.now();
    if (tier_count_ > 0) {
      UpdateFire(self, context, now);
    }
    if (move_ != nullptr && now >= next_move_) {
      next_move_ = now + std::chrono::seconds(move_->GetInterval());
      Move(self, context);
    }
    WakeAt(std::min(now + Tick(), next_move_));
  }

 private:
  [[nodiscard]] MobStatClock::duration Tick() const {
    const int32_t ms =
        tier_count_ > 0 ? tiers_[CurrentTier()].self_dot_time_ms : 0;
    return ms > 0 ? std::chrono::milliseconds(ms) : kScarecrowFireCheck;
  }

  [[nodiscard]] size_t CurrentTier() const { return tier_ > 0 ? tier_ - 1 : 0; }

  void UpdateFire(const Mob& self, MobBehaviorContext& context,
                  const MobStatClock::time_point now) {
    const GuardianBuffTier& fire = tiers_[CurrentTier()];
    const bool in_fire =
        fire.has_rect && fire.rect.Contains(self.x(), self.y());
    if (in_fire && now >= next_rise_ && tier_ < tier_count_) {
      if (tier_ == 0) {
        static_cast<void>(context.SetZone(kScarecrowAngryZone));
      }
      ++tier_;
      const GuardianBuffTier& lit = tiers_[CurrentTier()];
      next_rise_ = now + std::chrono::milliseconds(lit.add_rect_time_ms);
      const std::array entries{MakeGuardianFixDamR(lit.fixed_dam_r)};
      static_cast<void>(context.SetMobStats(self.object_id(), entries));
      util::LogInfo("[TheSeed] Scarecrow {} burns at tier {} / {}",
                    self.object_id(), tier_, tier_count_);
    }
    const GuardianBuffTier& burn = tiers_[CurrentTier()];
    const int64_t amount = std::min(burn.self_dot, self.hp() - 1);
    if (tier_ > 0 && amount > 0) {
      static_cast<void>(
          context.DamageMob(self.object_id(), amount, last_attacker_));
    }
  }

  // MobSkill.img 170 level 23 names the clone (w) and its appear effect
  void Move(const Mob& self, MobBehaviorContext& context) const {
    const std::span<const wz::MobTeleportPoint> points =
        MobTeleportPointsOf(context.field_id());
    util::Rng* rng = context.rng();
    if (points.empty() || rng == nullptr) {
      return;
    }
    const auto last = static_cast<int32_t>(points.size()) - 1;
    const auto target = static_cast<size_t>(rng->NextInt(0, last));
    static_cast<void>(context.TeleportToMapPoint(static_cast<int32_t>(target)));
    if (move_->w <= 0 || context.CountMobs(move_->w) > 0) {
      return;
    }
    size_t spawned = 0;
    for (size_t index = 0;
         index < points.size() && spawned < kScarecrowClonesPerMove; ++index) {
      if (index == target) {
        continue;
      }
      static_cast<void>(context.SpawnMob(
          move_->w, points[index].x, points[index].y,
          static_cast<MobAppearType>(move_->summon_effect), true));
      ++spawned;
    }
    util::LogDebug("[TheSeed] Scarecrow {} moves to point {}, {} clones",
                   self.object_id(), target, spawned);
  }

  GuardianBuffTiers tiers_{};
  size_t tier_count_ = 0;
  const wz::MobSkillLevelData* move_ = nullptr;
  // 0 until he first enters the fire, then 1 + the info/buff tier
  size_t tier_ = 0;
  uint32_t last_attacker_ = 0;
  MobStatClock::time_point next_rise_;
  MobStatClock::time_point next_move_ = MobStatClock::time_point::max();
};

}  // namespace

LONEMS_MOB_BEHAVIOR(ScarecrowBehavior, kTheSeedScarecrow);

}  // namespace lonems::game::mob

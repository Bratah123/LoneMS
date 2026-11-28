#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/field/encounter/obtacle_atom_rain.h"
#include "game/mob/behavior/the_seed_guardians.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_casting_bar.h"
#include "game/mob/mob_stat_flag.h"
#include "net/packets/field/field_packet.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/effect_art_info.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {

namespace {

// Mob.wz info/mobZone/1, her barrier: MobZoneInfo.img damage and potions 10 %
constexpr int32_t kDorothyBarrierZone = 1;
// MobSkill.img 214 level 3: a charge into 176 level 14, or meteors when cut
constexpr int32_t kDorothyChargeLevel = 3;
// Her illusion and mirror charge at 214 level 6: level 3 with no hp gate
constexpr int32_t kDorothyCopyChargeLevel = 6;

struct DorothyMeteor {
  uint32_t type = 0;
  uint32_t damage_r = 0;
};

// BasicEff.img/ObtacleAtom 42-44, small to large, at 30 / 40 / 70 % max HP
constexpr std::array kDorothyMeteors{DorothyMeteor{.type = 42, .damage_r = 30},
                                     DorothyMeteor{.type = 43, .damage_r = 40},
                                     DorothyMeteor{.type = 44, .damage_r = 70}};
constexpr size_t kDorothyMeteorsPerWave = 6;
// The Magnus stones' fall speed and factor
constexpr int32_t kDorothyMeteorSpeed = 300;
constexpr int32_t kDorothyMeteorSpeedFactor = 1;
// Straight down, as the Magnus stones fall
constexpr uint32_t kDorothyMeteorAngle = 0;

// 215 and 214 are not commanded, so the server runs her meteors and charge
class DorothyBehavior final : public MobBehavior {
 public:
  explicit DorothyBehavior(const wz::MobTemplate& mob_template)
      : MobBehavior(mob_template),
        meteor_skill_(FindOwnSkillLevel(mob_template, kObstacleAttackSkill)),
        charge_(FindCastingBar(mob_template,
                               mob_template.template_id() == kTheSeedDorothy
                                   ? kDorothyChargeLevel
                                   : kDorothyCopyChargeLevel)) {}

  void OnSpawn(const Mob& self, MobBehaviorContext& context) override {
    if (self.mob_template().has_mob_zone()) {
      static_cast<void>(context.SetZone(kDorothyBarrierZone));
    }
    const MobStatClock::time_point now = context.now();
    if (meteor_skill_ != nullptr && meteor_skill_->GetInterval() > 0) {
      next_meteors_ = now + std::chrono::seconds(meteor_skill_->GetInterval());
    }
    if (charge_.has_value()) {
      charge_->Rest(now);
    }
    WakeAt(NextWake());
  }

  void OnUpdate(const Mob& self, MobBehaviorContext& context) override {
    const MobStatClock::time_point now = context.now();
    if (meteor_skill_ != nullptr && now >= next_meteors_) {
      next_meteors_ = now + std::chrono::seconds(meteor_skill_->GetInterval());
      const int32_t hp_below = meteor_skill_->GetHpBelow();
      if (hp_below == 0 || std::cmp_less_equal(self.hp_percent(), hp_below)) {
        RainMeteors(self, context);
      }
    }
    if (charge_.has_value()) {
      switch (charge_->Advance(now, self.hp_percent())) {
        case CastingBarStep::kStarted:
          util::LogInfo("[TheSeed] Dorothy {} charges", self.object_id());
          static_cast<void>(context.StartCastingBar(charge_->bar().slot));
          break;
        case CastingBarStep::kSucceeded:
          static_cast<void>(
              context.EndCastingBar(true, SucceedFollowUpOf(charge_->bar())));
          break;
        case CastingBarStep::kNone:
          break;
      }
    }
    WakeAt(NextWake());
  }

  void OnDamaged(const Mob& self, MobBehaviorContext& context,
                 const MobDamagedEvent& event) override {
    if (charge_.has_value() &&
        charge_->TakeDamage(event.dealt, self.max_hp(), context.now())) {
      ChargeCut(self, context);
    }
  }

  void OnStatusChanged(const Mob& self, MobBehaviorContext& context,
                       const MobStatFlags& set,
                       [[maybe_unused]] const MobStatFlags& reset) override {
    if (charge_.has_value() && charge_->TakeStatus(set, context.now())) {
      ChargeCut(self, context);
    }
  }

 private:
  void ChargeCut(const Mob& self, MobBehaviorContext& context) {
    util::LogInfo("[TheSeed] Dorothy {}: the charge was cut", self.object_id());
    static_cast<void>(context.EndCastingBar(false, MobCastingFollowUp{}));
    RainMeteors(self, context);
    WakeAt(NextWake());
  }

  [[nodiscard]] MobStatClock::time_point NextWake() const {
    return std::min(next_meteors_, charge_.has_value()
                                       ? charge_->due()
                                       : MobStatClock::time_point::max());
  }

  // The 215 level's time spreads the wave, falling from the VR top
  void RainMeteors(const Mob& self, MobBehaviorContext& context) const {
    const wz::FieldTemplate* field =
        wz::FieldInfo::Get().GetField(context.field_id());
    util::Rng* rng = context.rng();
    if (field == nullptr || rng == nullptr || meteor_skill_ == nullptr) {
      return;
    }
    const std::optional<field::ObtacleAtomRainFloor> floor =
        field::ObtacleAtomRain::FindFloor(*field);
    if (!floor.has_value() || field->vr_top() >= floor->y) {
      return;
    }
    const auto spread_ms = static_cast<int32_t>(std::max<int64_t>(
        1, std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::seconds(meteor_skill_->time))
               .count()));
    const auto last_kind = static_cast<int32_t>(kDorothyMeteors.size()) - 1;
    std::array<net::packets::field::ObtacleAtomInfo, kMaxMobActionObstacleAtoms>
        atoms{};
    size_t queued = 0;
    size_t batch = 0;
    for (size_t index = 0; index < kDorothyMeteorsPerWave; ++index) {
      const DorothyMeteor& meteor =
          kDorothyMeteors[static_cast<size_t>(rng->NextInt(0, last_kind))];
      const std::optional<wz::EffectArtSize> art =
          wz::EffectArtInfo::Get().GetObtacleAtomSize(meteor.type);
      if (!art.has_value() || art->width <= 0) {
        continue;
      }
      atoms[batch++] = net::packets::field::ObtacleAtomInfo{
          .type = meteor.type,
          .x = rng->NextInt(floor->left, floor->right),
          .y = field->vr_top(),
          .speed = kDorothyMeteorSpeed,
          .speed_factor = kDorothyMeteorSpeedFactor,
          .radius = static_cast<uint32_t>(std::max(1, art->width / 2)),
          .damage_r = meteor.damage_r,
          .delay_ms = static_cast<uint32_t>(rng->NextInt(0, spread_ms - 1)),
          .distance = static_cast<uint32_t>(floor->y - field->vr_top()),
          .angle = kDorothyMeteorAngle};
      if (batch == atoms.size()) {
        queued += context.CreateObstacleAtoms(atoms) ? batch : 0;
        batch = 0;
      }
    }
    if (batch > 0) {
      queued += context.CreateObstacleAtoms(std::span(atoms).first(batch))
                    ? batch
                    : 0;
    }
    util::LogDebug("[TheSeed] Dorothy {} rains {} meteors", self.object_id(),
                   queued);
  }

  const wz::MobSkillLevelData* meteor_skill_ = nullptr;
  std::optional<CastingBarCycle> charge_;
  MobStatClock::time_point next_meteors_ = MobStatClock::time_point::max();
};

}  // namespace

LONEMS_MOB_BEHAVIOR(DorothyBehavior, kTheSeedDorothy, kTheSeedDorothyIllusion,
                    kTheSeedDorothyMirror);

}  // namespace lonems::game::mob

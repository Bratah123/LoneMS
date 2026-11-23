#include <cstdint>
#include <optional>

#include "game/constants/boss/giant_boss_constants.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::mob {
namespace {

constexpr uint8_t kContinuousVeilprey = 89;

class GiantBossShoulder final : public MobBehavior {
 public:
  explicit GiantBossShoulder(const wz::MobTemplate& mob_template)
      : MobBehavior(mob_template),
        exchange_slot_(RequireSkillSlot(
            MobSkillId::kSummon2, constants::kGiantBossExchangeSummonLevel)),
        continuous_slot_(
            RequireSkillSlot(MobSkillId::kSummon2, kContinuousVeilprey)) {}

  std::optional<MobSkillCommand> PickNextSkill(
      const Mob& self, MobBehaviorContext& context,
      const MobSkillPickContext& pick) override {
    if (!exchange_slot_ || !continuous_slot_ ||
        self.skill_state().used_once(*exchange_slot_)) {
      MobSkillPickContext with_continuous = pick;
      with_continuous.scripted = true;
      return WzPickNextSkill(self, context, with_continuous);
    }
    MobSkillPickContext first = pick;
    first.allowed.reset();
    first.allowed.set(*exchange_slot_, pick.allowed.test(*exchange_slot_));
    if (const auto exchange = WzPickNextSkill(self, context, first)) {
      return exchange;
    }
    MobSkillPickContext other = pick;
    other.allowed.reset(*exchange_slot_);
    other.allowed.reset(*continuous_slot_);
    return WzPickNextSkill(self, context, other);
  }

 private:
  std::optional<uint8_t> exchange_slot_;
  std::optional<uint8_t> continuous_slot_;
};

}  // namespace

LONEMS_MOB_BEHAVIOR(GiantBossShoulder, 9390610, 9390611);

}  // namespace lonems::game::mob

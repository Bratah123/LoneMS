#include <cstddef>
#include <cstdint>
#include <span>

#include "game/constants/boss/boss_constants.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {

namespace {

class BlackBeanBehavior final : public MobBehavior {
 public:
  using MobBehavior::MobBehavior;

  void OnAttackHitUser(const Mob& self, MobBehaviorContext& context,
                       const MobAttackHit& hit) override {
    const std::span<const wz::MobAttackInfo> attacks =
        self.mob_template().attacks();
    if (hit.attack_index < 0 ||
        static_cast<size_t>(hit.attack_index) >= attacks.size()) {
      return;
    }
    const wz::MobAttackInfo& attack =
        attacks[static_cast<size_t>(hit.attack_index)];
    if (attack.disease != constants::kBlackBeanAttackDisease) {
      WzOnAttackHitUser(self, context, hit);
      return;
    }
    // 218's y / z names the disease it lands as (218/2 the 173/4 tornado)
    const wz::MobSkillLevelData* data =
        wz::SkillInfo::Get().GetMobSkillLevelData(attack.disease, attack.level);
    if (data == nullptr || GetUsableDiseaseLevel(data->y, data->z) == nullptr) {
      return;
    }
    static_cast<void>(context.ApplyUserDisease(
        MobUserSelector::Character(hit.character_id), data->y, data->z));
  }
};

}  // namespace

LONEMS_MOB_BEHAVIOR(BlackBeanBehavior, constants::kBlackBean);

}  // namespace lonems::game::mob

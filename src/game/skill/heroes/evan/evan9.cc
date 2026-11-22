#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/character/character_stat.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/summoned_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/heroes/evan/evan.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kEvan9MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kEvan9HeroWill) { CureMobDiseases(user); }

// Its text: a prop roll stuns a normal target for time s
LONEMS_ATTACK_HANDLER(SkillId::kEvan9Illusion) {
  StunHitMobs(user, result, request.skill_id, skill.prop(), skill.time());
}

LONEMS_ATTACK_HANDLER(SkillId::kEvan9FlameWheel) {
  BurnHitMobs(user, result,
              SkillBurn{.skill_id = request.skill_id,
                        .lines = std::max(skill.attack_count(), 1),
                        .dot = skill.dot(),
                        .interval_seconds = skill.dot_interval(),
                        .time_seconds = skill.dot_time(),
                        .max_super_pos = 0});
}

// CanReceivePartySkill keeps the party copy to hero classes
LONEMS_SKILL_HANDLER(SkillId::kEvan9HeroicMemories) {
  ApplyEpicAdventure(user, skill, level);
}

// Its Skill.wz summon node has no fly or move action, yet it follows Evan
LONEMS_SUMMONED_TYPE(SkillId::kEvan9SummonOnyxDragon,
                     summoned::MoveAbility::kFly,
                     summoned::AssistType::kAttack);

int32_t GetOnyxDragonAsrR(const user::User& user) {
  const field::Field* field = user.field();
  constexpr int32_t kOnyxDragon = SkillIdValue(SkillId::kEvan9SummonOnyxDragon);
  if (field == nullptr ||
      !job::IsEvanJob(user.character_data().character_stat().job) ||
      field->summoned_pool().FindOwned(user.character_id(), kOnyxDragon) ==
          nullptr) {
    return 0;
  }
  return LearnedValue(user, SkillId::kEvan9SummonOnyxDragon,
                      &wz::SkillLevelData::asr_r);
}

LONEMS_SKILL_BUFF(SkillId::kEvan9FrenziedSoul,
                  {stat::CharacterTemporaryStat::kIndieDamR,
                   wz::SkillField::kIndieDamR})

}  // namespace lonems::game::skill

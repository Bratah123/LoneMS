#include <algorithm>
#include <cstdint>
#include <span>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/sengoku/hayato/hayato.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

}  // namespace

// GetWillowDodgeIconCount shows 392 n / damR icons: damR per dodge, x most
LONEMS_SKILL_EVENT(SkillId::kHayato3WillowDodge, SkillEvent::kMobHitMissed) {
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || user.dead() ||
      event.mob_hit_missed.damage != kEvadedHitDamage ||
      !job::IsHayatoJob(user.character_data().character_stat().job)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.dam_r() <= 0 || data.x() <= 0 ||
      !RollSkillProp(*field, data.prop())) {
    return;
  }
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kWillowDodge);
  const int32_t stacks = held != nullptr && held->reason == skill.skill_id()
                             ? held->value / data.dam_r()
                             : 0;
  const stat::TemporaryStatEntry boost =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kWillowDodge,
                             std::min(stacks + 1, data.x()) * data.dam_r(),
                             skill, level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&boost, 1));
}

LONEMS_SKILL_EVENT(SkillId::kHayato3MercilessBlade,
                   SkillEvent::kAttackResolved) {
  if (user.skills()
          .GetLearnedSkill(SkillIdValue(SkillId::kHayato4Bloodletter))
          .learned()) {
    return;
  }
  BleedHitMobs(user, skill, level, event.attack_resolved);
}

// Its text: a critical hit has a prop % chance to heal x % of max HP
LONEMS_SKILL_EVENT(SkillId::kHayato3WarriorHeart, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const field::Field* field = user.field();
  if (level <= 0 || result == nullptr || field == nullptr || user.dead() ||
      !job::IsHayatoJob(user.character_data().character_stat().job) ||
      std::ranges::none_of(result->target_list(),
                           &combat::AttackTargetResult::critical)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (!RollSkillProp(*field, data.prop())) {
    return;
  }
  const int64_t heal =
      int64_t{user.stat().basic_stat().mhp} * data.x() / util::kPercent;
  if (heal > 0) {
    user.stat().IncHp(util::ClampToInt32(heal));
  }
}

}  // namespace lonems::game::skill

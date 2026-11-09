#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/sengoku/hayato/hayato.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// The client sends CP 230 for a held stance, so a CP 229 is a stray one
LONEMS_SKILL_USE_GATE(SkillId::kHayatoBattoujutsuStance) {
  if (HasStance(user)) {
    return std::string_view("the stance is already held");
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kHayatoBattoujutsuStance) {
  ApplyBattoujutsuStance(user, skill, level);
}

// Its text: a prop % stun for time s, at 41110008's prop once learned
LONEMS_SKILL_EVENT(SkillId::kHayatoBattoujutsuStance,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || attack.result == nullptr || user.dead() ||
      attack.skill_id == SkillIdValue(SkillId::kHayato4Counterattack) ||
      GetStanceSkill(user) != skill.skill_id() ||
      !IsHayatoJob(user.character_data().character_stat().job)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::LearnedSkill soul =
      user.GetLearnedSkill(SkillIdValue(SkillId::kHayato3BattoujutsuSoul));
  const int32_t prop = soul.learned() ? soul.data().prop() : data.prop();
  if (prop <= 0 || data.time() <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = skill.skill_id(),
      .expire = field::FieldClock::now() + std::chrono::seconds(data.time())};
  SetHitMobStatus(user, *attack.result, std::span(&stun, 1), prop, false);
}

}  // namespace lonems::game::skill

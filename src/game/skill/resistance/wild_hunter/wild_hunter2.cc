#include <algorithm>
#include <array>
#include <chrono>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

}  // namespace

// is_magnum_required 0xCDA6B0 spends no bolt while SoulArrow holds 33101003
LONEMS_SKILL_BUFF(SkillId::kWildHunter2SoulArrowCrossbow,
                  {CharacterTemporaryStat::kSoulArrow, wz::SkillField::kX},
                  {CharacterTemporaryStat::kIndiePAD,
                   wz::SkillField::kIndiePad})

LONEMS_SKILL_HANDLER(SkillId::kWildHunter2CrossbowBooster) {
  ApplyWeaponBooster(user, skill, level);
}

// The total PAD reads HowlingAttackDamage, MMP / DamageForMvP the other three
LONEMS_SKILL_BUFF(SkillId::kWildHunter2CallOfTheWild,
                  {CharacterTemporaryStat::kHowlingAttackDamage,
                   wz::SkillField::kZ},
                  {CharacterTemporaryStat::kHowlingDefence, wz::SkillField::kX},
                  {CharacterTemporaryStat::kHowlingEvasion, wz::SkillField::kX},
                  {CharacterTemporaryStat::kHowlingMaxMP, wz::SkillField::kX})

// The rider rush stuns at subProp for time (Skill.wz mes stun)
LONEMS_ATTACK_HANDLER(SkillId::kWildHunter2DashNSlash1215) {
  StunHitMobs(user, result, request.skill_id, skill.sub_prop(),
              std::max(skill.time(), 0));
}

}  // namespace lonems::game::skill

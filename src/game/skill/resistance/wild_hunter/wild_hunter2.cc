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
LONEMS_SKILL_HANDLER(SkillId::kWildHunter2SoulArrowCrossbow) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSoulArrow, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kWildHunter2CrossbowBooster) {
  ApplyWeaponBooster(user, skill, level);
}

// The total PAD reads HowlingAttackDamage, MMP / DamageForMvP the other three
LONEMS_SKILL_HANDLER(SkillId::kWildHunter2CallOfTheWild) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kHowlingAttackDamage,
                             data.z(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kHowlingDefence, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kHowlingEvasion, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kHowlingMaxMP, data.x(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// The rider rush stuns at subProp for time (Skill.wz mes stun)
LONEMS_ATTACK_HANDLER(SkillId::kWildHunter2DashNSlash1215) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = 1,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() +
                std::chrono::seconds(std::max(skill.time(), 0))};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.sub_prop(), false);
}

}  // namespace lonems::game::skill

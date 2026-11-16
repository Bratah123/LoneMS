#include <array>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/constants/job/mihile_constants.h"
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

LONEMS_SKILL_HANDLER(SkillId::kMichael4Stance) {
  const stat::TemporaryStatEntry stance = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kStance, skill.GetLevelData(level).prop(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&stance, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kMichael4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

// DoActiveSkill 0x154D272 sends CP 230 for a press while Enrage is set
LONEMS_SKILL_HANDLER(SkillId::kMichael4RoilingSoul) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kEnrage,
          data.x() * combat::kEnrageRateScale + data.mob_count(), skill, level,
          now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEnrageCr, data.z(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEnrageCrDamMin, data.y(),
                             skill, level, now),
  };
  for (stat::TemporaryStatEntry& entry : entries) {
    HoldUntilToggledOff(entry, now);
  }
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kMichael4QueenOfTomorrow) {
  ApplyEpicAdventure(user, skill, level);
}

// UpdateRepeatSkillEffect 0x1461584 shows the cube for DamAbsorbShield r
LONEMS_SKILL_HANDLER(SkillId::kMichael4SacredCube) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHPR,
                             data.indie_mhp_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDamAbsorbShield, data.x(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_ATTACK_HANDLER(SkillId::kMichael4FourPointAssault) {
  const int32_t prop =
      skill.prop() + LearnedValue(user,
                                  SkillId::kMichael4FourPointAssaultOpportunity,
                                  &wz::SkillLevelData::prop);
  mob::MobTemporaryStatEntry blind;
  blind.stat = mob::MobStatFlag::kBlind;
  blind.value = skill.x();
  blind.reason = request.skill_id;
  SetHitMobStatus(
      user, result, std::span(&blind, 1),
      MobStatusRoll{.prop = prop,
                    .seconds = skill.time(),
                    .boss_prop = prop,
                    .boss_seconds =
                        skill.time() / constants::kFourPointBossBlindDivisor});
}

LONEMS_ATTACK_HANDLER(SkillId::kMichael4RadiantBlast) {
  mob::MobTemporaryStatEntry stun;
  stun.stat = mob::MobStatFlag::kStun;
  stun.value = kSkillMobStatusActive;
  stun.reason = request.skill_id;
  SetHitMobStatus(user, result, std::span(&stun, 1),
                  MobStatusRoll{.prop = skill.prop(),
                                .seconds = skill.time(),
                                .boss_prop = skill.hc_prop(),
                                .boss_seconds = skill.hc_time()});
}

// PDamageForPvM 0xD33783 adds n for the owner and the owner's party
LONEMS_ATTACK_HANDLER(SkillId::kMichael4ChargingLight) {
  mob::MobTemporaryStatEntry charge;
  charge.stat = mob::MobStatFlag::kDeadlyCharge;
  charge.value = skill.x();
  charge.reason = request.skill_id;
  charge.extra[mob::kDeadlyChargePartyExtra] =
      static_cast<int32_t>(user.party_members().party_id);
  charge.extra[mob::kDeadlyChargeOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  SetHitMobStatus(user, result, std::span(&charge, 1),
                  MobStatusRoll{.prop = skill.prop(),
                                .seconds = skill.time(),
                                .boss_prop = skill.prop(),
                                .boss_seconds = skill.time()});
}

}  // namespace lonems::game::skill

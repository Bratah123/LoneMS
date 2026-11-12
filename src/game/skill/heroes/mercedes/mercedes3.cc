#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/constants/job/mercedes_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/heroes/mercedes/mercedes.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/summoned/summoned_handler.h"
#include "user/user.h"
#include "util/rng.h"

namespace lonems::game::skill {

LONEMS_ATTACK_HANDLER(SkillId::kMercedes3StunningStrikes) {
  const mob::MobTemporaryStatEntry stun{.stat = mob::MobStatFlag::kStun,
                                        .value = kSkillMobStatusActive,
                                        .reason = request.skill_id,
                                        .expire = {}};
  SetHitMobStatus(user, result, std::span(&stun, 1),
                  MobStatusRoll{.prop = skill.prop(),
                                .seconds = skill.time(),
                                .boss_prop = skill.hc_prop(),
                                .boss_seconds = skill.hc_time()});
}

LONEMS_ATTACK_HANDLER(SkillId::kMercedes3UnicornSpike) {
  mob::MobTemporaryStatEntry amplify{
      .stat = mob::MobStatFlag::kAddDamParty,
      .value = skill.x(),
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  amplify.extra[mob::kAddDamPartyOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  amplify.extra[mob::kAddDamPartyPartyExtra] =
      static_cast<int32_t>(user.party_members().party_id);
  SetHitMobStatus(user, result, std::span(&amplify, 1), skill.prop(), true);
}

LONEMS_SKILL_HANDLER(SkillId::kMercedes3IgnisRoar) {
  const auto entry =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndiePAD,
                             skill.GetLevelData(level).indie_pad(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kMercedes3WaterShield) {
  const auto data = skill.GetLevelData(level);
  const auto now = stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(
          stat::CharacterTemporaryStat::kDamAbsorbShield,
          data.x() +
              MercedesLearnedX(user, SkillId::kMercedes4WaterShieldReinforce),
          skill, level, now),
      MakeSkillTemporaryStat(
          stat::CharacterTemporaryStat::kAsrR,
          data.asr_r() +
              MercedesLearnedX(user,
                               SkillId::kMercedes4WaterShieldImmunityEnhance1),
          skill, level, now),
      MakeSkillTemporaryStat(
          stat::CharacterTemporaryStat::kTerR,
          data.ter_r() +
              MercedesLearnedX(user,
                               SkillId::kMercedes4WaterShieldImmunityEnhance2),
          skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SUMMONED_CAST(SkillId::kMercedes3ElementalKnights1008) {
  for (const SkillId knight : constants::kElementalKnights) {
    std::ignore = user.RemoveSummoned(SkillIdValue(knight),
                                      summoned::SummonedLeaveType::kDefault);
  }
  summoned::SummonedCast cast;
  if (user.field() == nullptr || user.field()->rng() == nullptr) {
    return cast;
  }
  const auto index = static_cast<size_t>(user.field()->rng()->NextInt(
      0, static_cast<int32_t>(constants::kElementalKnights.size()) - 1));
  cast.skill_ids[cast.count++] =
      SkillIdValue(constants::kElementalKnights[index]);
  return cast;
}

LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kMercedes3ElementalKnights1008,
                               SkillId::kMercedes3ElementalKnights1008) {
  const mob::MobTemporaryStatEntry freeze{.stat = mob::MobStatFlag::kFreeze,
                                          .value = kSkillMobStatusActive,
                                          .reason = summoned.skill_id(),
                                          .expire = {}};
  SetHitMobStatus(user, result, std::span(&freeze, 1),
                  MobStatusRoll{.prop = skill.prop(),
                                .seconds = skill.sub_time(),
                                .boss_prop = skill.hc_prop(),
                                .boss_seconds = skill.hc_sub_time()});
}

LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kMercedes3ElementalKnights1009,
                               SkillId::kMercedes3ElementalKnights1009) {
  BurnHitMobs(user, result,
              SkillBurn{.skill_id = summoned.skill_id(),
                        .lines = request.hit_count,
                        .dot = skill.dot(),
                        .interval_seconds = skill.dot_interval(),
                        .time_seconds = skill.dot_time()});
}

}  // namespace lonems::game::skill

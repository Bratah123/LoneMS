#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Skill ids / 10000 of the knuckle line whose attacks Stun Mastery rides
constexpr int32_t kKnuckleLineFirstJob = 510;
constexpr int32_t kKnuckleLineLastJob = 512;
constexpr int32_t kSkillJobDivisor = 10'000;

}  // namespace

// Its text: stuns on prop for time seconds, never a boss
LONEMS_ATTACK_HANDLER(SkillId::kBuccaneerEnergyBurst) {
  if (skill.time() > 0) {
    StunHitMobs(user, result, request.skill_id, skill.prop(), skill.time());
  }
}

LONEMS_ATTACK_HANDLER(SkillId::kBuccaneerHedgehogBuster) {
  if (skill.time() > 0) {
    StunHitMobs(user, result, request.skill_id, skill.prop(), skill.time());
  }
}

// Its text: knuckle attacks stun on subProp, for a time no key holds
LONEMS_SKILL_EVENT(SkillId::kBuccaneerStunMastery,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const int32_t line = attack.skill_id / kSkillJobDivisor;
  if (level <= 0 || attack.result == nullptr || attack.request == nullptr ||
      line < kKnuckleLineFirstJob || line > kKnuckleLineLastJob) {
    return;
  }
  SetHitMobStat(user, *attack.result, mob::MobStatFlag::kStun,
                kSkillMobStatusActive, skill.skill_id(),
                constants::kStunMasteryDuration,
                skill.GetLevelData(level).sub_prop(), false);
}

// Its text: faces 1-6, a 1 grants nothing
LONEMS_SKILL_HANDLER(SkillId::kBuccaneerRollOfTheDice) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  CastDice(user, skill, level,
           {.first = RollDiceFace(*field, skill.GetLevelData(level),
                                  DiceCount::kOne, 0)});
}

// SetDamaged 0x150A9F0 cuts damage by DamageReduce n percent
LONEMS_SKILL_BUFF(SkillId::kBuccaneerAdmiralWings,
                  {CharacterTemporaryStat::kDamageReduce, wz::SkillField::kX})

}  // namespace lonems::game::skill

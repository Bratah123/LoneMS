#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/a_burster_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/nova/a_burster/a_burster.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kTrinityChain = SkillIdValue(SkillId::kABurster4Trinity);

// Its text: each Trinity hit adds x to the buff, stacked up to y times
void StackTrinity(user::User& user, const combat::AttackResult& result) {
  const stat::LearnedSkill trinity = user.GetLearnedSkill(kTrinityChain);
  if (!trinity.learned() ||
      std::ranges::none_of(result.target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           })) {
    return;
  }
  const wz::SkillLevelData data = trinity.data();
  int32_t stacks = 0;
  if (const stat::TemporaryStatEntry* held =
          user.temporary_stats().Get(CharacterTemporaryStat::kTrinity);
      held != nullptr && held->reason == kTrinityChain) {
    stacks = held->extra[constants::kTrinityStacksExtra];
  }
  stacks = std::clamp(stacks + 1, 1, std::max(data.y(), 1));
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kTrinity, data.x() * stacks, *trinity.entry,
      trinity.level, stat::TemporaryStatClock::now());
  entry.extra[constants::kTrinityStacksExtra] = stacks;
  user.SetTemporaryStat(std::span(&entry, 1));
}

void OpenTrinityFollowUp(user::User& user, const int32_t skill_id) {
  combat::OpenAddAttack(user, kTrinityChain, skill_id,
                        constants::kTrinityFollowUpWindow);
}

}  // namespace

LONEMS_ATTACK_HANDLER(SkillId::kABurster4CelestialRoar) {
  if (skill.time() <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

// addAttack type 1: 65121101 -> 65121007 -> 65121008, each its own CP 105
LONEMS_ATTACK_HANDLER(SkillId::kABurster4Trinity) {
  OpenTrinityFollowUp(user, request.skill_id);
  StackTrinity(user, result);
}

LONEMS_ATTACK_GATE(SkillId::kABurster4Trinity2Hits) {
  return combat::TakeAddAttack(user, kTrinityChain, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kABurster4Trinity2Hits) {
  OpenTrinityFollowUp(user, request.skill_id);
  StackTrinity(user, result);
}

LONEMS_ATTACK_GATE(SkillId::kABurster4Trinity3Hits) {
  return combat::TakeAddAttack(user, kTrinityChain, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kABurster4Trinity3Hits) {
  StackTrinity(user, result);
}

// PDamageForPvM: the owner +n %, its party +e3 %, every line capped at e1
LONEMS_ATTACK_HANDLER(SkillId::kABurster4FinaleRibbon) {
  if (skill.time() <= 0) {
    return;
  }
  int32_t cap = skill.u();
  if (const stat::LearnedSkill overwhelm = user.GetLearnedSkill(
          SkillIdValue(SkillId::kABurster4FinaleRibbonOverwhelm));
      overwhelm.learned()) {
    cap += overwhelm.data().u();
  }
  mob::MobTemporaryStatEntry fatality{
      .stat = mob::MobStatFlag::kFatality,
      .value = skill.x(),
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  fatality.extra[mob::kFatalityOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  fatality.extra[mob::kFatalityCapExtra] = cap;
  fatality.extra[mob::kFatalityPartyExtra] =
      static_cast<int32_t>(user.party_members().party_id);
  fatality.extra[mob::kFatalityPartyValueExtra] = skill.y();
  SetHitMobStatus(user, result, std::span(&fatality, 1), kSkillPropAlways,
                  true);
}

LONEMS_SKILL_HANDLER(SkillId::kABurster4StarGazer) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieCrMax, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieCrMin, data.y(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kABurster4NovaWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

// is_heros_will_skill 0xC69590: the explorer Hero's Will cure
LONEMS_SKILL_HANDLER(SkillId::kABurster4NovaTemperance) {
  CureMobDiseases(user);
}

LONEMS_SKILL_HANDLER(SkillId::kABurster4FinalContract) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kCriticalBuff, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, data.asr_r(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR, data.ter_r(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieStance,
                             data.indie_stance(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kABurster4PrettyExaltation) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSoulExalt,
                             constants::kPrettyExaltationActive, skill, level,
                             now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieIgnoreMobpdpR,
                             data.indie_ignore_mobpdp_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBDR,
                             data.indie_bdr(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: other attacks summon Soul Seeker, prop plus Pretty Exaltation's x
LONEMS_SKILL_EVENT(SkillId::kABurster4SoulSeekerExpert,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& resolved = event.attack_resolved;
  const field::Field* field = user.field();
  if (level <= 0 || resolved.result == nullptr || field == nullptr ||
      user.dead() ||
      !job::IsAngelicBursterJob(user.character_data().character_stat().job) ||
      resolved.skill_id == skill.skill_id() ||
      resolved.skill_id == SkillIdValue(SkillId::kABurster3SoulSeeker1007)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const auto limit = static_cast<size_t>(std::max(data.mob_count(), 1));
  std::array<uint32_t, combat::kMaxAttackTargets> mobs{};
  size_t count = 0;
  for (const combat::AttackTargetResult& target :
       resolved.result->target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (count == limit || count == mobs.size()) {
      break;
    }
    if (!target.killed && target.damage > 0 && mob != nullptr && !mob->dead()) {
      mobs[count++] = target.mob_id;
    }
  }
  if (count == 0) {
    return;
  }
  int32_t prop = data.prop();
  if (const stat::LearnedSkill exaltation = user.GetLearnedSkill(
          SkillIdValue(SkillId::kABurster4PrettyExaltation));
      exaltation.learned() && user.temporary_stats().GetValue(
                                  CharacterTemporaryStat::kSoulExalt) != 0) {
    prop += exaltation.data().x();
  }
  if (!RollSkillProp(*field, prop)) {
    return;
  }
  IssueSoulSeekerOrbs(user, skill.skill_id(), data.bullet_count(),
                      std::span(mobs).first(count));
}

}  // namespace lonems::game::skill

#include "game/skill/explorer/warrior/spearman.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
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

namespace {

using summoned::AssistType;

constexpr int32_t kPercent = 100;
// Spear Sweep has no prop or time, its description stuns for a moment
constexpr std::chrono::milliseconds kSpearSweepStun{2000};
// MobStat Stun n, which CMob only tests for nonzero
constexpr int32_t kStunValue = 1;

}  // namespace

void StunAttackTargets(user::User& user, const combat::AttackResult& result,
                       const int32_t skill_id, const int32_t prop,
                       const std::chrono::milliseconds duration) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr || prop <= 0 ||
      duration.count() <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry stun{.stat = mob::MobStatFlag::kStun,
                                        .value = kStunValue,
                                        .reason = skill_id,
                                        .expire = now + duration};
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead() ||
        mob->mob_template().boss() != 0 ||
        field->rng()->NextInt(0, kPercent - 1) >= prop) {
      continue;
    }
    std::ignore =
        field->SetMobTemporaryStat(target.mob_id, std::span(&stun, 1), now);
  }
}

// The client pulls the targets in, the server stuns them
LONEMS_ATTACK_HANDLER(SkillId::kSpearmanSpearSweep) {
  StunAttackTargets(user, result, request.skill_id, kPercent, kSpearSweepStun);
}

// Booster n is the attack speed change, a negative x is faster
LONEMS_SKILL_HANDLER(SkillId::kSpearmanWeaponBooster) {
  const stat::TemporaryStatEntry booster = MakeSkillTemporaryStat(
      stat::CharacterTemporaryStat::kBooster, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&booster, 1));
}

// BasicStat::SetFrom 0xD22540 adds MaxHP and MaxMP n as a percent
LONEMS_SKILL_HANDLER(SkillId::kSpearmanHyperBody) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  int32_t max_hp = data.x();
  int32_t max_mp = data.y();
  if (const stat::LearnedSkill vitality = user.GetLearnedSkill(
          SkillIdValue(SkillId::kDarkKnightHyperBodyVitality));
      vitality.learned()) {
    max_hp += vitality.data().x();
  }
  if (const stat::LearnedSkill spirit = user.GetLearnedSkill(
          SkillIdValue(SkillId::kDarkKnightHyperBodySpirit));
      spirit.learned()) {
    max_mp += spirit.data().y();
  }
  std::array stats = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kMaxHP, max_hp,
                             skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kMaxMP, max_mp,
                             skill, level, now),
  };
  if (const stat::LearnedSkill persist = user.GetLearnedSkill(
          SkillIdValue(SkillId::kDarkKnightHyperBodyPersist));
      persist.learned()) {
    const std::chrono::seconds extra(persist.data().time());
    for (stat::TemporaryStatEntry& entry : stats) {
      entry.duration_ms += static_cast<int32_t>(
          std::chrono::duration_cast<std::chrono::milliseconds>(extra).count());
      entry.expire += extra;
    }
  }
  user.SetTemporaryStat(stats);
}

// OnTemporaryStatSet 0x16F0B50 turns the Evil Eye into a healer
LONEMS_SUMMONED_TYPE(SkillId::kSpearmanEvilEye, summoned::MoveAbility::kFly,
                     summoned::AssistType::kHeal);

const stat::TemporaryStatEntry* FindBeholder(
    const stat::TemporaryStats& temporary) {
  const stat::TemporaryStatEntry* beholder =
      temporary.Get(stat::CharacterTemporaryStat::kBeholder);
  if (beholder == nullptr ||
      beholder->reason != SkillIdValue(SkillId::kSpearmanEvilEye)) {
    return nullptr;
  }
  return beholder;
}

int32_t GetEvilEyeShockSkill(const int32_t summoned_skill_id,
                             const stat::TemporaryStats& temporary) {
  if (summoned_skill_id != SkillIdValue(SkillId::kSpearmanEvilEye)) {
    return 0;
  }
  const stat::TemporaryStatEntry* beholder = FindBeholder(temporary);
  if (beholder == nullptr ||
      beholder->extra[kBeholderShockExtra] !=
          SkillIdValue(SkillId::kDragonKnightEvilEyeShock)) {
    return 0;
  }
  return beholder->extra[kBeholderShockExtra];
}

bool UpdateBeholder(user::User& user, const int32_t mode_skill_id,
                    const int32_t shock_skill_id) {
  const stat::TemporaryStatEntry* beholder =
      FindBeholder(user.temporary_stats());
  if (beholder == nullptr) {
    return false;
  }
  stat::TemporaryStatEntry next = *beholder;
  next.extra[kBeholderModeExtra] = mode_skill_id;
  next.extra[kBeholderShockExtra] = shock_skill_id;
  user.SetTemporaryStat(std::span(&next, 1));
  return true;
}

// Beholder n is the summon's level and sBeholder starts in the heal mode
LONEMS_SKILL_HANDLER(SkillId::kSpearmanEvilEye) {
  stat::TemporaryStatEntry beholder =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kBeholder, level,
                             skill, level, stat::TemporaryStatClock::now());
  beholder.extra[kBeholderModeExtra] = skill.skill_id();
  user.SetTemporaryStat(std::span(&beholder, 1));
}

// Beholder ends with the last Evil Eye, but not with a recast's old one
LONEMS_SKILL_EVENT(SkillId::kSpearmanEvilEye, SkillEvent::kSummonedRemoved) {
  if (user.FindSummoned(skill.skill_id()) != nullptr) {
    return;
  }
  user.ResetTemporaryStat(skill.skill_id());
}

// CSummoned::TryDoingHeal 0xD5CE60 asks every x seconds in the heal mode
LONEMS_SUMMONED_SKILL_HANDLER(SkillId::kSpearmanEvilEye,
                              SkillId::kSpearmanEvilEye) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (summoned.type().assist_type != AssistType::kHeal || user.dead() ||
      !summoned.TryUseSkill(skill.skill_id(), std::chrono::seconds(data.x()),
                            now)) {
    return false;
  }
  const int64_t room = int64_t{user.basic_stat().mhp} -
                       user.character_data().character_stat().hp;
  if (const int64_t heal = std::min<int64_t>(data.hp(), room); heal > 0) {
    user.IncHp(static_cast<int32_t>(heal));
  }
  return true;
}

}  // namespace lonems::game::skill

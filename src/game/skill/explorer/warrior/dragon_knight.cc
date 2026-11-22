#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>

#include "game/character/character_stat.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/spearman.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Cross Surge y is the percent of the HP lost that a mob hit loses, up to z
int32_t CrossSurgeDamageReduce(const user::User& user,
                               const wz::SkillLevelData& data) {
  const int64_t lost =
      std::max<int64_t>(0, int64_t{user.stat().basic_stat().mhp} -
                               user.character_data().character_stat().hp);
  return static_cast<int32_t>(
      std::min<int64_t>(data.z(), lost * data.y() / util::kPercent));
}

using summoned::AssistType;
using summoned::MoveAbility;
using summoned::SummonedType;

constexpr SummonedType kHealType{.move_ability = MoveAbility::kFly,
                                 .assist_type = AssistType::kHeal};
constexpr SummonedType kFreeAttackType{.move_ability = MoveAbility::kFlyRandom,
                                       .assist_type = AssistType::kAttack};

void EndEvilEyeShock(user::User& user) {
  const stat::TemporaryStatEntry* beholder =
      FindBeholder(user.buffs().temporary_stats());
  if (beholder == nullptr || beholder->extra[kBeholderShockExtra] == 0) {
    return;
  }
  std::ignore = UpdateBeholder(user, beholder->extra[kBeholderModeExtra], 0);
}

void StunShockTargets(user::User& user, const combat::AttackResult& result,
                      const wz::SkillLevelData& shock) {
  StunAttackTargets(user, result,
                    SkillIdValue(SkillId::kDragonKnightEvilEyeShock),
                    shock.prop(), std::chrono::seconds(shock.time()));
}

// Heals up to the room left below max HP, and never more than cap
void DrainHp(user::User& user, const int64_t amount, const int64_t cap) {
  const int64_t room = int64_t{user.stat().basic_stat().mhp} -
                       user.character_data().character_stat().hp;
  if (const int64_t heal = std::min({amount, cap, room});
      heal > 0 && !user.dead()) {
    user.stat().IncHp(static_cast<int32_t>(heal));
  }
}

}  // namespace

// PDamageForMvP 0xD11C8A subtracts the xCrossOverChain extra from a hit
LONEMS_SKILL_HANDLER(SkillId::kDragonKnightCrossSurge) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  stat::TemporaryStatEntry chain =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kCrossOverChain, data.x(),
                             skill, level, stat::TemporaryStatClock::now());
  chain.extra[0] = CrossSurgeDamageReduce(user, data);
  user.buffs().SetTemporaryStat(std::span(&chain, 1));
}

// xCrossOverChain follows the HP the user has lost
LONEMS_SKILL_EVENT(SkillId::kDragonKnightCrossSurge, SkillEvent::kStatChanged) {
  if ((event.stat_changed.flags & character::cs::kHp) == 0) {
    return;
  }
  const stat::TemporaryStatEntry* chain = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kCrossOverChain);
  if (chain == nullptr || chain->reason != skill.skill_id()) {
    return;
  }
  const int32_t chain_level = level > 0 ? level : 1;
  const int32_t reduce =
      CrossSurgeDamageReduce(user, skill.GetLevelData(chain_level));
  if (reduce == chain->extra[0]) {
    return;
  }
  stat::TemporaryStatEntry next = *chain;
  next.extra[0] = reduce;
  user.buffs().SetTemporaryStat(std::span(&next, 1));
}

// prop percent of attacks drain x percent of the damage, at most half max HP
LONEMS_SKILL_EVENT(SkillId::kDragonKnightLordOfDarkness,
                   SkillEvent::kAttackResolved) {
  if (level <= 0 || event.attack_resolved.result == nullptr ||
      user.field() == nullptr || user.field()->rng() == nullptr) {
    return;
  }
  const int64_t damage = SumAttackDamage(*event.attack_resolved.result);
  if (damage <= 0) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (!RollSkillProp(*user.field(), data.prop())) {
    return;
  }
  DrainHp(user, damage * data.x() / util::kPercent,
          user.stat().basic_stat().mhp / 2);
}

// sBeholder 1311013 makes CSummoned::ChangeType 0xD63520 a free attacker
LONEMS_SKILL_HANDLER(SkillId::kDragonKnightEvilEyeOfDomination) {
  const stat::TemporaryStatEntry* beholder =
      FindBeholder(user.buffs().temporary_stats());
  constexpr int32_t kevil_eye = SkillIdValue(SkillId::kSpearmanEvilEye);
  if (beholder == nullptr ||
      user.summoned().FindSummoned(kevil_eye) == nullptr) {
    util::LogDebug("[Skill] {} used Evil Eye of Domination with no Evil Eye",
                   user.character_id());
    return;
  }
  const bool free_attack =
      beholder->extra[kBeholderModeExtra] != skill.skill_id();
  const int32_t shock = beholder->extra[kBeholderShockExtra];
  std::ignore = user.summoned().SetSummonedType(
      kevil_eye, free_attack ? kFreeAttackType : kHealType);
  std::ignore =
      UpdateBeholder(user, free_attack ? skill.skill_id() : kevil_eye, shock);
}

// CTemporaryStatView::SetTemporary 0xD73970 drops this icon for any new one
LONEMS_SKILL_EVENT(SkillId::kDragonKnightEvilEyeOfDomination,
                   SkillEvent::kTemporaryStatSet) {
  const stat::TemporaryStatEntry* beholder =
      FindBeholder(user.buffs().temporary_stats());
  if (beholder == nullptr ||
      event.temporary_stat_set.flag.Test(CharacterTemporaryStat::kBeholder) ||
      beholder->extra[kBeholderModeExtra] != skill.skill_id()) {
    return;
  }
  std::ignore = UpdateBeholder(user, skill.skill_id(),
                               beholder->extra[kBeholderShockExtra]);
}

// ssBeholder 1311014 makes the next CSummoned::TryDoingHeal 0xD5CE60 attack
LONEMS_SKILL_HANDLER(SkillId::kDragonKnightEvilEyeShock) {
  const stat::TemporaryStatEntry* beholder =
      FindBeholder(user.buffs().temporary_stats());
  if (beholder == nullptr) {
    util::LogDebug("[Skill] {} used Evil Eye Shock with no Evil Eye",
                   user.character_id());
    return;
  }
  std::ignore = UpdateBeholder(user, beholder->extra[kBeholderModeExtra],
                               skill.skill_id());
}

// CSummoned::TryDoingHeal 0xD5CE60 is the heal mode's only attack, sending 0
LONEMS_SUMMONED_OWN_ATTACK(SkillId::kSpearmanEvilEye) {
  const int32_t shock =
      GetEvilEyeShockSkill(summoned.skill_id(), user.buffs().temporary_stats());
  return shock != 0 && summoned.type().assist_type == AssistType::kHeal
             ? shock
             : summoned.skill_id();
}

// The shock is one attack. The client keeps screaming while ssBeholder holds
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kSpearmanEvilEye,
                               SkillId::kDragonKnightEvilEyeShock) {
  EndEvilEyeShock(user);
  StunShockTargets(user, result, skill);
}

// In free attack mode the client screams on its next normal attack
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kSpearmanEvilEye,
                               SkillId::kSpearmanEvilEye) {
  const int32_t shock =
      GetEvilEyeShockSkill(summoned.skill_id(), user.buffs().temporary_stats());
  EndEvilEyeShock(user);
  if (const stat::LearnedSkill learned = user.skills().GetLearnedSkill(shock);
      shock != 0 && learned.learned()) {
    StunShockTargets(user, result, learned.data());
  }
}

// Free attack mode attacks with this skill's damage
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kSpearmanEvilEye,
                               SkillId::kDragonKnightEvilEyeOfDomination) {}

// CSummoned::TryDoingGiveBuff 0xD5D050 asks every x seconds in the heal mode
LONEMS_SUMMONED_SKILL_HANDLER(SkillId::kSpearmanEvilEye,
                              SkillId::kDragonKnightHexOfTheEvilEye) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (summoned.type().assist_type != AssistType::kHeal || user.dead() ||
      !summoned.TryUseSkill(skill.skill_id(), std::chrono::seconds(data.x()),
                            now)) {
    return false;
  }
  const std::array<std::pair<CharacterTemporaryStat, int32_t>, 6> values = {{
      {CharacterTemporaryStat::kEPAD, data.epad()},
      {CharacterTemporaryStat::kEPDD, data.epdd()},
      {CharacterTemporaryStat::kEMDD, data.emdd()},
      {CharacterTemporaryStat::kACC, data.acc()},
      {CharacterTemporaryStat::kEVA, data.eva()},
      {CharacterTemporaryStat::kIndieCr, data.indie_cr()},
  }};
  const stat::TemporaryStatClock::time_point buff_now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, values.size()> entries{};
  size_t count = 0;
  for (const auto& [stat, value] : values) {
    if (value != 0) {
      entries[count++] =
          MakeSkillTemporaryStat(stat, value, skill, level, buff_now);
    }
  }
  if (count == 0) {
    return false;
  }
  user.buffs().SetTemporaryStat(std::span(entries).first(count));
  return true;
}
}  // namespace lonems::game::skill

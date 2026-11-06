#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/aran_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/heroes/aran/aran.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;
using stat::CharacterTemporaryStat;

// DoActiveAddAttackAfterSkill 0x1557A76: type 1 melees with no cost check
constexpr int32_t kAddAttackTypeMeleeNoConsume = 1;
// The SkillValues of 21120052: the hit its chain allows next, and until when
constexpr size_t kFollowUpSkillValue = 0;
constexpr size_t kFollowUpDeadlineValue = 1;
constexpr int32_t kBeyondBlade = SkillIdValue(SkillId::kAran4BeyondBlade);

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point now) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             now.time_since_epoch())
      .count();
}

// CAddAttackAfterSkill::SetAddSkill 0x4A7470 after the accepted hit
void OpenFollowUp(user::User& user, const int32_t skill_id) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr ||
      entry->add_attack_type() != kAddAttackTypeMeleeNoConsume ||
      entry->add_attack_skill() <= 0) {
    return;
  }
  std::ignore = user.SetSkillValue(kBeyondBlade, kFollowUpSkillValue,
                                   entry->add_attack_skill());
  std::ignore = user.SetSkillValue(
      kBeyondBlade, kFollowUpDeadlineValue,
      util::NowSteadyMillis() + constants::kBeyondBladeFollowUpWindow.count());
}

[[nodiscard]] AttackGate TakeFollowUp(
    user::User& user, const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) {
  const int64_t allowed =
      user.skill_values().Get(kBeyondBlade, kFollowUpSkillValue);
  const int64_t deadline =
      user.skill_values().Get(kBeyondBlade, kFollowUpDeadlineValue);
  user.ClearSkillValues(kBeyondBlade);
  if (allowed != skill_id) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "Beyond Blade hit not after the one before"};
  }
  if (SteadyMillis(now) > deadline) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "Beyond Blade hit after its window"};
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

void SetComboBarrier(user::User& user, const wz::SkillEntry& skill,
                     const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kComboBarrier, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kPDD, data.pdd(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kMDD, data.mdd(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kAran4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

// SetDamaged 0x150CD83 keeps n permille of a mob hit
LONEMS_SKILL_HANDLER(SkillId::kAran4ComboBarrier) {
  SetComboBarrier(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kAran4HeroWill) { CureMobDiseases(user); }

// CanReceivePartySkill keeps the party copy to hero classes
LONEMS_SKILL_HANDLER(SkillId::kAran4HeroicMemories) {
  ApplyEpicAdventure(user, skill, level);
}

// ConCombo 0x14BB503 and CheckConsumeForActiveSkill 0x14C215B test n above 0
LONEMS_SKILL_HANDLER(SkillId::kAran4UnlimitedCombo) {
  const stat::TemporaryStatEntry unlimited = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kComboUnlimited, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&unlimited, 1));
}

// SetUnlimitedCombo 0x14BB570 leaves hints only ClearCombo hides
LONEMS_SKILL_EVENT(SkillId::kAran4UnlimitedCombo,
                   SkillEvent::kTemporaryStatEnded) {
  const stat::LearnedSkill source = user.GetLearnedSkill(
      GetComboSourceSkill(user.character_data().character_stat().job));
  if (user.field() == nullptr || user.dead() || !source.learned() ||
      GetCombo(user) > 0) {
    return;
  }
  IncCombo(user, constants::kUnlimitedComboEndCombo);
}

// Its text: freezes normal monsters, then doubles the cost for y ms, x times
LONEMS_ATTACK_HANDLER(SkillId::kAran4ComboTempest) {
  const mob::MobTemporaryStatEntry freeze{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&freeze, 1), kSkillPropAlways, false);
  const stat::LearnedSkill tempest = user.GetLearnedSkill(request.skill_id);
  if (!tempest.learned()) {
    return;
  }
  const int32_t stacks = std::min(
      user.temporary_stats().GetValue(CharacterTemporaryStat::kComboTempest) +
          1,
      skill.x());
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kComboTempest, stacks,
                             *tempest.entry, tempest.level, now);
  entry.duration_ms = skill.y();
  entry.expire = now + std::chrono::milliseconds(skill.y());
  user.SetTemporaryStat(std::span(&entry, 1));
}

LONEMS_ATTACK_HANDLER(SkillId::kAran4BeyondBlade) {
  OpenFollowUp(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kAran4BeyondBlade2ndHit) {
  return TakeFollowUp(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kAran4BeyondBlade2ndHit) {
  OpenFollowUp(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kAran4BeyondBlade3rdHit) {
  return TakeFollowUp(user, request.skill_id, now);
}

}  // namespace lonems::game::skill

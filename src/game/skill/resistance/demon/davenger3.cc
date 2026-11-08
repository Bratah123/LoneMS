#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/davenger_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/demon/davenger.h"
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

constexpr int64_t kPercent = 100;
constexpr int64_t kMillisPerSecond = 1000;
// The SkillValues of 31211002: until when its blast 31211011 is accepted
constexpr size_t kBlastDeadlineValue = 0;
// The SkillValues of 31211004: when the next Diabolic Recovery heal is due
constexpr size_t kNextRecoveryValue = 0;
constexpr int32_t kShieldCharge =
    SkillIdValue(SkillId::kDAvenger3ShieldCharge1002);
constexpr int32_t kDiabolicRecovery =
    SkillIdValue(SkillId::kDAvenger3DiabolicRecovery);

[[nodiscard]] bool HitAny(const combat::AttackResult& result) {
  return std::ranges::any_of(result.target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0;
                             });
}

// Heals percent of max HP, never past it. Nothing for a dead user
void HealMaxHpPercent(user::User& user, const int32_t percent) {
  if (user.dead() || percent <= 0) {
    return;
  }
  const int64_t max_hp = user.basic_stat().mhp;
  const int64_t missing = max_hp - user.character_data().character_stat().hp;
  const auto heal = static_cast<int32_t>(
      std::clamp<int64_t>(max_hp * percent / kPercent, 0, missing));
  if (heal > 0) {
    user.IncHp(heal);
  }
}

[[nodiscard]] int32_t LearnedX(const user::User& user, const SkillId id) {
  const stat::LearnedSkill learned = user.GetLearnedSkill(SkillIdValue(id));
  return learned.learned() ? learned.data().x() : 0;
}

}  // namespace

// Its text: hit enemies while held to absorb y% HP. The release heals nothing
LONEMS_ATTACK_HANDLER(SkillId::kDAvenger3VitalityVeil) {
  if (request.keydown == 0 && HitAny(result)) {
    HealMaxHpPercent(user, skill.y());
  }
}

// TryDoingAddAttackAfterSkill 0x4A7ADA fires 31211011 on its own after it
LONEMS_ATTACK_HANDLER(SkillId::kDAvenger3ShieldCharge1002) {
  std::ignore = user.SetSkillValue(
      kShieldCharge, kBlastDeadlineValue,
      util::NowSteadyMillis() + constants::kShieldChargeBlastWindow.count());
}

// DoActiveAddAttackAfterSkill 0x1557640 type 1 sends it with no cost check
LONEMS_ATTACK_GATE(SkillId::kDAvenger3ShieldCharge1011) {
  const int64_t deadline =
      user.skill_values().Get(kShieldCharge, kBlastDeadlineValue);
  user.ClearSkillValues(kShieldCharge);
  const int64_t now_millis =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          now.time_since_epoch())
          .count();
  if (deadline <= 0 || now_millis > deadline) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "Shield Charge blast without a charge"};
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

// Its text: a chance to stun. Not used on bosses
LONEMS_ATTACK_HANDLER(SkillId::kDAvenger3ShieldCharge1011) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

// Its x, y and z plus the three hypers, which no client code reads
LONEMS_SKILL_HANDLER(SkillId::kDAvenger3WardEvil) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kDamageReduce,
          data.x() + LearnedX(user, SkillId::kDAvenger4WardEvilHarden), skill,
          level, now),
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kTerR,
          data.y() +
              LearnedX(user, SkillId::kDAvenger4WardEvilImmunityEnhance2),
          skill, level, now),
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kAsrR,
          data.z() +
              LearnedX(user, SkillId::kDAvenger4WardEvilImmunityEnhance1),
          skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// The client shows DiabolikRecovery's icon only. Its x% heal comes every w s
LONEMS_SKILL_HANDLER(SkillId::kDAvenger3DiabolicRecovery) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHPR,
                             data.indie_mhp_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDiabolikRecovery,
                             data.x(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
  HealMaxHpPercent(user, data.x());
  std::ignore =
      user.SetSkillValue(kDiabolicRecovery, kNextRecoveryValue,
                         util::NowSteadyMillis() +
                             int64_t{std::max(data.w(), 1)} * kMillisPerSecond);
}

LONEMS_SKILL_EVENT(SkillId::kDAvenger3DiabolicRecovery,
                   SkillEvent::kFieldTick) {
  const stat::TemporaryStatEntry* recovery =
      user.temporary_stats().Get(CharacterTemporaryStat::kDiabolikRecovery);
  const int64_t next =
      user.skill_values().Get(kDiabolicRecovery, kNextRecoveryValue);
  if (recovery == nullptr || recovery->reason != kDiabolicRecovery ||
      recovery->expire <= stat::TemporaryStatClock::now()) {
    if (next != 0) {
      user.ClearSkillValues(kDiabolicRecovery);
    }
    return;
  }
  const int64_t now = util::NowSteadyMillis();
  if (next == 0 || now < next || user.dead() || user.field() == nullptr) {
    return;
  }
  if (level <= 0) {
    return;
  }
  std::ignore = user.SetSkillValue(
      kDiabolicRecovery, kNextRecoveryValue,
      now + int64_t{std::max(skill.GetLevelData(level).w(), 1)} *
                kMillisPerSecond);
  HealMaxHpPercent(user, recovery->value);
}

}  // namespace lonems::game::skill

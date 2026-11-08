#include "game/skill/resistance/demon/davenger.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/character/level.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/davenger_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;
using job::Job;
using stat::CharacterTemporaryStat;

// PDamageForPvM 0xD31871: nLifeTidal 3 takes the base from CalcDamageByHP
constexpr int32_t kHpBaseDamageLifeTidal = 3;
// TEMPORARY_STAT 0xD70276 draws a LifeTidal icon only for reason 27110007
constexpr int32_t kHpBaseDamageReason = 0;
// CalcDamageByHP 0xD06420 reads LifeTidal's fourth field as the max HP
constexpr size_t kHpBaseDamageMaxHpExtra = 0;
// The SkillValues of 30010230: the parent of the last Exceed attack that hit
constexpr size_t kLastExceedParentValue = 0;
constexpr int64_t kPercent = 100;
constexpr int32_t kExceedSkill = SkillIdValue(SkillId::kDSlayerJrExceed);
constexpr int32_t kDemonStrike =
    SkillIdValue(SkillId::kDAvenger2ExceedDemonStrike1000);

// Skill.wz 3001 grants at the Demon Avenger branch, invisible and level 1
constexpr std::array kDAvengerGrants = {
    SkillId::kDSlayerJrExceed,
    SkillId::kDSlayerJrHyperPotionMastery,
    SkillId::kDSlayerJrStarForceConversion,
    SkillId::kDSlayerJrBloodPact,
};
constexpr int32_t kGrantLevel = 1;

// The four Demon Avenger skills with exceedInfo
constexpr std::array kDAvengerExceedParents = {
    SkillIdValue(SkillId::kDAvengerExceedDoubleSlash),
    SkillIdValue(SkillId::kDAvenger2ExceedDemonStrike1000),
    SkillIdValue(SkillId::kDAvenger3ExceedLunarSlash1000),
    SkillIdValue(SkillId::kDAvenger4ExceedExecution1000),
};

// The chain the Exceed entry holds: its parent and the step it allows
struct ExceedChain {
  int32_t parent = 0;
  int32_t stage = 0;
};

[[nodiscard]] int32_t JobOf(const user::User& user) {
  return user.character_data().character_stat().job;
}

// The Avenger parent of an Exceed parent or list skill, else 0
[[nodiscard]] int32_t GetDAvengerExceedParent(const int32_t skill_id) {
  if (std::ranges::contains(kDAvengerExceedParents, skill_id)) {
    return skill_id;
  }
  const int32_t parent = wz::SkillInfo::Get().GetExceedSkillParent(skill_id);
  return std::ranges::contains(kDAvengerExceedParents, parent) ? parent : 0;
}

[[nodiscard]] std::optional<size_t> FindExceedStage(
    const std::span<const wz::ExceedStep> steps, const int32_t skill_id) {
  const auto found = std::ranges::find(steps, skill_id, &wz::ExceedStep::skill);
  if (found == steps.end()) {
    return std::nullopt;
  }
  return static_cast<size_t>(found - steps.begin());
}

[[nodiscard]] const stat::TemporaryStatEntry* FindLiveExceed(
    const user::User& user, const stat::TemporaryStatClock::time_point now) {
  const stat::TemporaryStatEntry* exceed =
      user.temporary_stats().Get(CharacterTemporaryStat::kExceed);
  return exceed != nullptr && exceed->expire > now ? exceed : nullptr;
}

[[nodiscard]] ExceedChain GetExceedChain(
    const user::User& user, const stat::TemporaryStatClock::time_point now) {
  const stat::TemporaryStatEntry* exceed = FindLiveExceed(user, now);
  return exceed == nullptr
             ? ExceedChain{}
             : ExceedChain{.parent = exceed->reason, .stage = exceed->value};
}

// DoActiveSkill 0x154BB4C: Demon Strike inside another chain keeps it
[[nodiscard]] bool IsDemonStrikeInOtherChain(const ExceedChain& chain,
                                             const int32_t parent) {
  return parent == kDemonStrike && chain.parent != 0 &&
         chain.parent != kDemonStrike && chain.stage > 0;
}

// The stage the client may be on: the chain's own, else 0 (a fresh press)
[[nodiscard]] int32_t GetAllowedExceedStage(const ExceedChain& chain,
                                            const int32_t parent) {
  return chain.parent == parent ? chain.stage : 0;
}

AttackGate CheckExceedStage(const user::User& user,
                            const combat::AttackRequest& request,
                            const std::chrono::steady_clock::time_point now) {
  const int32_t parent = GetDAvengerExceedParent(request.skill_id);
  const std::optional<size_t> stage = FindExceedStage(
      wz::SkillInfo::Get().GetExceedSteps(parent), request.skill_id);
  if (!stage) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "not a step of its Exceed list"};
  }
  if (std::cmp_greater(
          *stage, GetAllowedExceedStage(GetExceedChain(user, now), parent))) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "an Exceed step past the chain"};
  }
  return {};
}

void SetExceedChain(user::User& user, const int32_t parent, const int32_t stage,
                    const int32_t time,
                    const stat::TemporaryStatClock::time_point now) {
  const stat::TemporaryStatEntry entry = stat::MakeTwoStateTemporaryStat(
      CharacterTemporaryStat::kExceed, stage, parent, time, now);
  user.SetTemporaryStatLocal(std::span(&entry, 1));
}

// DoActiveSkill 0x1554322. The client also advances after some misses
void MirrorExceedChain(user::User& user, const combat::AttackRequest& request,
                       const int32_t parent,
                       const stat::TemporaryStatClock::time_point now) {
  const std::span<const wz::ExceedStep> steps =
      wz::SkillInfo::Get().GetExceedSteps(parent);
  const std::optional<size_t> stage = FindExceedStage(steps, request.skill_id);
  if (!stage) {
    return;
  }
  const ExceedChain chain = GetExceedChain(user, now);
  if (IsDemonStrikeInOtherChain(chain, parent)) {
    const stat::TemporaryStatEntry* held = FindLiveExceed(user, now);
    const std::span<const wz::ExceedStep> held_steps =
        wz::SkillInfo::Get().GetExceedSteps(chain.parent);
    const auto other = static_cast<size_t>(chain.stage);
    if (held == nullptr || other >= held_steps.size()) {
      return;
    }
    stat::TemporaryStatEntry moved = *held;
    moved.value = std::max(chain.stage, held_steps[other].next);
    user.SetTemporaryStatLocal(std::span(&moved, 1));
    return;
  }
  const wz::ExceedStep& used = steps[*stage];
  if (std::cmp_greater_equal(used.next, steps.size())) {
    return;
  }
  const int32_t held_stage = chain.parent == parent ? chain.stage : 0;
  SetExceedChain(user, parent, std::max(held_stage, used.next), used.time, now);
}

void AddOverload(user::User& user, const int32_t parent) {
  const int64_t last =
      user.skill_values().Get(kExceedSkill, kLastExceedParentValue);
  int32_t gain = constants::kOverloadPerExceedHit;
  if (last != 0 && last != parent) {
    gain += constants::kOverloadParentSwitchBonus;
  }
  std::ignore =
      user.SetSkillValue(kExceedSkill, kLastExceedParentValue, parent);
  SetOverload(user, GetOverload(user) + gain);
}

[[nodiscard]] bool HitAny(const combat::AttackResult& result) {
  return std::ranges::any_of(result.target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0;
                             });
}

[[nodiscard]] int32_t LearnedValue(const user::User& user,
                                   const SkillId skill_id, auto read) {
  const stat::LearnedSkill learned =
      user.GetLearnedSkill(SkillIdValue(skill_id));
  return learned.learned() ? read(learned.data()) : 0;
}

// The Life Sap heal percent: its x, Advanced Life Sap x, the Overload cut
[[nodiscard]] int32_t GetLifeSapRate(const user::User& user,
                                     const wz::SkillLevelData& life_sap) {
  const auto x = [](const wz::SkillLevelData& data) { return data.x(); };
  const stat::LearnedSkill exceed = user.GetLearnedSkill(kExceedSkill);
  int32_t penalty = 0;
  if (exceed.learned() && exceed.data().z() > 0) {
    penalty = GetOverload(user) / exceed.data().z() * exceed.data().y();
  }
  penalty = std::max(
      penalty - LearnedValue(user, SkillId::kDAvenger3PainDampener, x), 0);
  return std::max(
      life_sap.x() + LearnedValue(user, SkillId::kDAvenger3AdvancedLifeSap, x) -
          penalty,
      0);
}

void GrantDAvengerSkills(user::User& user) {
  for (const SkillId id : kDAvengerGrants) {
    if (user.GetLearnedSkill(SkillIdValue(id)).learned()) {
      continue;
    }
    if (!user.TeachSkill(SkillIdValue(id), kGrantLevel, kGrantLevel)) {
      util::LogWarn("[DAvenger] {} grant of skill {} refused",
                    user.character_id(), SkillIdValue(id));
    }
  }
}

[[nodiscard]] bool IsNotDAvengerJob(const int32_t job) {
  return !job::IsDAvengerJob(job);
}

}  // namespace

void SetHpBaseDamage(user::User& user) {
  if (!job::IsDAvengerJob(JobOf(user)) || user.field() == nullptr) {
    return;
  }
  stat::TemporaryStatEntry entry = stat::MakeTwoStateTemporaryStat(
      CharacterTemporaryStat::kLifeTidal, kHpBaseDamageLifeTidal,
      kHpBaseDamageReason, 0, stat::TemporaryStatClock::now());
  entry.extra[kHpBaseDamageMaxHpExtra] = user.basic_stat().mhp;
  user.SetTemporaryStatLocal(std::span(&entry, 1));
}

int32_t GetOverloadCap(const user::User& user) {
  const stat::LearnedSkill exceed = user.GetLearnedSkill(kExceedSkill);
  int32_t cap = exceed.learned() ? exceed.data().x()
                                 : constants::kDAvengerOverloadCapDefault;
  if (JobOf(user) == job::JobId(Job::kDAvenger4)) {
    cap -=
        LearnedValue(user, SkillId::kDAvenger4ExceedReduceOverload,
                     [](const wz::SkillLevelData& data) { return data.x(); });
  }
  return std::max(cap, 0);
}

int32_t GetOverload(const user::User& user) {
  const stat::TemporaryStatEntry* overload =
      user.temporary_stats().Get(CharacterTemporaryStat::kOverloadCount);
  return overload != nullptr && overload->reason == kExceedSkill
             ? overload->value
             : 0;
}

void SetOverload(user::User& user, const int32_t count) {
  const int32_t clamped = std::clamp(count, 0, GetOverloadCap(user));
  if (clamped == GetOverload(user) &&
      (clamped != 0 ||
       !user.temporary_stats().IsSet(CharacterTemporaryStat::kOverloadCount))) {
    return;
  }
  if (clamped == 0) {
    user.ResetTemporaryStat(kExceedSkill);
    return;
  }
  // TEMPORARY_STAT 0xD70D99 draws the icon number for reason 30010230
  const stat::TemporaryStatEntry entry = stat::MakeTwoStateTemporaryStat(
      CharacterTemporaryStat::kOverloadCount, clamped, kExceedSkill, 0,
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

LONEMS_JOB_EVENT(JobScope::Predicate(job::IsDAvengerJob),
                 JobEvent::kJobChanged) {
  GrantDAvengerSkills(user);
  SetHpBaseDamage(user);
}

LONEMS_JOB_EVENT(JobScope::Predicate(job::IsDAvengerJob),
                 JobEvent::kEnterField) {
  GrantDAvengerSkills(user);
}

// A job change away from the branch ends the HP base and the Exceed state
LONEMS_JOB_EVENT(JobScope::Predicate(IsNotDAvengerJob), JobEvent::kJobChanged) {
  if (!job::IsDAvengerJob(event.job_changed.old_job)) {
    return;
  }
  const stat::TemporaryStatEntry* tidal =
      user.temporary_stats().Get(CharacterTemporaryStat::kLifeTidal);
  if (tidal != nullptr && tidal->reason == kHpBaseDamageReason &&
      tidal->value == kHpBaseDamageLifeTidal) {
    user.ResetTemporaryStatByStat(CharacterTemporaryStat::kLifeTidal);
  }
  user.ResetTemporaryStatByStat(CharacterTemporaryStat::kExceed);
  user.ResetTemporaryStat(kExceedSkill);
  user.ClearSkillValues(kExceedSkill);
}

// Every Demon Avenger holds Blood Pact by the grant above
LONEMS_SKILL_EVENT(SkillId::kDSlayerJrBloodPact, SkillEvent::kMaxHpChanged) {
  SetHpBaseDamage(user);
}

// CP 105 carries the step skill, which the client checks nowhere (0x154BB8E)
LONEMS_ATTACK_GATE(SkillId::kDAvengerExceedDoubleSlash) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kUnknownDAvengerSkill1004) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kUnknownDAvengerSkill1005) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kUnknownDAvengerSkill1006) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kUnknownDAvengerSkill1007) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger2ExceedDemonStrike1000) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger2ExceedDemonStrike1007) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger2ExceedDemonStrike1008) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger2ExceedDemonStrike1009) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger2ExceedDemonStrike1010) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger3ExceedLunarSlash1000) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger3ExceedLunarSlash1007) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger3ExceedLunarSlash1008) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger3ExceedLunarSlash1009) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger3ExceedLunarSlash1010) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger4ExceedExecution1000) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger4ExceedExecution1009) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger4ExceedExecution1010) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger4ExceedExecution1011) {
  return CheckExceedStage(user, request, now);
}
LONEMS_ATTACK_GATE(SkillId::kDAvenger4ExceedExecution1012) {
  return CheckExceedStage(user, request, now);
}

// The chain the client keeps, then the Overload the server owns (C 4.7)
LONEMS_SKILL_EVENT(SkillId::kDSlayerJrExceed, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const int32_t parent = GetDAvengerExceedParent(attack.skill_id);
  if (parent == 0 || attack.request == nullptr || attack.result == nullptr ||
      !job::IsDAvengerJob(JobOf(user))) {
    return;
  }
  MirrorExceedChain(user, *attack.request, parent,
                    stat::TemporaryStatClock::now());
  if (HitAny(*attack.result)) {
    AddOverload(user, parent);
  }
}

// No client code heals for it: a prop roll on an attack that hit (C 5)
LONEMS_SKILL_EVENT(SkillId::kDAvengerLifeSap, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || user.dead() ||
      attack.result == nullptr || !HitAny(*attack.result)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (!RollSkillProp(*field, data.prop())) {
    return;
  }
  const int64_t max_hp = user.basic_stat().mhp;
  const int64_t missing = max_hp - user.character_data().character_stat().hp;
  const auto heal = static_cast<int32_t>(std::clamp<int64_t>(
      max_hp * GetLifeSapRate(user, data) / kPercent, 0, missing));
  if (heal > 0) {
    user.IncHp(heal);
  }
}

// DoActiveSkill 0x154B4FB: StringPool 6530 for a job with no mana
LONEMS_SKILL_USE_GATE(SkillId::kCommonLimitRing) {
  if (character::IsNoManaJob(JobOf(user))) {
    return std::string_view("a ring a job with no mana cannot use");
  }
  return std::nullopt;
}

LONEMS_SKILL_USE_GATE(SkillId::kCommonManaCutRing) {
  if (character::IsNoManaJob(JobOf(user))) {
    return std::string_view("a ring a job with no mana cannot use");
  }
  return std::nullopt;
}

}  // namespace lonems::game::skill

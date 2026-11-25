#include "game/skill/beast_tamer/beast_tamer.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// is_beast_tamer_skill_enabled_in_mode 0x12331D0: roots any mode allows
constexpr auto kModeFreeRoots =
    std::to_array<int32_t>({11000, 8000, 8001, 9500});
// is_beast_tamer_skill_enabled_in_mode 0x12331D0: two hypers any mode casts
constexpr SkillId kModeFreeHyperFirst = SkillId::kBeastTamer4GroupBearBlaster;
constexpr SkillId kModeFreeHyperLast = SkillId::kBeastTamer4TeamRoar;
// DoActiveSkill 0x154CD41: in mode 3 these two need the Hawk's Fly
constexpr auto kFlyingOnlySkills = std::to_array<SkillId>({
    SkillId::kBeastTamer3BabyBombers,
    SkillId::kBeastTamer3TornadoFlight,
});

std::vector<BeastModeChangedHook>& BeastModeChangedHooks() {
  static std::vector<BeastModeChangedHook> hooks;
  return hooks;
}

void ApplyModeLayout(user::User& user, const BeastTamerMode old_mode,
                     const BeastTamerMode new_mode) {
  const BeastTamerMode held = GetBeastTamerMode(user.buffs().temporary_stats());
  user.mutable_key_mapped().func_key_mapped_man.ApplyBeastTamerLayout(
      std::to_underlying(held));
  user.MarkDirty();
  for (const BeastModeChangedHook hook : BeastModeChangedHooks()) {
    hook(user, old_mode, new_mode);
  }
}

void OnModeSet(user::User& user, const wz::SkillEntry& skill,
               const SkillEventData& event) {
  if (!event.temporary_stat_set.flag.Test(CharacterTemporaryStat::kBeastMode) ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kBeastMode) != skill.skill_id()) {
    return;
  }
  ApplyModeLayout(user, BeastTamerMode::kNone,
                  GetBeastTamerModeOfSkill(skill.skill_id()));
}

void OnModeEnded(user::User& user, const wz::SkillEntry& skill,
                 const SkillEventData& event) {
  if (!std::ranges::contains(event.temporary_stat_ended.entries,
                             CharacterTemporaryStat::kBeastMode,
                             &stat::TemporaryStatEntry::stat)) {
    return;
  }
  ApplyModeLayout(user, GetBeastTamerModeOfSkill(skill.skill_id()),
                  BeastTamerMode::kNone);
}

void SyncLevelGrants(user::User& user) {
  const int32_t level = user.character_data().character_stat().level;
  for (const constants::BeastTamerLevelGrant& grant :
       constants::kBeastTamerLevelGrants) {
    if (level < grant.first_level) {
      continue;
    }
    const int32_t target = std::min(
        grant.max_level,
        ((level - grant.base_level) / grant.levels_per_skill_level) + 1);
    const int32_t skill_id = SkillIdValue(grant.skill);
    const character::SkillRecord* record =
        user.character_data().GetSkillRecord(skill_id);
    if (record != nullptr && record->level >= target) {
      continue;
    }
    if (!user.skills().TeachSkill(skill_id, target, std::nullopt)) {
      util::LogWarn("[Skill] character {} could not get {} at level {}",
                    user.character_id(), skill_id, target);
    }
  }
}

}  // namespace

BeastTamerMode GetBeastTamerMode(const stat::TemporaryStats& temporary) {
  const int32_t value = temporary.GetValue(CharacterTemporaryStat::kBeastMode);
  if (value <= 0 || std::cmp_greater_equal(value, kBeastTamerModeCount)) {
    return BeastTamerMode::kNone;
  }
  return static_cast<BeastTamerMode>(value);
}

std::optional<size_t> GetFuncKeyLayout(const user::User& user) {
  if (!job::IsBeastTamerJob(user.character_data().character_stat().job)) {
    return std::nullopt;
  }
  return std::to_underlying(GetBeastTamerMode(user.buffs().temporary_stats()));
}

BeastTamerMode GetBeastTamerModeOfSkill(const int32_t skill_id) {
  const int32_t first = SkillIdValue(SkillId::kBeastTamerJrModeCancel);
  if (skill_id <= first ||
      std::cmp_greater_equal(skill_id - first, kBeastTamerModeCount)) {
    return BeastTamerMode::kNone;
  }
  return static_cast<BeastTamerMode>(skill_id - first);
}

bool IsBeastTamerModeSkill(const int32_t skill_id) {
  return skill_id >= SkillIdValue(SkillId::kBeastTamerJrModeCancel) &&
         skill_id <= SkillIdValue(SkillId::kBeastTamerJrCatMode);
}

BeastTamerMode GetBeastTamerTree(const int32_t skill_id) {
  const int32_t root = GetSkillRoot(skill_id);
  for (size_t tree = 0; tree < kBeastTamerTreeRoots.size(); ++tree) {
    if (root == job::JobId(kBeastTamerTreeRoots[tree])) {
      return static_cast<BeastTamerMode>(tree + 1);
    }
  }
  return BeastTamerMode::kNone;
}

bool IsUsableInMode(const BeastTamerMode mode, const int32_t skill_id) {
  if (std::ranges::contains(kModeFreeRoots, GetSkillRoot(skill_id)) ||
      (skill_id >= SkillIdValue(kModeFreeHyperFirst) &&
       skill_id <= SkillIdValue(kModeFreeHyperLast))) {
    return true;
  }
  return mode != BeastTamerMode::kNone && GetBeastTamerTree(skill_id) == mode;
}

bool IsBeastTamerFlying(const stat::TemporaryStats& temporary) {
  return temporary.GetReason(CharacterTemporaryStat::kNewFlying) ==
         SkillIdValue(SkillId::kBeastTamer3Fly);
}

bool IsDefensiveFormationFlying(const stat::TemporaryStats& temporary) {
  return IsBeastTamerFlying(temporary) &&
         temporary.GetExtra(CharacterTemporaryStat::kNewFlying,
                            kFlyDefensiveFormationExtra) ==
             SkillIdValue(SkillId::kBeastTamer3DefensiveFormation);
}

void RegisterBeastModeChanged(const BeastModeChangedHook hook) {
  BeastModeChangedHooks().push_back(hook);
}

void SetBeastTamerMode(user::User& user, const BeastTamerMode mode) {
  const int32_t held = user.buffs().temporary_stats().GetReason(
      CharacterTemporaryStat::kBeastMode);
  if (held != 0) {
    user.buffs().ResetTemporaryStat(held);
  }
  if (mode == BeastTamerMode::kNone) {
    return;
  }
  const int32_t skill_id =
      SkillIdValue(SkillId::kBeastTamerJrModeCancel) + std::to_underlying(mode);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kBeastMode, std::to_underlying(mode), *skill,
      std::max(user.skills().GetLearnedSkill(skill_id).level, 1), now);
  HoldUntilToggledOff(entry, now);
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamerJrModeCancel) {
  SetBeastTamerMode(user, BeastTamerMode::kNone);
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamerJrBearMode) {
  SetBeastTamerMode(user, BeastTamerMode::kBear);
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamerJrSnowLeopardMode) {
  SetBeastTamerMode(user, BeastTamerMode::kSnowLeopard);
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamerJrHawkMode) {
  SetBeastTamerMode(user, BeastTamerMode::kHawk);
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamerJrCatMode) {
  SetBeastTamerMode(user, BeastTamerMode::kCat);
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamerJrBearMode,
                   SkillEvent::kTemporaryStatSet) {
  OnModeSet(user, skill, event);
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamerJrSnowLeopardMode,
                   SkillEvent::kTemporaryStatSet) {
  OnModeSet(user, skill, event);
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamerJrHawkMode,
                   SkillEvent::kTemporaryStatSet) {
  OnModeSet(user, skill, event);
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamerJrCatMode,
                   SkillEvent::kTemporaryStatSet) {
  OnModeSet(user, skill, event);
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamerJrBearMode,
                   SkillEvent::kTemporaryStatEnded) {
  OnModeEnded(user, skill, event);
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamerJrSnowLeopardMode,
                   SkillEvent::kTemporaryStatEnded) {
  OnModeEnded(user, skill, event);
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamerJrHawkMode,
                   SkillEvent::kTemporaryStatEnded) {
  OnModeEnded(user, skill, event);
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamerJrCatMode,
                   SkillEvent::kTemporaryStatEnded) {
  OnModeEnded(user, skill, event);
}

// DoActiveSkill 0x154CD31 runs is_beast_tamer_skill_enabled_in_mode
LONEMS_JOB_SKILL_GATE(JobScope::Predicate(&job::IsBeastTamerJob)) {
  if (skill_id == 0) {
    return std::nullopt;
  }
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  const BeastTamerMode mode = GetBeastTamerMode(temporary);
  if (!IsUsableInMode(mode, skill_id)) {
    return "not usable in the animal mode";
  }
  if (mode == BeastTamerMode::kHawk &&
      std::ranges::contains(kFlyingOnlySkills, skill_id, SkillIdValue) &&
      !IsBeastTamerFlying(temporary)) {
    return "needs the Hawk's Fly";
  }
  if (skill_id == SkillIdValue(SkillId::kBeastTamer4MeowGoldCard) &&
      user.skills().IsSkillCoolingDown(
          SkillIdValue(SkillId::kBeastTamer4MeowCard),
          std::chrono::steady_clock::now())) {
    return "Meow Card is cooling down";
  }
  return std::nullopt;
}

// Its text: Stat +x % for the caster and the party
LONEMS_SKILL_BUFF(SkillId::kBeastTamerJrMapleGuardian,
                  {CharacterTemporaryStat::kIndieStatR, wz::SkillField::kX})

LONEMS_SKILL_HANDLER(SkillId::kBeastTamerJrBeastlyResolve) {
  CureMobDiseases(user);
}

LONEMS_JOB_EVENT(JobScope::Exact(job::Job::kBeastTamer4), JobEvent::kLevelUp) {
  SyncLevelGrants(user);
}

LONEMS_JOB_EVENT(JobScope::Exact(job::Job::kBeastTamer4),
                 JobEvent::kEnterField) {
  SyncLevelGrants(user);
}

LONEMS_JOB_EVENT(JobScope::Exact(job::Job::kBeastTamer4),
                 JobEvent::kJobChanged) {
  SyncLevelGrants(user);
}

}  // namespace lonems::game::skill

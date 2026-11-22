#include "game/skill/heroes/luminous/luminous.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>

#include "game/combat/combat.h"
#include "game/constants/job/luminous_constants.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_skills.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kLarknessStateSkill =
    SkillIdValue(SkillId::kLuminousJrSunfire);
constexpr int32_t kBlessOfDarknessSkill =
    SkillIdValue(SkillId::kLuminous2BlackBlessing);
constexpr size_t kLarknessNextModeSlot = 0;
constexpr size_t kLarknessEndSlot = 1;
constexpr size_t kLastBlessOfDarknessSlot = 0;
constexpr size_t kLuminousLastCombatSlot = 1;
// MDamageForPvM 0xD34740 adds LifeTidal extra0 when n is 1
constexpr int32_t kLifeTidalDamage = 1;
// MDamageForPvM 0xD34740 adds LifeTidal extra0 to critical rate for n 2
constexpr int32_t kLifeTidalCritical = 2;
constexpr size_t kLifeTidalRateExtra = 0;

constexpr std::array kLuminousBeginnerSkills = {
    SkillId::kLuminousJrInnerLight, SkillId::kLuminousJrFlashBlink,
    SkillId::kLuminousJrSpectralLight};
constexpr std::array kLuminousFirstSkills = {
    SkillId::kLuminousFlashShower, SkillId::kLuminousAbyssalDrop,
    SkillId::kLuminousLightAffinity, SkillId::kLuminousDarkAffinity};
constexpr std::array kLuminousSecondSkills = {
    SkillId::kLuminousJrSunfire, SkillId::kLuminousJrEclipse,
    SkillId::kLuminousJrChangeLightDarkMode};

void GrantLuminousSkill(user::User& user, const SkillId id) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(SkillIdValue(id));
  const auto* record = user.character_data().GetSkillRecord(SkillIdValue(id));
  if (entry != nullptr && entry->max_level() > 0 &&
      (record == nullptr || record->level < entry->max_level())) {
    std::ignore = user.skills().TeachSkill(SkillIdValue(id), entry->max_level(),
                                           std::nullopt);
  }
}

void GrantLuminousSkills(user::User& user) {
  const int32_t current_job = JobOf(user);
  for (const SkillId id : kLuminousBeginnerSkills) {
    if (id != SkillId::kLuminousJrSpectralLight ||
        current_job == job::JobId(job::Job::kLuminousJr)) {
      GrantLuminousSkill(user, id);
    }
  }
  if (current_job == job::JobId(job::Job::kLuminousJr)) {
    return;
  }
  for (const SkillId id : kLuminousFirstSkills) {
    GrantLuminousSkill(user, id);
  }
  if (!IsLarknessEnableJob(current_job)) {
    return;
  }
  for (const SkillId id : kLuminousSecondSkills) {
    GrantLuminousSkill(user, id);
  }
  if (current_job >= job::JobId(job::Job::kLuminous3)) {
    GrantLuminousSkill(user, SkillId::kLuminousJrEquilibrium219);
  }
  if (current_job >= job::JobId(job::Job::kLuminous4)) {
    GrantLuminousSkill(user, SkillId::kLuminousJrEquilibrium220);
  }
}

void RecordLarknessMode(user::User& user, const LarknessMode mode) {
  std::string_view key = "mix";
  if (mode == LarknessMode::kSunfire) {
    key = "light";
  } else if (mode == LarknessMode::kEclipse) {
    key = "dark";
  }
  if (user.character_data().GetQuestEx(constants::kLarknessQuestEx, key) !=
      "1") {
    user.quests().SetQuestEx(constants::kLarknessQuestEx, key, "1");
  }
}

void StartLarknessMode(user::User& user, const LarknessMode mode) {
  const auto learned = user.skills().GetLearnedSkill(std::to_underlying(mode));
  if (!learned.learned()) {
    return;
  }
  const auto now = stat::TemporaryStatClock::now();
  auto entry = MakeSkillTemporaryStat(CharacterTemporaryStat::kLarkness,
                                      constants::kLarknessModeValue,
                                      *learned.entry, learned.level, now);
  HoldUntilToggledOff(entry, now);
  user.skills().ClearSkillValues(kLarknessStateSkill);
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
  RecordLarknessMode(user, mode);
}

void MarkLuminousBattle(user::User& user,
                        const stat::TemporaryStatClock::time_point now) {
  std::ignore = user.skills().SetSkillValue(
      kBlessOfDarknessSkill, kLuminousLastCombatSlot, util::SteadyMillis(now));
}

void SetBlessOfDarkness(user::User& user, const int32_t count,
                        const stat::TemporaryStatClock::time_point now) {
  if (count <= 0) {
    user.buffs().ResetTemporaryStatByStat(
        CharacterTemporaryStat::kBlessOfDarkness);
    return;
  }
  const auto learned = user.skills().GetLearnedSkill(kBlessOfDarknessSkill);
  if (!learned.learned()) {
    return;
  }
  auto entry =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBlessOfDarkness, count,
                             *learned.entry, learned.level, now);
  HoldUntilToggledOff(entry, now);
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

void RestoreLarknessHp(user::User& user, const int32_t skill_id,
                       const LarknessMode mode) {
  const bool restores =
      (mode == LarknessMode::kEclipse &&
       combat::IsLarknessDarkSkill(skill_id)) ||
      (mode != LarknessMode::kNone && mode != LarknessMode::kEclipse &&
       combat::IsLarknessLightSkill(skill_id));
  if (!restores || user.dead()) {
    return;
  }
  const auto mode_skill =
      user.skills().GetLearnedSkill(std::to_underlying(mode));
  if (mode_skill.learned()) {
    user.stat().IncHp(util::ClampToInt32(int64_t{user.stat().basic_stat().mhp} *
                                         mode_skill.data().x() /
                                         util::kPercent32));
  }
}

void AddLarknessGauge(user::User& user, const int32_t skill_id,
                      const LarknessMode mode) {
  if (!IsLarknessEnableJob(JobOf(user)) || IsLuminousEquilibrium(user)) {
    return;
  }
  const bool light =
      combat::IsLarknessDarkSkill(skill_id) &&
      (mode == LarknessMode::kNone || mode == LarknessMode::kEclipse);
  const bool dark =
      combat::IsLarknessLightSkill(skill_id) &&
      (mode == LarknessMode::kNone || mode == LarknessMode::kSunfire);
  const auto attack = user.skills().GetLearnedSkill(skill_id);
  if ((!light && !dark) || !attack.learned()) {
    return;
  }
  int64_t amount =
      int64_t{attack.data().gauge()} *
      (util::kPercent32 + LearnedX(user, SkillId::kLuminous4DarknessMastery)) /
      util::kPercent32;
  if (skill_id == SkillIdValue(SkillId::kLuminous4Apocalypse)) {
    amount += LearnedValue(user, SkillId::kLuminous4ApocalypseRecharge,
                           &wz::SkillLevelData::gauge);
  }
  if (amount <= 0) {
    return;
  }
  stat::LarknessState state = user.buffs().temporary_stats().larkness();
  int32_t& gauge = light ? state.light_gauge : state.dark_gauge;
  gauge = static_cast<int32_t>(
      std::min(int64_t{gauge} + amount, int64_t{constants::kMaxLarknessGauge}));
  if (gauge < constants::kMaxLarknessGauge) {
    user.buffs().SetLarknessState(state);
    return;
  }
  int32_t& stack = light ? state.light_stack : state.dark_stack;
  stack = std::min(stack + 1, constants::kMaxLarknessStack);
  state.light_gauge = 0;
  state.dark_gauge = 0;
  user.buffs().SetLarknessState(state);
  const LarknessMode next =
      light ? LarknessMode::kSunfire : LarknessMode::kEclipse;
  if (JobOf(user) >= job::JobId(job::Job::kLuminous3) &&
      mode != LarknessMode::kNone) {
    EnterEquilibrium(user, next);
  } else {
    StartLarknessMode(user, next);
  }
}

bool IsNotLuminousJob(const int32_t current_job) {
  return !job::IsLuminousJob(current_job);
}

void EndLarknessIfDue(user::User& user) {
  if (!IsLarknessEnableJob(JobOf(user)) ||
      (GetLarknessMode(user) != LarknessMode::kNone &&
       !IsLuminousEquilibrium(user))) {
    return;
  }
  const int64_t end =
      user.skills().skill_values().Get(kLarknessStateSkill, kLarknessEndSlot);
  if (end == 0 || util::NowSteadyMillis() < end) {
    return;
  }
  const auto next = static_cast<LarknessMode>(user.skills().skill_values().Get(
      kLarknessStateSkill, kLarknessNextModeSlot));
  StartLarknessMode(user, next);
}

}  // namespace

bool IsLarknessEnableJob(const int32_t current_job) {
  return current_job / 10 == job::JobId(job::Job::kLuminous2) / 10;
}

LarknessMode GetLarknessMode(const user::User& user) {
  return static_cast<LarknessMode>(user.buffs().temporary_stats().GetReason(
      CharacterTemporaryStat::kLarkness));
}

bool IsLuminousEquilibrium(const user::User& user) {
  return combat::IsEquilibriumSkill(std::to_underlying(GetLarknessMode(user)));
}

std::optional<std::string_view> CheckLarknessSwitch(const user::User& user,
                                                    const LarknessMode target) {
  const auto& state = user.buffs().temporary_stats().larkness();
  const int32_t stacks =
      target == LarknessMode::kSunfire ? state.light_stack : state.dark_stack;
  if (!IsLarknessEnableJob(JobOf(user)) || stacks <= 0 ||
      GetLarknessMode(user) == target || IsLuminousEquilibrium(user) ||
      user.skills().IsSkillCoolingDown(
          SkillIdValue(SkillId::kLuminousJrChangeLightDarkMode),
          stat::TemporaryStatClock::now())) {
    user.socket().SendPacket(net::packets::user::ChangeLarknessStack(state));
    return "the Larkness mode cannot be switched yet";
  }
  return std::nullopt;
}

void EnterEquilibrium(user::User& user, const LarknessMode next,
                      const bool equalize) {
  const LarknessMode mode =
      equalize ? LarknessMode::kEqualize : LarknessMode::kEquilibrium;
  const auto learned = user.skills().GetLearnedSkill(std::to_underlying(mode));
  if (!learned.learned() || !IsLarknessEnableJob(JobOf(user))) {
    return;
  }
  const auto now = stat::TemporaryStatClock::now();
  auto entry = MakeSkillTemporaryStat(CharacterTemporaryStat::kLarkness,
                                      constants::kLarknessModeValue,
                                      *learned.entry, learned.level, now);
  int32_t seconds = learned.data().time();
  if (!equalize) {
    seconds += LearnedValue(user, SkillId::kLuminous4DarknessMastery,
                            &wz::SkillLevelData::time);
  }
  entry.duration_ms =
      util::ClampToInt32(int64_t{seconds} * util::kMillisPerSecond32);
  entry.expire = now + std::chrono::milliseconds(entry.duration_ms);
  std::ignore = user.skills().SetSkillValue(
      kLarknessStateSkill, kLarknessNextModeSlot, std::to_underlying(next));
  std::ignore = user.skills().SetSkillValue(
      kLarknessStateSkill, kLarknessEndSlot, util::SteadyMillis(entry.expire));
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
  RecordLarknessMode(user, mode);
}

void SwitchLarknessMode(user::User& user, const LarknessMode target) {
  stat::LarknessState state = user.buffs().temporary_stats().larkness();
  int32_t& stack =
      target == LarknessMode::kSunfire ? state.light_stack : state.dark_stack;
  stack = std::max(stack - 1, 0);
  state.light_gauge = 0;
  state.dark_gauge = 0;
  user.buffs().SetLarknessState(state);
  if (JobOf(user) >= job::JobId(job::Job::kLuminous3)) {
    EnterEquilibrium(user, target);
  } else {
    StartLarknessMode(user, target);
  }
  const auto key = user.skills().GetLearnedSkill(
      SkillIdValue(SkillId::kLuminousJrChangeLightDarkMode));
  if (key.learned()) {
    user.skills().SetSkillCooltime(key.entry->skill_id(), key.data().cooltime(),
                                   stat::TemporaryStatClock::now());
  }
}

void CastEqualize(user::User& user) {
  LarknessMode next = GetLarknessMode(user);
  if (IsLuminousEquilibrium(user)) {
    next = static_cast<LarknessMode>(user.skills().skill_values().Get(
        kLarknessStateSkill, kLarknessNextModeSlot));
  }
  if (next != LarknessMode::kSunfire && next != LarknessMode::kEclipse) {
    next = LarknessMode::kSunfire;
  }
  EnterEquilibrium(user, next, true);
}

int32_t LuminousAttackCooltime(const user::User& user,
                               const wz::SkillEntry& skill,
                               const int32_t level) {
  return IsLuminousEquilibrium(user) ? 0 : skill.GetLevelData(level).cooltime();
}

void UpdateLifeTidal(user::User& user) {
  const auto learned =
      user.skills().GetLearnedSkill(SkillIdValue(SkillId::kLuminous3LunarTide));
  if (!job::IsLuminousJob(JobOf(user)) || user.dead() || !learned.learned()) {
    return;
  }
  const auto& character = user.character_data().character_stat();
  const auto& basic = user.stat().basic_stat();
  const int32_t side =
      int64_t{character.mp} * basic.mhp > int64_t{character.hp} * basic.mmp
          ? kLifeTidalDamage
          : kLifeTidalCritical;
  const int32_t rate =
      side == kLifeTidalDamage ? learned.data().x() : learned.data().prop();
  const auto* held =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kLifeTidal);
  if (held != nullptr && held->reason == learned.entry->skill_id() &&
      held->value == side && held->extra[kLifeTidalRateExtra] == rate) {
    return;
  }
  const auto now = stat::TemporaryStatClock::now();
  auto entry = MakeSkillTemporaryStat(CharacterTemporaryStat::kLifeTidal, side,
                                      *learned.entry, learned.level, now);
  entry.extra[kLifeTidalRateExtra] = rate;
  HoldUntilToggledOff(entry, now);
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

void OnRequestSetBlessOfDarkness(
    user::User& user, const std::chrono::steady_clock::time_point now) {
  const auto learned = user.skills().GetLearnedSkill(kBlessOfDarknessSkill);
  if (!job::IsLuminousJob(JobOf(user)) || user.dead() || !learned.learned()) {
    return;
  }
  const int32_t count = user.buffs().temporary_stats().GetValue(
      CharacterTemporaryStat::kBlessOfDarkness);
  const int64_t last_combat = user.skills().skill_values().Get(
      kBlessOfDarknessSkill, kLuminousLastCombatSlot);
  const int64_t last_orb = user.skills().skill_values().Get(
      kBlessOfDarknessSkill, kLastBlessOfDarknessSlot);
  const int64_t now_ms = util::SteadyMillis(now);
  const int64_t interval =
      int64_t{learned.data().time()} * util::kMillisPerSecond32 -
      constants::kOrbIntervalSlack.count();
  if (count >= constants::kMaxBlessOfDarkness || last_combat == 0 ||
      now_ms - last_combat > constants::kLuminousBattleWindow.count() ||
      now_ms - last_orb < interval) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(kBlessOfDarknessSkill,
                                            kLastBlessOfDarknessSlot, now_ms);
  SetBlessOfDarkness(user, count + 1, now);
}

LONEMS_MIGRATED_SKILL_VALUES(SkillId::kLuminousJrSunfire);
LONEMS_MIGRATED_SKILL_VALUES(SkillId::kLuminous2BlackBlessing);

LONEMS_JOB_SKILL_GATE(JobScope::Predicate(IsNotLuminousJob)) {
  if (job::IsLuminousJob(skill_id / 10000)) {
    return "a Luminous skill requires a Luminous job";
  }
  return std::nullopt;
}

LONEMS_JOB_EVENT(JobScope::Predicate(job::IsLuminousJob),
                 JobEvent::kEnterField) {
  GrantLuminousSkills(user);
  EndLarknessIfDue(user);
  UpdateLifeTidal(user);
}

LONEMS_JOB_EVENT(JobScope::Predicate(job::IsLuminousJob),
                 JobEvent::kJobChanged) {
  GrantLuminousSkills(user);
  if (!IsLarknessEnableJob(JobOf(user))) {
    user.buffs().ResetTemporaryStatByStat(CharacterTemporaryStat::kLarkness);
    user.buffs().SetLarknessState({});
    user.skills().ClearSkillValues(kLarknessStateSkill);
  }
  UpdateLifeTidal(user);
}

LONEMS_JOB_EVENT(JobScope::Predicate(IsNotLuminousJob), JobEvent::kJobChanged) {
  if (!job::IsLuminousJob(event.job_changed.old_job)) {
    return;
  }
  constexpr std::array kLuminousStats = {
      CharacterTemporaryStat::kLarkness,
      CharacterTemporaryStat::kBlessOfDarkness,
      CharacterTemporaryStat::kLifeTidal, CharacterTemporaryStat::kStackBuff,
      CharacterTemporaryStat::kAntiMagicShell};
  for (const auto stat : kLuminousStats) {
    user.buffs().ResetTemporaryStatByStat(stat);
  }
  user.buffs().SetLarknessState({});
  user.skills().ClearSkillValues(kLarknessStateSkill);
  user.skills().ClearSkillValues(kBlessOfDarknessSkill);
}

LONEMS_SKILL_EVENT(SkillId::kLuminousJrSunfire, SkillEvent::kAttackResolved) {
  const auto& attack = event.attack_resolved;
  if (!IsLarknessEnableJob(JobOf(user)) || attack.result == nullptr ||
      attack.result->target_list().empty()) {
    return;
  }
  const LarknessMode mode = GetLarknessMode(user);
  RestoreLarknessHp(user, attack.skill_id, mode);
  AddLarknessGauge(user, attack.skill_id, mode);
}

LONEMS_SKILL_EVENT(SkillId::kLuminousJrSunfire,
                   SkillEvent::kTemporaryStatExpiring) {
  EndLarknessIfDue(user);
}

LONEMS_SKILL_EVENT(SkillId::kLuminousJrSunfire, SkillEvent::kDeath) {
  user.skills().ClearSkillValues(kLarknessStateSkill);
}

LONEMS_SKILL_EVENT(SkillId::kLuminous2BlackBlessing,
                   SkillEvent::kAttackResolved) {
  if (job::IsLuminousJob(JobOf(user))) {
    MarkLuminousBattle(user, stat::TemporaryStatClock::now());
  }
}

LONEMS_SKILL_EVENT(SkillId::kLuminous2BlackBlessing, SkillEvent::kHit) {
  if (!job::IsLuminousJob(JobOf(user)) || event.hit.damage_before_guard <= 0) {
    return;
  }
  const auto now = stat::TemporaryStatClock::now();
  MarkLuminousBattle(user, now);
  const int32_t count = user.buffs().temporary_stats().GetValue(
      CharacterTemporaryStat::kBlessOfDarkness);
  if (count > 0) {
    SetBlessOfDarkness(user, count - 1, now);
  }
}

LONEMS_SKILL_EVENT(SkillId::kLuminous3LunarTide, SkillEvent::kStatChanged) {
  UpdateLifeTidal(user);
}

LONEMS_SKILL_EVENT(SkillId::kLuminous3LunarTide, SkillEvent::kAttackResolved) {
  UpdateLifeTidal(user);
}

LONEMS_SKILL_EVENT(SkillId::kLuminous3LunarTide, SkillEvent::kEnterField) {
  UpdateLifeTidal(user);
}

}  // namespace lonems::game::skill

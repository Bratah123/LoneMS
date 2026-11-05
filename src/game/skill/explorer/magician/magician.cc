#include "game/skill/explorer/magician/magician.h"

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

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
// The 2001009 slot: the steady clock ms of the last accepted Teleport
constexpr size_t kTeleportAcceptedValue = 0;
// The Infinity slot: the steady clock ms of its next growth
constexpr size_t kInfinityNextGrowthValue = 0;
// The Arcane Aim slots: the hits in a row and the steady clock ms of the last
constexpr size_t kArcaneAimHitsValue = 0;
constexpr size_t kArcaneAimLastHitValue = 1;
// MDamageForPvM 0xD34740 adds Infinity n - 1 percent, so a cast starts at 1
constexpr int32_t kInfinityStartValue = 1;
// AntiMagicShell n counts the blocks used, so the icon shows y - n left
constexpr int32_t kAntiMagicShellUnused = 0;
// The Ice / Lightning barrier's n once a block opened its timed phase
constexpr int32_t kAntiMagicShellTimedPhase = 1;
// TemporaryStat AntiMagicShell u8 after r, no reader traced
constexpr int32_t kUnknownAntiMagicShellExtra = 0;
constexpr size_t kAntiMagicShellExtraIndex = 0;

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point at) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             at.time_since_epoch())
      .count();
}

void HealPercent(user::User& user, const int32_t percent) {
  const int64_t hp = int64_t{user.basic_stat().mhp} * percent / kPercent;
  const int64_t mp = int64_t{user.basic_stat().mmp} * percent / kPercent;
  if (hp > 0) {
    user.IncHp(util::ClampToInt32(hp));
  }
  if (mp > 0) {
    user.IncMp(util::ClampToInt32(mp));
  }
}

void ApplySkillStat(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level, const CharacterTemporaryStat stat,
                    const int32_t value) {
  const stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      stat, value, skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

void ApplyMeditation(user::User& user, const wz::SkillEntry& skill,
                     const int32_t level) {
  ApplySkillStat(user, skill, level, CharacterTemporaryStat::kIndieMAD,
                 skill.GetLevelData(level).indie_mad());
}

[[nodiscard]] int32_t ThunderColdSpreadTargets(const user::User& user) {
  const stat::LearnedSkill spread = user.GetLearnedSkill(
      SkillIdValue(SkillId::kArchmageThunderColdTeleportMasterySpread));
  return spread.learned() ? spread.data().target_plus() : 0;
}

void ApplyInfinity(user::User& user, const wz::SkillEntry& skill,
                   const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kInfinity,
                             kInfinityStartValue, skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.prop(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
  const auto next = std::chrono::duration_cast<std::chrono::milliseconds>(
      constants::kInfinityGrowInterval);
  std::ignore = user.SetSkillValue(skill.skill_id(), kInfinityNextGrowthValue,
                                   SteadyMillis(now) + next.count());
}

// OnTemporaryStatSet 0x16F14E0 keeps the icon for an Infinity-only LP 45
void GrowInfinity(user::User& user, const wz::SkillEntry& skill,
                  const int32_t level) {
  const stat::TemporaryStatEntry* held =
      user.temporary_stats().Get(CharacterTemporaryStat::kInfinity);
  if (held == nullptr || held->reason != skill.skill_id() || user.dead()) {
    user.ClearSkillValues(skill.skill_id());
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  const int64_t interval =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          constants::kInfinityGrowInterval)
          .count();
  const int64_t next =
      user.skill_values().Get(skill.skill_id(), kInfinityNextGrowthValue);
  if (next == 0) {
    std::ignore = user.SetSkillValue(skill.skill_id(), kInfinityNextGrowthValue,
                                     now_ms + interval);
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (now_ms < next || !data.valid()) {
    return;
  }
  std::ignore = user.SetSkillValue(skill.skill_id(), kInfinityNextGrowthValue,
                                   now_ms + interval);
  stat::TemporaryStatEntry grown = *held;
  grown.value = util::AddWrapped(grown.value, data.damage());
  user.SetTemporaryStat(std::span(&grown, 1));
  HealPercent(user, data.y());
}

// The String.wz text: after 3 hits in a row, a prop roll adds x up to y times
void StackArcaneAim(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level, const SkillEventData& event) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const field::Field* field = user.field();
  if (level <= 0 || result == nullptr || field == nullptr || user.dead() ||
      std::ranges::none_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           })) {
    return;
  }
  const int32_t skill_id = skill.skill_id();
  const int64_t now_ms = util::NowSteadyMillis();
  const int64_t chain_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(kArcaneAimStackTime)
          .count();
  int64_t hits = user.skill_values().Get(skill_id, kArcaneAimHitsValue);
  if (now_ms - user.skill_values().Get(skill_id, kArcaneAimLastHitValue) >
      chain_ms) {
    hits = 0;
  }
  hits = std::min<int64_t>(hits + 1, kArcaneAimHitsBeforeStack);
  std::ignore = user.SetSkillValue(skill_id, kArcaneAimHitsValue, hits);
  std::ignore = user.SetSkillValue(skill_id, kArcaneAimLastHitValue, now_ms);
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (hits < kArcaneAimHitsBeforeStack || data.x() <= 0 ||
      !RollSkillProp(*field, data.prop())) {
    return;
  }
  const stat::TemporaryStatEntry* held =
      user.temporary_stats().Get(CharacterTemporaryStat::kArcaneAim);
  const int32_t stacks =
      held != nullptr && held->reason == skill_id ? held->value / data.x() : 0;
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry aim = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kArcaneAim,
      std::min(stacks + 1, data.y()) * data.x(), skill, level, now);
  aim.duration_ms = util::ClampToInt32(chain_ms);
  aim.expire = now + kArcaneAimStackTime;
  aim.caster_only = true;
  user.SetTemporaryStat(std::span(&aim, 1));
}

// The String.wz text: a prop roll per target takes x percent of its max MP
void EatMobMp(user::User& user, const wz::SkillEntry& skill,
              const int32_t level, const SkillEventData& event) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const combat::AttackRequest* request = event.attack_resolved.request;
  field::Field* field = user.field();
  if (level <= 0 || result == nullptr || request == nullptr ||
      field == nullptr || user.dead()) {
    return;
  }
  const bool magic = request->type == combat::AttackType::kMagic ||
                     (request->type == combat::AttackType::kBody &&
                      IsTeleportMasterySkill(request->skill_id));
  if (!magic) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  int64_t eaten = 0;
  for (const combat::AttackTargetResult& target : result->target_list()) {
    mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        mob->mp() <= 0 || !RollSkillProp(*field, data.prop())) {
      continue;
    }
    const int64_t amount = std::min<int64_t>(
        mob->mp(), int64_t{mob->mob_template().max_mp()} * data.x() / kPercent);
    if (amount <= 0) {
      continue;
    }
    mob->DrainMp(util::ClampToInt32(amount), now);
    eaten += amount;
  }
  if (eaten > 0) {
    user.IncMp(util::ClampToInt32(eaten));
  }
}

void RaiseAntiMagicShell(user::User& user, const wz::SkillEntry& skill,
                         const int32_t level) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry shell =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAntiMagicShell,
                             kAntiMagicShellUnused, skill, level, now);
  HoldUntilToggledOff(shell, now);
  shell.extra[kAntiMagicShellExtraIndex] = kUnknownAntiMagicShellExtra;
  shell.caster_only = true;
  user.SetTemporaryStat(std::span(&shell, 1));
}

// DoActiveSkill_StatChange 0x154733F refuses a recast while n is above 0
std::optional<std::string_view> GateAntiMagicShell(const user::User& user) {
  if (user.temporary_stats().GetValue(CharacterTemporaryStat::kAntiMagicShell) >
      0) {
    return "AntiMagicShell n is above 0";
  }
  return std::nullopt;
}

[[nodiscard]] const stat::TemporaryStatEntry* FindOwnShell(
    const user::User& user, const int32_t skill_id) {
  const stat::TemporaryStatEntry* held =
      user.temporary_stats().Get(CharacterTemporaryStat::kAntiMagicShell);
  return held != nullptr && held->reason == skill_id ? held : nullptr;
}

[[nodiscard]] bool IsCriticalMobDisease(const CharacterTemporaryStat stat) {
  return std::ranges::contains(kCriticalMobDiseases, stat);
}

}  // namespace

void ApplyMagicGuard(user::User& user, const wz::SkillEntry& skill,
                     const int32_t level) {
  ApplySkillStat(user, skill, level, CharacterTemporaryStat::kMagicGuard,
                 skill.GetLevelData(level).x());
}

void ApplyMagicBooster(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  ApplySkillStat(user, skill, level, CharacterTemporaryStat::kBooster,
                 skill.GetLevelData(level).x());
}

void ApplyElementalDecrease(user::User& user, const wz::SkillEntry& skill,
                            const int32_t level) {
  ApplySkillStat(user, skill, level, CharacterTemporaryStat::kElementalReset,
                 skill.GetLevelData(level).x());
}

void ApplyTeleportMastery(user::User& user, const wz::SkillEntry& skill,
                          const int32_t level) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTeleportMasteryOn,
                             skill.GetLevelData(level).x(), skill, level, now);
  HoldUntilToggledOff(entry, now);
  entry.caster_only = true;
  user.SetTemporaryStat(std::span(&entry, 1));
}

void OpenTeleportWindow(user::User& user, const int32_t teleport_skill_id) {
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (temporary.GetValue(CharacterTemporaryStat::kTeleportMasteryOn) > 0 &&
      IsTeleportMasterySkill(
          temporary.GetReason(CharacterTemporaryStat::kTeleportMasteryOn))) {
    std::ignore = user.SetSkillValue(teleport_skill_id, kTeleportAcceptedValue,
                                     util::NowSteadyMillis());
  }
  SkillEventData teleported;
  teleported.teleported = {.skill_id = teleport_skill_id,
                           .from_x = user.position().x,
                           .from_y = user.position().y};
  RunSkillEvents(user, SkillEvent::kTeleported, teleported);
}

void ExpireTeleportWindow(user::User& user, const int32_t teleport_skill_id) {
  const int64_t accepted =
      user.skill_values().Get(teleport_skill_id, kTeleportAcceptedValue);
  if (accepted > 0 && util::NowSteadyMillis() - accepted >
                          constants::kTeleportMasteryWindow.count()) {
    user.ClearSkillValues(teleport_skill_id);
  }
}

combat::AttackGate GateTeleportMastery(
    user::User& user, const combat::AttackRequest& request,
    const wz::SkillLevelData& data,
    const std::chrono::steady_clock::time_point now,
    const int32_t teleport_skill_id, const int32_t extra_targets) {
  using combat::AttackGateResult;
  if (request.type != combat::AttackType::kBody) {
    return {.result = AttackGateResult::kRefuse,
            .reason = "a Teleport Mastery hit comes only as a CP 108"};
  }
  const int64_t accepted =
      user.skill_values().Get(teleport_skill_id, kTeleportAcceptedValue);
  if (accepted == 0 || SteadyMillis(now) - accepted >
                           constants::kTeleportMasteryWindow.count()) {
    return {.result = AttackGateResult::kRefuse,
            .reason = "no accepted Teleport within its window"};
  }
  user.ClearSkillValues(teleport_skill_id);
  if (std::cmp_greater(request.target_count,
                       util::AddWrapped(data.mob_count(), extra_targets))) {
    return {.result = AttackGateResult::kRefuse,
            .reason = "more targets than its mobCount"};
  }
  return {.result = AttackGateResult::kAllow, .reason = {}};
}

void StunTeleportMasteryTargets(const user::User& user,
                                const combat::AttackRequest& request,
                                const wz::SkillLevelData& data,
                                const combat::AttackResult& result) {
  const std::array stun = {mob::MobTemporaryStatEntry{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(data.time())}};
  SetHitMobStatus(user, result, stun, data.sub_prop(), false);
}

LONEMS_SKILL_HANDLER(SkillId::kMagicianMagicGuard) {
  ApplyMagicGuard(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMagicianTeleport) {
  OpenTeleportWindow(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kMagicianTeleport, SkillEvent::kFieldTick) {
  ExpireTeleportWindow(user, skill.skill_id());
}

LONEMS_SKILL_HANDLER(SkillId::kWizardFirePoisonMagicBooster) {
  ApplyMagicBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kWizardThunderColdMagicBooster) {
  ApplyMagicBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kClericMagicBooster) {
  ApplyMagicBooster(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kWizardFirePoisonMeditation) {
  ApplyMeditation(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kWizardThunderColdMeditation) {
  ApplyMeditation(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMageFirePoisonElementalDecrease) {
  ApplyElementalDecrease(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMageThunderColdElementalDecrease) {
  ApplyElementalDecrease(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMageFirePoisonTeleportMastery) {
  ApplyTeleportMastery(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMageThunderColdTeleportMastery) {
  ApplyTeleportMastery(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kPriestTeleportMastery) {
  ApplyTeleportMastery(user, skill, level);
}

LONEMS_ATTACK_GATE(SkillId::kMageFirePoisonTeleportMastery) {
  return GateTeleportMastery(user, request, skill, now,
                             SkillIdValue(SkillId::kMagicianTeleport), 0);
}

LONEMS_ATTACK_GATE(SkillId::kMageThunderColdTeleportMastery) {
  return GateTeleportMastery(user, request, skill, now,
                             SkillIdValue(SkillId::kMagicianTeleport),
                             ThunderColdSpreadTargets(user));
}

LONEMS_ATTACK_GATE(SkillId::kPriestTeleportMastery) {
  return GateTeleportMastery(user, request, skill, now,
                             SkillIdValue(SkillId::kMagicianTeleport), 0);
}

// The String.wz text: the stun roll, then the burn. Burning Magic lengthens it
LONEMS_ATTACK_HANDLER(SkillId::kMageFirePoisonTeleportMastery) {
  StunTeleportMasteryTargets(user, request, skill, result);
  const stat::LearnedSkill burning =
      user.GetLearnedSkill(SkillIdValue(SkillId::kMageFirePoisonBurningMagic));
  BurnHitMobs(
      user, result,
      SkillBurn{.skill_id = request.skill_id,
                .lines = std::max(skill.attack_count(), 1),
                .dot = skill.dot(),
                .interval_seconds = skill.dot_interval(),
                .time_seconds = skill.dot_time() +
                                (burning.learned() ? burning.data().x() : 0),
                .max_super_pos = 0});
}

LONEMS_ATTACK_HANDLER(SkillId::kMageThunderColdTeleportMastery) {
  StunTeleportMasteryTargets(user, request, skill, result);
}

LONEMS_ATTACK_HANDLER(SkillId::kPriestTeleportMastery) {
  StunTeleportMasteryTargets(user, request, skill, result);
}

LONEMS_SKILL_HANDLER(SkillId::kArchmageFirePoisonInfinity) {
  ApplyInfinity(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kArchmageThunderColdInfinity) {
  ApplyInfinity(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kBishopInfinity) {
  ApplyInfinity(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kArchmageFirePoisonInfinity,
                   SkillEvent::kFieldTick) {
  GrowInfinity(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kArchmageThunderColdInfinity,
                   SkillEvent::kFieldTick) {
  GrowInfinity(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kBishopInfinity, SkillEvent::kFieldTick) {
  GrowInfinity(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kArchmageFirePoisonArcaneAim,
                   SkillEvent::kAttackResolved) {
  StackArcaneAim(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kArchmageThunderColdArcaneAim,
                   SkillEvent::kAttackResolved) {
  StackArcaneAim(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kBishopArcaneAim, SkillEvent::kAttackResolved) {
  StackArcaneAim(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kWizardFirePoisonMpEater,
                   SkillEvent::kAttackResolved) {
  EatMobMp(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kWizardThunderColdMpEater,
                   SkillEvent::kAttackResolved) {
  EatMobMp(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kClericMpEater, SkillEvent::kAttackResolved) {
  EatMobMp(user, skill, level, event);
}

LONEMS_SKILL_HANDLER(SkillId::kMageFirePoisonElementalAdaptationFirePoison) {
  RaiseAntiMagicShell(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMageThunderColdElementalAdaptationIceLightning) {
  RaiseAntiMagicShell(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kPriestDivineProtection) {
  RaiseAntiMagicShell(user, skill, level);
}

LONEMS_SKILL_USE_GATE(SkillId::kMageFirePoisonElementalAdaptationFirePoison) {
  return GateAntiMagicShell(user);
}

LONEMS_SKILL_USE_GATE(
    SkillId::kMageThunderColdElementalAdaptationIceLightning) {
  return GateAntiMagicShell(user);
}

LONEMS_SKILL_USE_GATE(SkillId::kPriestDivineProtection) {
  return GateAntiMagicShell(user);
}

// Its text: the cooltime starts only when a regeneration fails
LONEMS_SKILL_COOLTIME(SkillId::kMageFirePoisonElementalAdaptationFirePoison) {
  return 0;
}

// Its text: the cooltime starts when the barrier blocks
LONEMS_SKILL_COOLTIME(
    SkillId::kMageThunderColdElementalAdaptationIceLightning) {
  return 0;
}

// Its text: a block costs x percent of max MP, a prop roll regenerates it
LONEMS_SKILL_EVENT(SkillId::kMageFirePoisonElementalAdaptationFirePoison,
                   SkillEvent::kDiseaseIncoming) {
  const stat::TemporaryStatEntry* held = FindOwnShell(user, skill.skill_id());
  if (held == nullptr || !IsCriticalMobDisease(event.disease_incoming.stat)) {
    return;
  }
  event.disease_incoming.prevented = true;
  stat::TemporaryStatEntry shell = *held;
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t mp = int64_t{user.basic_stat().mmp} * data.x() / kPercent;
  if (mp > 0) {
    user.IncMp(-util::ClampToInt32(mp));
  }
  const field::Field* field = user.field();
  if (shell.value < data.y() && field != nullptr &&
      RollSkillProp(*field, data.prop())) {
    ++shell.value;
    user.SetTemporaryStat(std::span(&shell, 1));
    return;
  }
  user.ResetTemporaryStat(skill.skill_id());
  user.SetSkillCooltime(skill.skill_id(), data.cooltime(),
                        std::chrono::steady_clock::now());
}

// Its text: a block opens time s that block every disease, and the cooltime
LONEMS_SKILL_EVENT(SkillId::kMageThunderColdElementalAdaptationIceLightning,
                   SkillEvent::kDiseaseIncoming) {
  const stat::TemporaryStatEntry* held = FindOwnShell(user, skill.skill_id());
  if (held == nullptr) {
    return;
  }
  if (held->value >= kAntiMagicShellTimedPhase) {
    event.disease_incoming.prevented = true;
    return;
  }
  if (!IsCriticalMobDisease(event.disease_incoming.stat)) {
    return;
  }
  event.disease_incoming.prevented = true;
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  stat::TemporaryStatEntry shell =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAntiMagicShell,
                             kAntiMagicShellTimedPhase, skill, level, now);
  shell.extra[kAntiMagicShellExtraIndex] = kUnknownAntiMagicShellExtra;
  shell.caster_only = true;
  user.SetTemporaryStat(std::span(&shell, 1));
  user.SetSkillCooltime(skill.skill_id(), skill.GetLevelData(level).cooltime(),
                        now);
}

// Its text: the barrier resists one critical disease
LONEMS_SKILL_EVENT(SkillId::kPriestDivineProtection,
                   SkillEvent::kDiseaseIncoming) {
  if (FindOwnShell(user, skill.skill_id()) == nullptr ||
      !IsCriticalMobDisease(event.disease_incoming.stat)) {
    return;
  }
  event.disease_incoming.prevented = true;
  user.ResetTemporaryStat(skill.skill_id());
}

LONEMS_SKILL_HANDLER(SkillId::kArchmageFirePoisonMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kArchmageThunderColdMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kBishopMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
  UpdateBlessedEnsemble(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits));
}

LONEMS_SKILL_HANDLER(SkillId::kArchmageFirePoisonEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kArchmageThunderColdEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kBishopEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
  UpdateBlessedEnsemble(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits));
}

LONEMS_SKILL_HANDLER(SkillId::kArchmageFirePoisonHeroWill) {
  CureMobDiseases(user);
}

LONEMS_SKILL_HANDLER(SkillId::kArchmageThunderColdHeroWill) {
  CureMobDiseases(user);
}

LONEMS_SKILL_HANDLER(SkillId::kBishopHeroWill) { CureMobDiseases(user); }

}  // namespace lonems::game::skill

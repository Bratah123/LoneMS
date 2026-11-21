#include "game/skill/cygnus/striker/striker.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

[[nodiscard]] stat::LearnedSkill GetLightningElemental(const user::User& user) {
  return user.GetLearnedSkill(
      SkillIdValue(SkillId::kStrikerLightningElemental));
}

// Lightning Elemental's x, Primal Bolt's while StrikerHyperElectric is set
[[nodiscard]] int32_t GetIgnoreDefPerLightningStack(
    const user::User& user, const stat::LearnedSkill& elemental) {
  const stat::LearnedSkill bolt =
      user.GetLearnedSkill(SkillIdValue(SkillId::kStriker4PrimalBolt));
  return IsPrimalBoltActive(user) && bolt.learned() ? bolt.data().x()
                                                    : elemental.data().x();
}

[[nodiscard]] const stat::TemporaryStatEntry* FindLightningStack(
    const user::User& user) {
  const stat::TemporaryStatEntry* held =
      user.temporary_stats().Get(CharacterTemporaryStat::kIgnoreTargetDEF);
  return held != nullptr &&
                 held->reason ==
                     SkillIdValue(SkillId::kStrikerLightningElemental)
             ? held
             : nullptr;
}

template <typename Read>
[[nodiscard]] int32_t SumLightningStackSkills(const user::User& user,
                                              const Read read) {
  int32_t total = 0;
  for (const SkillId id : kLightningStackSkills) {
    const stat::LearnedSkill learned = user.GetLearnedSkill(SkillIdValue(id));
    if (learned.learned()) {
      total += read(learned.data());
    }
  }
  return total;
}

}  // namespace

bool IsPrimalBoltActive(const user::User& user) {
  return user.temporary_stats().GetValue(
             CharacterTemporaryStat::kStrikerHyperElectric) != 0;
}

int32_t GetLightningStacks(const user::User& user) {
  const stat::TemporaryStatEntry* held = FindLightningStack(user);
  return held != nullptr ? held->extra[kLightningStackCountExtra] : 0;
}

int32_t GetLightningStackCap(const user::User& user) {
  return SumLightningStackSkills(
      user, [](const wz::SkillLevelData& data) { return data.v(); });
}

int32_t GetLightningStackProp(const user::User& user) {
  return SumLightningStackSkills(
      user, [](const wz::SkillLevelData& data) { return data.prop(); });
}

void SetLightningStacks(user::User& user, const int32_t stacks) {
  const stat::LearnedSkill elemental = GetLightningElemental(user);
  if (stacks <= 0 || !elemental.learned()) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry stack = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIgnoreTargetDEF,
      stacks * GetIgnoreDefPerLightningStack(user, elemental), *elemental.entry,
      elemental.level, now);
  // Its text: the Lightning buff lasts y seconds, the elemental time seconds
  stack.duration_ms = util::ClampToInt32(int64_t{elemental.data().y()} *
                                         util::kMillisPerSecond32);
  stack.expire = now + std::chrono::milliseconds(stack.duration_ms);
  stack.extra[kLightningStackCountExtra] = stacks;
  user.SetTemporaryStat(std::span(&stack, 1));
}

void ResendLightningStacks(user::User& user) {
  const stat::TemporaryStatEntry* held = FindLightningStack(user);
  const stat::LearnedSkill elemental = GetLightningElemental(user);
  if (held == nullptr || !elemental.learned()) {
    return;
  }
  stat::TemporaryStatEntry stack = *held;
  stack.value = stack.extra[kLightningStackCountExtra] *
                GetIgnoreDefPerLightningStack(user, elemental);
  if (stack.value != held->value) {
    user.SetTemporaryStat(std::span(&stack, 1));
  }
}

int32_t SpendLightningStacks(user::User& user) {
  const int32_t stacks = GetLightningStacks(user);
  if (stacks > 0) {
    user.ResetTemporaryStatByStat(CharacterTemporaryStat::kIgnoreTargetDEF);
  }
  return stacks;
}

combat::AttackGate CheckLightningSpendGate(const user::User& user,
                                           const wz::SkillLevelData& skill) {
  if (!IsPrimalBoltActive(user) && GetLightningStacks(user) < skill.x()) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "fewer Lightning stacks than the skill needs"};
  }
  return {.result = combat::AttackGateResult::kAllow, .reason = {}};
}

int32_t GetLightningSpendCooltime(const user::User& user,
                                  const wz::SkillEntry& skill,
                                  const int32_t level) {
  return IsPrimalBoltActive(user) ? 0 : skill.GetLevelData(level).cooltime();
}

void SpendLightningStacksIntoDamage(user::User& user,
                                    const combat::AttackRequest& request,
                                    const wz::SkillLevelData& skill) {
  if (IsPrimalBoltActive(user)) {
    return;
  }
  const int32_t spent = SpendLightningStacks(user);
  if (spent <= 0 || skill.y() <= 0 || skill.time() <= 0) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const int32_t duration_ms =
      util::ClampToInt32(int64_t{skill.time()} * util::kMillisPerSecond32);
  const stat::TemporaryStatEntry damage{
      .stat = CharacterTemporaryStat::kIndieDamR,
      .value = spent * skill.y(),
      .reason = request.skill_id,
      .duration_ms = duration_ms,
      .expire = now + std::chrono::milliseconds(duration_ms),
      .start = now,
      .extra =
          stat::GetResetTemporaryStatExtra(CharacterTemporaryStat::kIndieDamR)};
  user.SetTemporaryStat(std::span(&damage, 1));
}

// UpdateRepeatSkillEffect 0x146123F draws it while r is 15001022 and n is set
LONEMS_SKILL_HANDLER(SkillId::kStrikerLightningElemental) {
  const stat::TemporaryStatEntry element =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kCygnusElementSkill,
                             constants::kCygnusElementActive, skill, level,
                             stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&element, 1));
}

// TryRegisterTeleport 0x14D0C40 moves the user, then sends the CP 143 blink
LONEMS_SKILL_HANDLER(SkillId::kStrikerFlash) {
  SkillEventData teleported;
  teleported.teleported = {.skill_id = skill.skill_id(),
                           .from_x = user.position().x,
                           .from_y = user.position().y};
  RunSkillEvents(user, SkillEvent::kTeleported, teleported);
}

// No client code raises the stack. Its text: prop percent on an attack
LONEMS_SKILL_EVENT(SkillId::kStrikerLightningElemental,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const field::Field* field = user.field();
  if (level <= 0 || attack.result == nullptr || field == nullptr ||
      user.dead() || attack.result->target_list().empty() ||
      std::ranges::contains(kNoLightningStackSkills,
                            static_cast<SkillId>(attack.skill_id)) ||
      user.temporary_stats().GetReason(
          CharacterTemporaryStat::kCygnusElementSkill) != skill.skill_id() ||
      !RollSkillProp(*field, GetLightningStackProp(user))) {
    return;
  }
  const int32_t cap = GetLightningStackCap(user);
  const int32_t stacks = GetLightningStacks(user);
  if (stacks < cap) {
    SetLightningStacks(user, stacks + 1);
    return;
  }
  // A full stack only restarts its timer, which the client has from LP 45
  const stat::TemporaryStatEntry* held = FindLightningStack(user);
  if (held != nullptr && stat::TemporaryStatClock::now() - held->start >=
                             constants::kLightningStackRefreshInterval) {
    SetLightningStacks(user, cap);
  }
}

}  // namespace lonems::game::skill

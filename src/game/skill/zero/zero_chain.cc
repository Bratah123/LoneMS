#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/zero_constants.h"
#include "game/job/job.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/zero/zero.h"
#include "game/stat/basic_stat.h"
#include "user/user.h"
#include "util/time.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;

constexpr int32_t kDualCombat = SkillIdValue(SkillId::kZeroJrDualCombat1270);
constexpr int32_t kChainSkill = SkillIdValue(SkillId::kZero1MoonStrike);
constexpr int64_t kFollowUpCountBase = 4;
constexpr int64_t kTwisterParentBase = 4;
// Above Wind Cutter's mobCount 8, the most twisters one attack throws
constexpr int64_t kTwisterCountBase = 16;
// The receive jitter a CP 311 assist window allows past its 3 s
constexpr std::chrono::milliseconds kAssistSlack{300};
// How long a parent hit's follow-up may take to arrive
constexpr std::chrono::milliseconds kFollowUpWindow{2000};
// How long after its parent attack a twister's CP 257 may arrive
constexpr std::chrono::milliseconds kTwisterWindow{1000};

struct FollowUp {
  SkillId parent;
  SkillId child;
  int64_t count = 1;
};
// Skill.wz addAttack isAuto children and get_zero_air_skill 0xC6D7F0 blades
constexpr auto kFollowUps = std::to_array<FollowUp>({
    {.parent = SkillId::kZero1ShadowStrike,
     .child = SkillId::kZero1ShadowStrikeBlade},
    {.parent = SkillId::kZero2AdvancedSpinCutter,
     .child = SkillId::kZero2AdvancedSpinCutterSpiritSword},
    {.parent = SkillId::kZero3AdvancedWheelWind,
     .child = SkillId::kZero3AdvancedBladeTempestDrawIn},
    {.parent = SkillId::kZero3GrandRollingCross,
     .child = SkillId::kZero3GrandRollingCrossBlade},
    // Its isAuto blade and its air blade share the id
    {.parent = SkillId::kZero3AdvancedRollingAssault,
     .child = SkillId::kZero3AdvancedRollingAssaultBlade,
     .count = 2},
    {.parent = SkillId::kZero4EarthBreak,
     .child = SkillId::kZero4EarthBreakShockWave},
    {.parent = SkillId::kZero4AdvancedEarthBreak,
     .child = SkillId::kZero4AdvancedEarthBreakShockWave},
});

struct TwisterParent {
  SkillId parent;
  std::array<SkillId, 2> twisters;
  // TryDoingMeleeAttack 0x1580455 throws one at each mob, not one an attack
  bool one_per_target = false;
};
// CUserLocal::ThrowGrenade 0x14CC4E0 throws these right after the attacks
constexpr auto kTwisterParents = std::to_array<TwisterParent>({
    {.parent = SkillId::kZero4WindCutter,
     .twisters = {SkillId::kZero4WindCutterTwister,
                  SkillId::kZero4WindCutterTwister},
     .one_per_target = true},
    {.parent = SkillId::kZero4StormBreak,
     .twisters = {SkillId::kZero4StormBreakTwister,
                  SkillId::kZero4AdvancedStormBreakTwister}},
    {.parent = SkillId::kZero4AdvancedStormBreak,
     .twisters = {SkillId::kZero4AdvancedStormBreakTwister,
                  SkillId::kZero4StormBreakTwister}},
});
static_assert(std::cmp_less(kTwisterParents.size(), kTwisterParentBase));

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point time) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             time.time_since_epoch())
      .count();
}

[[nodiscard]] bool IsZeroUser(const user::User& user) {
  return job::IsZeroJob(user.character_data().character_stat().job);
}

void OpenFollowUp(user::User& user, const int32_t child, const int64_t count) {
  std::ignore = user.SetSkillValue(kChainSkill, kZeroFollowUpValue,
                                   (child * kFollowUpCountBase) + count);
  std::ignore =
      user.SetSkillValue(kChainSkill, kZeroFollowUpDeadlineValue,
                         util::NowSteadyMillis() + kFollowUpWindow.count());
}

[[nodiscard]] bool TakeFollowUp(user::User& user, const int32_t skill_id,
                                const int64_t now_ms) {
  const int64_t ticket =
      user.skill_values().Get(kChainSkill, kZeroFollowUpValue);
  if (ticket / kFollowUpCountBase != skill_id ||
      ticket % kFollowUpCountBase <= 0 ||
      now_ms >
          user.skill_values().Get(kChainSkill, kZeroFollowUpDeadlineValue)) {
    return false;
  }
  std::ignore = user.SetSkillValue(kChainSkill, kZeroFollowUpValue, ticket - 1);
  return true;
}

[[nodiscard]] bool IsFollowUpOnly(const int32_t skill_id) {
  return std::ranges::any_of(kFollowUps, [skill_id](const FollowUp& follow_up) {
    return SkillIdValue(follow_up.child) == skill_id;
  });
}

void OpenTwister(user::User& user, const int32_t parent,
                 const int64_t targets) {
  for (size_t index = 0; index < kTwisterParents.size(); ++index) {
    if (SkillIdValue(kTwisterParents[index].parent) != parent) {
      continue;
    }
    const int64_t count =
        kTwisterParents[index].one_per_target
            ? std::clamp<int64_t>(targets, 0, kTwisterCountBase - 1)
            : 1;
    const int64_t deadline = util::NowSteadyMillis() + kTwisterWindow.count();
    const int64_t ticket =
        (((deadline * kTwisterCountBase) + count) * kTwisterParentBase) +
        static_cast<int64_t>(index) + 1;
    std::ignore = user.SetSkillValue(kChainSkill, kZeroTwisterValue,
                                     count > 0 ? ticket : 0);
    return;
  }
}

std::optional<combat::AttackReach> TakeTwister(
    user::User& user, const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) {
  const int64_t ticket =
      user.skill_values().Get(kChainSkill, kZeroTwisterValue);
  const int64_t slot = ticket % kTwisterParentBase;
  const int64_t count = (ticket / kTwisterParentBase) % kTwisterCountBase;
  const int64_t deadline = ticket / kTwisterParentBase / kTwisterCountBase;
  if (slot <= 0 || std::cmp_greater(slot, kTwisterParents.size()) ||
      count <= 0 || SteadyMillis(now) > deadline) {
    return std::nullopt;
  }
  const TwisterParent& parent = kTwisterParents[static_cast<size_t>(slot - 1)];
  if (!std::ranges::contains(parent.twisters, static_cast<SkillId>(skill_id))) {
    return std::nullopt;
  }
  std::ignore = user.SetSkillValue(kChainSkill, kZeroTwisterValue,
                                   count > 1 ? ticket - kTwisterParentBase : 0);
  const stat::LearnedSkill thrower =
      user.GetLearnedSkill(SkillIdValue(parent.parent));
  return thrower.learned() ? combat::GetAttackReach(thrower.data())
                           : combat::AttackReach{};
}

[[maybe_unused]] const bool kTwistersRegistered = [] {
  for (const SkillId twister :
       {SkillId::kZero4WindCutterTwister, SkillId::kZero4StormBreakTwister,
        SkillId::kZero4AdvancedStormBreakTwister}) {
    combat::RegisterPaidGrenade(SkillIdValue(twister), &TakeTwister);
  }
  return true;
}();

// CUserZeroSub sends the standby form's assist with no cost or cooltime check
[[nodiscard]] bool IsFreeAssist(const user::User& user,
                                const combat::AttackRequest& request,
                                const int64_t now_ms) {
  const int64_t last_tag =
      user.skill_values().Get(kDualCombat, kZeroLastTagValue);
  return IsZeroUser(user) && last_tag != 0 &&
         !IsZeroMainFormSkill(user, request.skill_id) &&
         now_ms - last_tag <=
             (constants::kZeroTagAssistWindow + kAssistSlack).count();
}

AttackGate GateZeroAttack(user::User& user,
                          const combat::AttackRequest& request,
                          const std::chrono::steady_clock::time_point now) {
  constexpr AttackGate kFree{.result = AttackGateResult::kAllowFree,
                             .reason = {}};
  const int64_t now_ms = SteadyMillis(now);
  if (request.zero_tag != 0) {
    return IsFreeAssist(user, request, now_ms) ? kFree : AttackGate{};
  }
  if (TakeFollowUp(user, request.skill_id, now_ms)) {
    return kFree;
  }
  if (IsFollowUpOnly(request.skill_id)) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "no accepted parent hit opened this follow-up"};
  }
  return AttackGate{};
}

}  // namespace

// Opens what a parent's accepted hit lets follow it free
LONEMS_SKILL_EVENT(SkillId::kZeroJrDualCombat1270,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (attack.request == nullptr || attack.request->area_dot ||
      !IsZeroUser(user)) {
    return;
  }
  OpenTwister(user, attack.skill_id, attack.request->target_count);
  if (attack.request->zero_tag != 0) {
    return;
  }
  const auto* const found = std::ranges::find(
      kFollowUps, static_cast<SkillId>(attack.skill_id), &FollowUp::parent);
  if (found != kFollowUps.end()) {
    OpenFollowUp(user, SkillIdValue(found->child), found->count);
  }
}

// TryRegisterTeleport 0x14D0C40 sends this paid CP 229, then its CP 105
LONEMS_SKILL_HANDLER(SkillId::kZero1ShadowStrike) {
  OpenFollowUp(user, skill.skill_id(), 1);
}

#define LONEMS_ZERO_ATTACK_GATE(skill_id) \
  LONEMS_ATTACK_GATE(skill_id) { return GateZeroAttack(user, request, now); }

LONEMS_ZERO_ATTACK_GATE(SkillId::kZero1AirRaid)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero1AirRiot)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero1PiercingThrust)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero1ShadowStrike)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero1ShadowStrikeBlade)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero1RisingSlash)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero1MoonStrike)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero2SpinCutter)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero2AdvancedSpinCutter)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero2AdvancedSpinCutterSpiritSword)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero2FlashCut)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero2FlashAssault)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero3AdvancedBladeTempestDrawIn)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero3GrandRollingCross)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero3GrandRollingCrossBlade)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero3RollingAssault)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero3AdvancedRollingAssault)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero3AdvancedRollingAssaultBlade)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero3SpinDriver)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero3RollingCross)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4FallingStar)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4FallingStarShockWave)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4EarthBreak)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4EarthBreakShockWave)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4AdvancedEarthBreak)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4AdvancedEarthBreakShockWave)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4WindStriker)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4StormBreak)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4AdvancedStormBreak)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4GigaCrash)
LONEMS_ZERO_ATTACK_GATE(SkillId::kZero4WindCutter)

}  // namespace lonems::game::skill

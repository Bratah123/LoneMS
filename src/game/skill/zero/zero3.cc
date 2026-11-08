#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/skill/zero/zero.h"
#include "game/skill/zero/zero_book.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;

// MobStat::DecodeTemporary 0xD293A0 u32 -> MobStat+72 cPDR_, the stack count
constexpr size_t kPdrStackExtra = 0;

// SkillValues of the keydown: the full seconds of the hold already paid
constexpr size_t kWheelWindPaidSecondsValue = 0;
// SkillValues of the keydown: the steady ms the paid hold started at
constexpr size_t kWheelWindHoldStartValue = 1;

[[nodiscard]] bool IsHitTarget(const field::Field& field,
                               const combat::AttackTargetResult& target) {
  const mob::Mob* mob = field.mob_pool().Find(target.mob_id);
  return !target.killed && target.damage > 0 && mob != nullptr && !mob->dead();
}

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point time) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             time.time_since_epoch())
      .count();
}

// Each second of a hold costs forceCon once, not each 100 ms attack
AttackGate PayWheelWindSeconds(
    user::User& user, const combat::AttackRequest& request,
    const wz::SkillLevelData& skill,
    const std::chrono::steady_clock::time_point now) {
  const std::optional<combat::KeydownHold>& hold = user.keydown_hold();
  if (!hold || hold->skill_id != request.skill_id) {
    return AttackGate{};
  }
  const int64_t started = SteadyMillis(hold->started);
  const SkillValues& values = user.skill_values();
  int64_t paid = 0;
  if (values.Get(request.skill_id, kWheelWindHoldStartValue) == started) {
    paid = values.Get(request.skill_id, kWheelWindPaidSecondsValue);
  }
  const std::chrono::steady_clock::time_point end =
      hold->released ? std::min(*hold->released, now) : now;
  const int64_t due =
      std::chrono::duration_cast<std::chrono::seconds>(end - hold->started)
          .count();
  if (due > paid) {
    const int64_t cost = (due - paid) * std::max(skill.force_con(), 0);
    if (cost > user.character_data().character_stat().mp) {
      return AttackGate{.result = AttackGateResult::kRefuse,
                        .reason = "too little Time Force for the hold"};
    }
    user.IncMp(-static_cast<int32_t>(cost));
    paid = due;
  }
  std::ignore =
      user.SetSkillValue(request.skill_id, kWheelWindHoldStartValue, started);
  std::ignore =
      user.SetSkillValue(request.skill_id, kWheelWindPaidSecondsValue, paid);
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

}  // namespace

LONEMS_ATTACK_GATE(SkillId::kZero3WheelWind) {
  return PayWheelWindSeconds(user, request, skill, now);
}

LONEMS_ATTACK_GATE(SkillId::kZero3AdvancedWheelWind) {
  return PayWheelWindSeconds(user, request, skill, now);
}

// Its text: a Beta hit splits armor at prop %, y % defense a stack, x stacks
LONEMS_SKILL_EVENT(SkillId::kZero3ArmorSplit, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  field::Field* field = user.field();
  if (field == nullptr || attack.result == nullptr ||
      attack.request == nullptr || attack.request->area_dot ||
      !IsZeroBetaAttack(user, *attack.request)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.y() <= 0 || data.x() <= 0 || data.time() <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    if (user.field() != field || !IsHitTarget(*field, target) ||
        !RollSkillProp(*field, data.prop())) {
      continue;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    const mob::MobTemporaryStatEntry* pdr =
        mob->GetTemporaryStat(mob::MobStatFlag::kPDR);
    if (pdr != nullptr && pdr->reason != skill.skill_id()) {
      continue;
    }
    const int32_t stacks =
        pdr == nullptr
            ? 1
            : std::clamp(pdr->extra[kPdrStackExtra] + 1, 1, data.x());
    mob::MobTemporaryStatEntry split{
        .stat = mob::MobStatFlag::kPDR,
        .value = -data.y() * stacks,
        .reason = skill.skill_id(),
        .expire = now + std::chrono::seconds(data.time())};
    split.extra[kPdrStackExtra] = stacks;
    std::ignore =
        field->SetMobTemporaryStat(target.mob_id, std::span(&split, 1), now);
  }
}

// Its text: an Alpha hit recovers z Time Force at y %, once an attack
LONEMS_SKILL_EVENT(SkillId::kZero3TimeGenerator, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  field::Field* field = user.field();
  if (field == nullptr || user.dead() || attack.result == nullptr ||
      attack.request == nullptr || attack.request->area_dot ||
      !IsZeroAlphaAttack(user, *attack.request)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.z() <= 0 ||
      std::ranges::none_of(attack.result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           }) ||
      !RollSkillProp(*field, data.y())) {
    return;
  }
  RecoverZeroTimeForce(user, level, data.z());
}

}  // namespace lonems::game::skill

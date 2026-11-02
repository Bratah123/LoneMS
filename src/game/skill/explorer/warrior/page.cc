#include "game/skill/explorer/warrior/page.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/warrior/spearman.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
constexpr int32_t kMillisPerSecond = 1000;
// The 1200014 SkillValues slot, the charge skill that set the last charge
constexpr size_t kLastChargeSkillValue = 0;

[[nodiscard]] bool Roll(const field::Field& field, const int32_t prop) {
  return field.rng() != nullptr && field.rng()->NextInt(0, kPercent - 1) < prop;
}

// 1220010's values replace 1200014's once learned, with r 1220010
[[nodiscard]] stat::LearnedSkill GetChargeValues(const user::User& user) {
  if (const stat::LearnedSkill advanced =
          user.GetLearnedSkill(SkillIdValue(SkillId::kPaladinAdvancedCharge));
      advanced.learned()) {
    return advanced;
  }
  return user.GetLearnedSkill(SkillIdValue(SkillId::kPageElementalCharge));
}

// dot percent of the target's mean line every dotInterval seconds
[[nodiscard]] mob::BurnedInfo MakeChargeBurn(
    const user::User& user, const wz::SkillLevelData& data,
    const int32_t skill_id, const combat::AttackTargetResult& target,
    const field::FieldClock::time_point now) {
  const int32_t interval = std::max(data.dot_interval(), 1) * kMillisPerSecond;
  const int32_t duration = data.dot_time() * kMillisPerSecond;
  const int64_t mean = target.damage / std::max(data.attack_count(), 1);
  return mob::BurnedInfo{.character_id = user.character_id(),
                         .skill_id = skill_id,
                         .damage = util::ClampToInt32(std::max<int64_t>(
                             mean * data.dot() / kPercent, 1)),
                         .interval = interval,
                         .end = now + std::chrono::milliseconds(duration),
                         .dot_animation = interval + duration,
                         .dot_count = duration / interval};
}

void SetMobStatus(field::Field& field, const uint32_t mob_id,
                  const mob::MobStatFlag status, const int32_t value,
                  const int32_t skill_id, const std::chrono::seconds duration,
                  const field::FieldClock::time_point now) {
  const mob::MobTemporaryStatEntry entry{.stat = status,
                                         .value = value,
                                         .reason = skill_id,
                                         .expire = now + duration};
  std::ignore = field.SetMobTemporaryStat(mob_id, std::span(&entry, 1), now);
}

// No client code reads 1220010's prop, so the server kills the mob itself
void RollInstantKill(user::User& user, field::Field& field,
                     const uint32_t mob_id,
                     const field::FieldClock::time_point now) {
  const stat::LearnedSkill advanced =
      user.GetLearnedSkill(SkillIdValue(SkillId::kPaladinAdvancedCharge));
  const mob::Mob* mob = field.mob_pool().Find(mob_id);
  if (!advanced.learned() || mob == nullptr || mob->dead() ||
      mob->mob_template().boss() != 0 || mob->link_hp_target() != 0 ||
      !Roll(field, advanced.data().prop())) {
    return;
  }
  std::ignore = field.KillMob(user, mob_id, now);
}

}  // namespace

bool IsWeaponChargeSkill(const int32_t skill_id) {
  switch (static_cast<SkillId>(skill_id)) {
    case SkillId::kPageFlameCharge:
    case SkillId::kPageBlizzardCharge:
    case SkillId::kKnightLightningCharge:
    case SkillId::kPaladinDivineCharge:
      return true;
    default:
      return false;
  }
}

int32_t GetElementalCharges(const stat::TemporaryStats& temporary) {
  if (!temporary.IsSet(CharacterTemporaryStat::kElementalCharge)) {
    return 0;
  }
  return temporary.GetExtra(CharacterTemporaryStat::kElementalCharge,
                            stat::kElementalChargeCountExtra);
}

int32_t GetMaxElementalCharges(const user::User& user) {
  const stat::LearnedSkill values = GetChargeValues(user);
  return values.learned() ? values.data().z() : 0;
}

void ResetElementalCharge(user::User& user) {
  if (const int32_t reason = user.temporary_stats().GetReason(
          CharacterTemporaryStat::kElementalCharge);
      reason != 0) {
    user.ResetTemporaryStat(reason);
  }
  user.ClearSkillValues(SkillIdValue(SkillId::kPageElementalCharge));
}

void ApplyChargeStatuses(user::User& user, const combat::AttackRequest& request,
                         const wz::SkillLevelData& data,
                         const combat::AttackResult& result) {
  field::Field* field = user.field();
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (field == nullptr || field->rng() == nullptr || skill == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const std::chrono::seconds time(data.time());
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (user.field() != field) {
      return;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const bool boss = mob->mob_template().boss() != 0;
    const bool rolled = Roll(*field, data.prop());
    switch (static_cast<SkillId>(request.skill_id)) {
      case SkillId::kPageFlameCharge:
        if (rolled) {
          std::ignore = field->SetMobBurned(
              target.mob_id,
              MakeChargeBurn(user, data, request.skill_id, target, now), now);
        }
        break;
      case SkillId::kPageBlizzardCharge:
        if (rolled && (!boss || skill->mes_to_boss())) {
          SetMobStatus(*field, target.mob_id, mob::MobStatFlag::kSpeed,
                       data.x(), request.skill_id, time, now);
        }
        break;
      case SkillId::kKnightLightningCharge:
        if (rolled && !boss) {
          SetMobStatus(*field, target.mob_id, mob::MobStatFlag::kStun,
                       kMobStatusActive, request.skill_id, time, now);
        } else {
          std::ignore = field->SetMobBurned(
              target.mob_id,
              MakeChargeBurn(user, data, request.skill_id, target, now), now);
        }
        break;
      case SkillId::kPaladinDivineCharge:
        if (rolled && !boss) {
          SetMobStatus(*field, target.mob_id, mob::MobStatFlag::kSeal,
                       kMobStatusActive, request.skill_id, time, now);
        }
        break;
      default:
        break;
    }
    RollInstantKill(user, *field, target.mob_id, now);
  }
}

// A charge of another element adds one, the same one only renews the time
LONEMS_SKILL_EVENT(SkillId::kPageElementalCharge, SkillEvent::kAttackResolved) {
  const int32_t charge_skill = event.attack_resolved.skill_id;
  const combat::AttackResult* result = event.attack_resolved.result;
  if (level <= 0 || result == nullptr || !IsWeaponChargeSkill(charge_skill) ||
      std::ranges::none_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           })) {
    return;
  }
  const stat::LearnedSkill values = GetChargeValues(user);
  if (!values.learned()) {
    return;
  }
  const wz::SkillLevelData data = values.data();
  const int32_t held = GetElementalCharges(user.temporary_stats());
  const bool same =
      held > 0 && user.skill_values().Get(
                      skill.skill_id(), kLastChargeSkillValue) == charge_skill;
  const int32_t charges =
      std::clamp(same ? held : held + 1, 1, std::max(data.z(), 1));
  std::ignore =
      user.SetSkillValue(skill.skill_id(), kLastChargeSkillValue, charge_skill);
  stat::TemporaryStatEntry charge = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kElementalCharge, charges * data.x(),
      *values.entry, values.level, stat::TemporaryStatClock::now());
  charge.extra[stat::kElementalChargeCountExtra] = charges;
  charge.extra[stat::kElementalChargePadExtra] = charges * data.y();
  charge.extra[stat::kElementalChargeAsrExtra] = charges * data.u();
  charge.extra[stat::kElementalChargeHitCutExtra] = charges * data.w();
  user.SetTemporaryStat(std::span(&charge, 1));
}

// Booster n is the attack speed change, a negative x is faster
LONEMS_SKILL_HANDLER(SkillId::kPageWeaponBooster) {
  const stat::TemporaryStatEntry booster = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kBooster, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&booster, 1));
}

LONEMS_ATTACK_HANDLER(SkillId::kPageFlameCharge) {
  ApplyChargeStatuses(user, request, skill, result);
}

LONEMS_ATTACK_HANDLER(SkillId::kPageBlizzardCharge) {
  ApplyChargeStatuses(user, request, skill, result);
}

// The client pulls the targets in, the server stuns them
LONEMS_ATTACK_HANDLER(SkillId::kPageCloseCombat) {
  StunAttackTargets(user, result, request.skill_id, skill.prop(),
                    std::chrono::seconds(skill.time()));
}

}  // namespace lonems::game::skill

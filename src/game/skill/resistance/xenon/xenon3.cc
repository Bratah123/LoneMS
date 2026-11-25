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
#include "game/constants/job/xenon_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/xenon/xenon.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kXenonAegisSkill =
    SkillIdValue(SkillId::kResHybrid3AegisSystem);
constexpr int32_t kXenonTriangulationSkill =
    SkillIdValue(SkillId::kResHybrid3Triangulation);

constexpr size_t kAegisLastFireValue = 0;
constexpr size_t kProjectorDamageTakenValue = 0;
constexpr size_t kProjectorBudgetValue = 1;

// DecXenonStackBuff 0x16D3F50 counts StackBuff extra0 m down per evade
constexpr size_t kHybridDefensesEvadesExtra = 0;
// DecXenonStackBuff 0x16D3F50 caps DamAbsorbShield at 100 percent
constexpr int32_t kHybridDefensesMaxAbsorb = 100;
// CMob::OnHit 0xAED197 sends CP 655 u32 0 once IsSetExposion holds
constexpr int32_t kTriangulationExplosionStartSkill = 0;
// The airframes a mark gains per accepted roll
constexpr int32_t kTriangulationAirframeStep = 1;

[[nodiscard]] bool IsTriangulationExempt(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kResHybridPinpointSalvo) ||
         skill_id == kXenonAegisSkill || skill_id == kXenonTriangulationSkill;
}

// x missiles at the mob, at most once per y ms, on a prop roll
void FireAegisSystem(user::User& user, const wz::SkillEntry& skill,
                     const int32_t level, const uint32_t mob_id) {
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || mob_id == 0) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t now_ms = util::NowSteadyMillis();
  const int64_t last_fire =
      user.skills().skill_values().Get(skill.skill_id(), kAegisLastFireValue);
  if (last_fire != 0 && now_ms - last_fire < int64_t{data.y()}) {
    return;
  }
  if (!RollSkillProp(*field, data.prop())) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kAegisLastFireValue, now_ms);
  const int32_t start_delay =
      static_cast<int32_t>(constants::kAegisStartDelay.count());
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  for (int32_t missile = 0; missile < std::max(data.x(), 1); ++missile) {
    user.force_atom().IssueForceAtom(
        skill.skill_id(), combat::ForceAtomType::kXenonAegis, mob_id,
        MakeXenonForceAtom(*field, constants::kAegisAngleMin,
                           constants::kAegisAngleMax, start_delay),
        now);
  }
}

[[nodiscard]] const mob::MobTemporaryStatEntry* FindTriangulationMark(
    const mob::Mob& mob) {
  const mob::MobTemporaryStatEntry* mark =
      mob.GetTemporaryStat(mob::MobStatFlag::kExplosion);
  return mark != nullptr && mark->reason == kXenonTriangulationSkill ? mark
                                                                     : nullptr;
}

}  // namespace

LONEMS_SKILL_EVENT(SkillId::kResHybrid3AegisSystem, SkillEvent::kHit) {
  const SkillEventData::Hit& hit = event.hit;
  if (hit.prevented || hit.lethal || hit.damage <= 0) {
    return;
  }
  FireAegisSystem(user, skill, level, hit.mob_id);
}

LONEMS_SKILL_EVENT(SkillId::kResHybrid3AegisSystem, SkillEvent::kMobHitMissed) {
  const SkillEventData::MobHitMissed& missed = event.mob_hit_missed;
  if (missed.damage != kEvadedHitDamage) {
    return;
  }
  FireAegisSystem(user, skill, level, missed.mob_id);
}

// The client raises DamAbsorbShield itself, so a recast ends the old one
LONEMS_SKILL_HANDLER(SkillId::kResHybrid3HybridDefenses) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (temporary.GetReason(CharacterTemporaryStat::kDamAbsorbShield) ==
      skill.skill_id()) {
    user.buffs().ResetTemporaryStat(skill.skill_id());
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  stat::TemporaryStatEntry stack =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStackBuff, data.prop(),
                             skill, level, stat::TemporaryStatClock::now());
  stack.extra[kHybridDefensesEvadesExtra] = data.x();
  user.buffs().SetTemporaryStat(std::span(&stack, 1));
}

// DecXenonStackBuff 0x16D3F50, which the client runs with no packet
LONEMS_SKILL_EVENT(SkillId::kResHybrid3HybridDefenses,
                   SkillEvent::kMobHitMissed) {
  const SkillEventData::MobHitMissed& missed = event.mob_hit_missed;
  if (level <= 0 || !missed.add_evasion_rolled ||
      missed.evasion_skill_id != skill.skill_id()) {
    return;
  }
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  const stat::TemporaryStatEntry* stack =
      temporary.Get(CharacterTemporaryStat::kStackBuff);
  if (stack == nullptr || stack->reason != skill.skill_id()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t evades =
      std::max(stack->extra[kHybridDefensesEvadesExtra] - 1, 0);
  if (evades == 0) {
    user.buffs().ResetTemporaryStat(skill.skill_id());
    return;
  }
  const stat::TemporaryStatEntry* held_shield =
      temporary.Get(CharacterTemporaryStat::kDamAbsorbShield);
  const int32_t absorb =
      held_shield != nullptr && held_shield->reason == skill.skill_id()
          ? held_shield->value
          : 0;
  std::array<stat::TemporaryStatEntry, 2> entries = {*stack, *stack};
  entries[0].value = std::max(stack->value - data.y(), 0);
  entries[0].extra[kHybridDefensesEvadesExtra] = evades;
  entries[1].stat = CharacterTemporaryStat::kDamAbsorbShield;
  entries[1].value = std::min(absorb + data.z(), kHybridDefensesMaxAbsorb);
  entries[1].extra = {};
  user.buffs().MirrorTemporaryStat(entries);
}

// The copies, until the user lost x x 100 % of the max HP of the cast
LONEMS_SKILL_HANDLER(SkillId::kResHybrid3ManifestProjector) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry partner = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kShadowPartner, data.y(), skill, level, now);
  HoldUntilToggledOff(partner, now);
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kProjectorDamageTakenValue, 0);
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kProjectorBudgetValue,
      int64_t{user.stat().basic_stat().mhp} * data.x());
  user.buffs().SetTemporaryStat(std::span(&partner, 1));
}

// The damage budget outlives a channel change with the buff
LONEMS_MIGRATED_SKILL_VALUES(SkillId::kResHybrid3ManifestProjector);

LONEMS_SKILL_EVENT(SkillId::kResHybrid3ManifestProjector, SkillEvent::kHit) {
  const SkillEventData::Hit& hit = event.hit;
  if (hit.prevented || hit.damage <= 0 ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kShadowPartner) != skill.skill_id()) {
    return;
  }
  const int64_t taken = user.skills().skill_values().Get(
                            skill.skill_id(), kProjectorDamageTakenValue) +
                        hit.damage;
  if (taken >= user.skills().skill_values().Get(skill.skill_id(),
                                                kProjectorBudgetValue)) {
    user.buffs().ResetTemporaryStat(skill.skill_id());
    return;
  }
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kProjectorDamageTakenValue, taken);
}

LONEMS_SKILL_EVENT(SkillId::kResHybrid3ManifestProjector,
                   SkillEvent::kTemporaryStatEnded) {
  user.skills().ClearSkillValues(skill.skill_id());
}

// Its text: only a Xenon past the first job, with room in the gauge
LONEMS_SKILL_USE_GATE(SkillId::kResHybrid3EmergencyResupply) {
  const int32_t job = JobOf(user);
  if (!user.skills()
           .GetLearnedSkill(SkillIdValue(SkillId::kResHybridJrSupplySurplus))
           .learned()) {
    return std::string_view("Surplus Supply is not learned");
  }
  if (job == job::JobId(job::Job::kResHybridJr) ||
      GetSurplusSupplyMax(job) == 0) {
    return std::string_view("not a Xenon past the first job");
  }
  if (GetSurplusSupply(user) >= GetSurplusSupplyMax(job)) {
    return std::string_view("the Surplus Supply is full");
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kResHybrid3EmergencyResupply) {
  ChargeSurplusSupply(user, skill.GetLevelData(level).x());
}

// Every damaged mob rolls prop for an airframe, the fourth comes on any hit
LONEMS_SKILL_EVENT(SkillId::kResHybrid3Triangulation,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& resolved = event.attack_resolved;
  field::Field* field = user.field();
  if (level <= 0 || resolved.result == nullptr || field == nullptr ||
      IsTriangulationExempt(resolved.skill_id)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.time() <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  ForEachLiveHitMob(
      *field, *resolved.result, HitDamage::kDamaged,
      [&](const combat::AttackTargetResult& target, const mob::Mob& mob) {
        const mob::MobTemporaryStatEntry* held =
            mob.GetTemporaryStat(mob::MobStatFlag::kExplosion);
        if (held != nullptr &&
            (held->reason != skill.skill_id() ||
             std::cmp_not_equal(held->extra[mob::kExplosionOwnerExtra],
                                user.character_id()))) {
          return;
        }
        const int32_t airframes = held != nullptr ? held->value : 0;
        if (airframes >= constants::kTriangulationReadyAirframes) {
          return;
        }
        if (airframes < constants::kTriangulationRolledAirframes &&
            !RollSkillProp(*field, data.prop())) {
          return;
        }
        mob::MobTemporaryStatEntry mark{
            .stat = mob::MobStatFlag::kExplosion,
            .value = airframes + kTriangulationAirframeStep,
            .reason = skill.skill_id(),
            .expire = now + std::chrono::seconds(data.time())};
        mark.extra[mob::kExplosionOwnerExtra] =
            static_cast<int32_t>(user.character_id());
        std::ignore =
            field->SetMobTemporaryStat(target.mob_id, std::span(&mark, 1), now);
      });
}

// A ready mark of the sender's own: LP 619 at the mob, the mark spent
LONEMS_SKILL_EVENT(SkillId::kResHybrid3Triangulation,
                   SkillEvent::kMobExplosionStart) {
  SkillEventData::MobExplosionStart& start = event.mob_explosion_start;
  field::Field* field = user.field();
  if (level <= 0 || start.accepted || field == nullptr ||
      start.skill_id != kTriangulationExplosionStartSkill) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(start.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const mob::MobTemporaryStatEntry* mark = FindTriangulationMark(*mob);
  if (mark == nullptr ||
      std::cmp_not_equal(mark->extra[mob::kExplosionOwnerExtra],
                         user.character_id()) ||
      mark->value < constants::kTriangulationReadyAirframes) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  user.force_atom().ArmExplosion(skill.skill_id(), start.mob_id, now,
                                 now + constants::kExplosionTicketLife, now);
  if (!user.force_atom().IssueExplosionAttack(skill.skill_id(), start.mob_id,
                                              now)) {
    return;
  }
  mob::MobStatFlags flags;
  flags.Set(mob::MobStatFlag::kExplosion);
  std::ignore = field->ResetMobTemporaryStat(start.mob_id, flags,
                                             field::FieldClock::now());
  start.accepted = true;
}

// The client's LP 619 attack names no key and no point: the oldest ticket
LONEMS_ATTACK_GATE(SkillId::kResHybrid3Triangulation) {
  const std::optional<combat::AttackPoint> point =
      user.force_atom().TakeExplosionAttackKeyless(request.skill_id,
                                                   request.target_list(), now);
  if (!point) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no LP 619 explosion issued it"};
  }
  user.combat().SetAttackOrigin(request.skill_id, *point, 0);
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

}  // namespace lonems::game::skill

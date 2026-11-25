#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/heroes/shade/shade.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/town_portal.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kSummonOtherSpirit =
    SkillIdValue(SkillId::kHidden3SummonOtherSpirit);
// IsSetReviveOnce 0x40CAD0 tests n for nonzero, then r
constexpr int32_t kOtherSpiritReviveArmed = 1;
// The 25111209 slot: the steady ms until which 25111211 is free
constexpr size_t kRedemptionDeadlineValue = 0;
// The CP 105 of 25111211 lands after the NotDamaged LP 45 reached the client
constexpr std::chrono::milliseconds kRedemptionSlack{1000};
// Spirit Trap's rect is symmetric, so the facing never moves it
constexpr bool kSpiritTrapLeft = false;

[[nodiscard]] std::optional<field::FieldPoint> FindSpiritTrapFloor(
    const user::User& user, const SkillUseRequest& request) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point ||
      !IsCastPointNearUser(user, *request.point, constants::kCastPointSlack)) {
    return std::nullopt;
  }
  const auto floor = field::GetFootholdUnderneath(
      field->field_template(), request.point->x, request.point->y);
  if (!floor || !field->IsFootholdActive(floor->foothold)) {
    return std::nullopt;
  }
  return field::FieldPoint{.x = request.point->x, .y = floor->y};
}

}  // namespace

LONEMS_ATTACK_HANDLER(SkillId::kHidden3ShockwavePunch) {
  OpenShadeChain(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kHidden3ShockwavePunch2ndHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kHidden3ShockwavePunch2ndHit) {
  OpenShadeChain(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kHidden3ShockwavePunch3rdHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

LONEMS_SKILL_USE_GATE(SkillId::kHidden3SpiritTrap) {
  if (!FindSpiritTrapFloor(user, request)) {
    return std::string_view("Spirit Trap requires a foothold under the caster");
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kHidden3SpiritTrap) {
  field::Field* field = user.field();
  const auto floor = FindSpiritTrapFloor(user, request);
  if (!floor) {
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> earlier =
             pool.FindOldestOwned(user.character_id(), skill.skill_id())) {
    pool.Remove(*earlier, false, field->user_pool());
  }
  // MakeLayer_Fog_OneTile 0x4BE3B0 anchors the tile at the rect's bottom
  const field::FieldPoint origin{
      .x = floor->x, .y = floor->y - skill.GetLevelData(level).rb_y()};
  std::ignore = pool.CreateSkillArea(
      user.character_id(), skill, level, origin, kSpiritTrapLeft, std::nullopt,
      field::AffectedAreaClock::now(), field->user_pool());
}

LONEMS_AFFECTED_AREA_TICK(SkillId::kHidden3SpiritTrap) {
  if (field.user_pool().Find(area.owner_id) == nullptr) {
    field.affected_area_pool().Remove(area.id, false, field.user_pool());
    return;
  }
  const mob::MobTemporaryStatEntry freeze{.stat = mob::MobStatFlag::kFreeze,
                                          .value = kSkillMobStatusActive,
                                          .reason = area.skill_id,
                                          .expire = area.expires};
  std::array<field::ObjectId, combat::kMaxAttackTargets> inside{};
  size_t count = 0;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (count == inside.size()) {
      break;
    }
    if (mob.dead() ||
        mob.GetTemporaryStat(mob::MobStatFlag::kFreeze) != nullptr ||
        !area.rect.ContainsMob(mob) || mob.RefusesTemporaryStat(freeze)) {
      continue;
    }
    inside[count++] = mob.object_id();
  }
  for (const field::ObjectId mob_id : std::span(inside).first(count)) {
    std::ignore = field.SetMobTemporaryStat(mob_id, std::span(&freeze, 1), now);
  }
}

// UpdateSelfStatChange 0x1496990 arms it every 500 ms until r is set
LONEMS_SKILL_USE_GATE(SkillId::kHidden3SummonOtherSpirit) {
  if (user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kReviveOnce) == skill.skill_id()) {
    return std::string_view("Summon Other Spirit is armed already");
  }
  return std::nullopt;
}

// The cooltime starts at the revive, not at the arming
LONEMS_SKILL_COOLTIME(SkillId::kHidden3SummonOtherSpirit) { return 0; }

LONEMS_SKILL_HANDLER(SkillId::kHidden3SummonOtherSpirit) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry revive =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kReviveOnce,
                             kOtherSpiritReviveArmed, skill, level, now);
  HoldUntilToggledOff(revive, now);
  revive.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&revive, 1));
}

// OnTemporaryStatChanged 0x1484B24: its NotDamaged casts 25111211
LONEMS_SKILL_EVENT(SkillId::kHidden3SummonOtherSpirit, SkillEvent::kHit) {
  if (!event.hit.lethal || event.hit.prevented || level <= 0 ||
      HoldsSpiritWard(user) ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kReviveOnce) != skill.skill_id()) {
    return;
  }
  event.hit.prevented = true;
  const wz::SkillLevelData data = skill.GetLevelData(level);
  user.buffs().ResetTemporaryStat(skill.skill_id());
  user.stat().IncHp(user.stat().basic_stat().mhp -
                    user.character_data().character_stat().hp);
  const std::chrono::steady_clock::time_point steady_now =
      std::chrono::steady_clock::now();
  user.skills().SetSkillCooltime(skill.skill_id(), data.cooltime(), steady_now);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry guard =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, skill, level, now);
  guard.duration_ms = data.y() * util::kMillisPerSecond32;
  guard.expire = now + std::chrono::milliseconds(guard.duration_ms);
  user.buffs().SetTemporaryStat(std::span(&guard, 1));
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kRedemptionDeadlineValue,
      util::SteadyMillis(steady_now +
                         std::chrono::milliseconds(guard.duration_ms) +
                         kRedemptionSlack));
  util::LogInfo("[Skill] {} Summon Other Spirit took a lethal hit of {}",
                user.character_id(), event.hit.damage);
}

// TryDoingMeleeAttack 0x14E6595: the revive's one rush, free within y s
LONEMS_ATTACK_GATE(SkillId::kHidden3SpiritRedemption) {
  const int64_t deadline = user.skills().skill_values().Get(
      kSummonOtherSpirit, kRedemptionDeadlineValue);
  if (deadline == 0 || util::SteadyMillis(now) > deadline) {
    user.skills().ClearSkillValues(kSummonOtherSpirit);
    return combat::AttackGate{
        .result = combat::AttackGateResult::kRefuse,
        .reason = "no Summon Other Spirit revive opened it"};
  }
  user.skills().ClearSkillValues(kSummonOtherSpirit);
  return combat::AttackGate{.result = combat::AttackGateResult::kAllowFree,
                            .reason = {}};
}

// Its text: x% more damage taken, y% less ACC and z% less EVA for time s
LONEMS_SKILL_EVENT(SkillId::kHidden3Weaken, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (level <= 0 || field == nullptr || attack.result == nullptr ||
      IsShadeFoxAtomSkill(attack.skill_id) || data.time() <= 0 ||
      attack.result->target_list().empty() || !IsShadeJob(JobOf(user)) ||
      !RollSkillProp(*field, data.prop())) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const field::FieldClock::time_point expire =
      now + std::chrono::seconds(data.time());
  ForEachLiveHitMob(
      *field, *attack.result, HitDamage::kDamaged,
      [&](const combat::AttackTargetResult& target, const mob::Mob& mob) {
        const std::array weakened = {
            mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kAddDamSkill2,
                                       .value = data.x(),
                                       .reason = skill.skill_id(),
                                       .expire = expire},
            mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kACC,
                                       .value = -static_cast<int32_t>(
                                           int64_t{mob.mob_template().acc()} *
                                           data.y() / util::kPercent),
                                       .reason = skill.skill_id(),
                                       .expire = expire},
            mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kEVA,
                                       .value = -static_cast<int32_t>(
                                           int64_t{mob.mob_template().eva()} *
                                           data.z() / util::kPercent),
                                       .reason = skill.skill_id(),
                                       .expire = expire},
        };
        std::array<mob::MobTemporaryStatEntry, weakened.size()> kept{};
        size_t kept_count = 0;
        for (const mob::MobTemporaryStatEntry& entry : weakened) {
          const mob::MobTemporaryStatEntry* held =
              mob.GetTemporaryStat(entry.stat);
          if (entry.value != 0 &&
              (held == nullptr || held->reason == skill.skill_id())) {
            kept[kept_count++] = entry;
          }
        }
        if (kept_count > 0) {
          std::ignore = field->SetMobTemporaryStat(
              target.mob_id, std::span(kept).first(kept_count), now);
        }
      });
}

}  // namespace lonems::game::skill

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/combat/grenade.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/skill/zero/zero.h"
#include "game/skill/zero/zero_book.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
// The Earth Break Shock Fields one user keeps, the oldest goes first
constexpr size_t kMaxEarthBreakShockFields = 2;
// The twister Shock Fields one user keeps, the client's next drops wait
constexpr size_t kMaxStormBreakShockFields = 16;
// How far a CP 259 drop may lie off the twister's line of travel
constexpr int32_t kStormBreakDropSlack = 150;
// SecondaryStat::_ZtlSecurePut_xImmuneBarrier_ 0x437A90: the full barrier
constexpr size_t kImmuneBarrierMaxExtra = 0;

[[nodiscard]] bool IsHitTarget(const field::Field& field,
                               const combat::AttackTargetResult& target) {
  const mob::Mob* mob = field.mob_pool().Find(target.mob_id);
  return !target.killed && target.damage > 0 && mob != nullptr && !mob->dead();
}

[[nodiscard]] bool TakesBookEffect(
    const user::User& user, const SkillEventData::AttackResolved& attack) {
  return user.field() != nullptr && attack.result != nullptr &&
         attack.request != nullptr && !attack.request->area_dot;
}

void CreateShockField(user::User& user, const int32_t skill_id,
                      const int32_t level, const field::AffectedAreaRect& rect,
                      const field::FieldPoint point, const bool left,
                      const std::chrono::seconds time) {
  field::Field* field = user.field();
  const field::AffectedAreaClock::time_point now =
      field::AffectedAreaClock::now();
  field::AffectedArea area;
  area.type = field::AffectedAreaType::kUserSkill;
  area.owner_id = user.character_id();
  area.skill_id = skill_id;
  area.level = static_cast<uint8_t>(level);
  area.rect = rect;
  area.x = static_cast<int16_t>(point.x);
  area.y = static_cast<int16_t>(point.y);
  area.flip = !left;
  area.created = now;
  area.expires = now + time;
  std::ignore = field->affected_area_pool().Create(area, field->user_pool());
}

}  // namespace

// Its text: stuns at prop % for time s
LONEMS_ATTACK_HANDLER(SkillId::kZero4EarthBreak) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

// OnAffectedAreaCreated 0x4C6990 draws a 101120104 area, CP 109 is 101120106
LONEMS_ATTACK_HANDLER(SkillId::kZero4AdvancedEarthBreakShockWave) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  const int32_t area_skill = SkillIdValue(SkillId::kZero4AdvancedEarthBreak);
  const stat::LearnedSkill earth_break = user.GetLearnedSkill(area_skill);
  if (!earth_break.learned()) {
    return;
  }
  const wz::SkillLevelData data = earth_break.data();
  const field::FieldPoint point{.x = user.position().x, .y = user.position().y};
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillSecondRect(data, point, request.left);
  if (!rect || data.v() <= 0) {
    util::LogWarn("[Skill] {} Shock Field {} has no lt2 / rb2 or v",
                  user.character_id(), area_skill);
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (pool.CountOwned(user.character_id(), area_skill) >=
         kMaxEarthBreakShockFields) {
    const std::optional<field::ObjectId> oldest =
        pool.FindOldestOwned(user.character_id(), area_skill);
    if (!oldest) {
      break;
    }
    pool.Remove(*oldest, false, field->user_pool());
  }
  CreateShockField(user, area_skill, earth_break.level, *rect, point,
                   request.left, std::chrono::seconds(data.v()));
}

void OnUserCreateAuraByGrenade(
    user::User& user, const combat::CreateAuraByGrenadeRequest& request,
    const std::chrono::steady_clock::time_point now) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  const int32_t area_skill =
      SkillIdValue(SkillId::kZero4SevereStormBreakShockField);
  const combat::Grenade* twister = user.FindGrenade(request.key);
  if (request.skill_id != area_skill || twister == nullptr ||
      twister->skill_id !=
          SkillIdValue(SkillId::kZero4AdvancedStormBreakTwister) ||
      now >= twister->expires) {
    util::LogWarn(
        "[Skill] {} grenade aura {} refused: no live twister {} of its own",
        user.character_id(), request.skill_id, request.key);
    return;
  }
  if (std::abs(request.x - twister->x) >
          combat::GetGrenadeReachX(*twister, now) + kStormBreakDropSlack ||
      std::abs(request.y - twister->y) > kStormBreakDropSlack) {
    util::LogWarn(
        "[Skill] {} grenade aura {} refused: ({}, {}) is off the twister's "
        "path from ({}, {})",
        user.character_id(), request.skill_id, request.x, request.y, twister->x,
        twister->y);
    return;
  }
  const stat::LearnedSkill shock = user.GetLearnedSkill(area_skill);
  if (!shock.learned()) {
    return;
  }
  const field::AffectedAreaPool& pool = field->affected_area_pool();
  if (pool.CountOwned(user.character_id(), area_skill) >=
      kMaxStormBreakShockFields) {
    util::LogDebug("[Skill] {} grenade aura {} dropped: {} fields live",
                   user.character_id(), request.skill_id,
                   kMaxStormBreakShockFields);
    return;
  }
  const wz::SkillLevelData data = shock.data();
  const field::FieldPoint point{.x = request.x, .y = request.y};
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(data, point, request.left);
  if (!rect || data.time() <= 0) {
    util::LogWarn("[Skill] {} Shock Field {} has no rect or time",
                  user.character_id(), area_skill);
    return;
  }
  CreateShockField(user, area_skill, shock.level, *rect, point, request.left,
                   std::chrono::seconds(data.time()));
}

bool OnUserSetMoveGrenade(user::User& user,
                          const combat::SetMoveGrenadeRequest& request,
                          const std::chrono::steady_clock::time_point now) {
  const combat::Grenade* twister = user.FindGrenade(request.key);
  if (twister == nullptr || !combat::IsMovableGrenadeSkill(twister->skill_id) ||
      now >= twister->expires) {
    util::LogWarn("[Skill] {} grenade move {} refused: no live twister",
                  user.character_id(), request.key);
    return false;
  }
  const stat::LearnedSkill wind_striker =
      user.GetLearnedSkill(SkillIdValue(SkillId::kZero4WindStriker));
  const double walk_speed =
      wind_striker.learned() ? wind_striker.data().t() : 0.0;
  if (walk_speed <= 0 || std::abs(request.walk_speed - walk_speed) >
                             constants::kGrenadeWalkSpeedSlack) {
    util::LogWarn(
        "[Skill] {} grenade move {} refused: speed {} is not Wind Striker's {}",
        user.character_id(), request.key, request.walk_speed, walk_speed);
    return false;
  }
  return user.SetMoveGrenade(
      request.key, combat::GetGrenadeSpeedX(twister->skill_id, walk_speed),
      now);
}

// Its text: a Beta hit binds at prop %, then the mob resists it v ms
LONEMS_SKILL_EVENT(SkillId::kZero4CriticalBind, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (!TakesBookEffect(user, attack) ||
      !IsZeroBetaAttack(user, *attack.request)) {
    return;
  }
  field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.time() <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry bind{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = skill.skill_id(),
      .expire = now + std::chrono::seconds(data.time())};
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    if (user.field() != field || !IsHitTarget(*field, target)) {
      continue;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (mob->GetTimeResistEnd(skill.skill_id()) > now ||
        !RollSkillProp(*field, data.prop()) ||
        !field->SetMobTemporaryStat(target.mob_id, std::span(&bind, 1), now)) {
      continue;
    }
    if (mob::Mob* bound = field->mob_pool().Find(target.mob_id);
        bound != nullptr) {
      bound->SetTimeResist(skill.skill_id(),
                           now + std::chrono::milliseconds(data.v()));
    }
  }
}

// Its text: an Alpha hit bleeds at prop % and heals x % max HP
LONEMS_SKILL_EVENT(SkillId::kZero4DivineLeer, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (!TakesBookEffect(user, attack) || user.dead() ||
      !IsZeroAlphaAttack(user, *attack.request)) {
    return;
  }
  field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  combat::AttackResult bled;
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    if (IsHitTarget(*field, target) && RollSkillProp(*field, data.prop())) {
      bled.targets[bled.target_count++] = target;
    }
  }
  if (bled.target_count == 0) {
    return;
  }
  BurnHitMobs(user, bled,
              SkillBurn{.skill_id = skill.skill_id(),
                        .lines = attack.request->hit_count,
                        .dot = data.dot(),
                        .interval_seconds = data.dot_interval(),
                        .time_seconds = data.dot_time(),
                        .max_super_pos = 0,
                        .keep_one_hp = false});
  const int64_t heal = int64_t{user.basic_stat().mhp} * data.x() / kPercent;
  if (heal > 0 && user.field() == field && !user.dead()) {
    user.IncHp(static_cast<int32_t>(heal));
  }
}

// SetDamaged 0x150A9F0 reads no ImmuneBarrier, so the server absorbs off n
LONEMS_SKILL_EVENT(SkillId::kZero4ImmuneBarrier, SkillEvent::kHit) {
  SkillEventData::Hit& hit = event.hit;
  if (hit.prevented || hit.damage <= 0) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  if (const stat::TemporaryStatEntry* barrier =
          user.temporary_stats().Get(CharacterTemporaryStat::kImmuneBarrier);
      barrier != nullptr && barrier->value > 0 && barrier->expire > now) {
    const int32_t absorbed = std::min(barrier->value, hit.damage);
    hit.damage -= absorbed;
    if (barrier->value - absorbed <= 0) {
      user.ResetTemporaryStat(barrier->reason);
      return;
    }
    stat::TemporaryStatEntry left = *barrier;
    left.value -= absorbed;
    left.duration_ms = static_cast<int32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(left.expire - now)
            .count());
    user.SetTemporaryStat(std::span(&left, 1));
    return;
  }
  field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (field == nullptr || !IsZeroBetaMain(user) || data.time() <= 0 ||
      !RollSkillProp(*field, data.prop())) {
    return;
  }
  const int64_t amount = int64_t{user.basic_stat().mhp} * data.x() / kPercent;
  if (amount <= 0) {
    return;
  }
  stat::TemporaryStatEntry barrier =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kImmuneBarrier,
                             static_cast<int32_t>(amount), skill, level, now);
  barrier.extra[kImmuneBarrierMaxExtra] = barrier.value;
  user.SetTemporaryStat(std::span(&barrier, 1));
  hit.prevented = true;
}

}  // namespace lonems::game::skill

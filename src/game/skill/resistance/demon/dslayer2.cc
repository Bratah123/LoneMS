#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/demon_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;
using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
// The SkillValues of 31101002: the mob of the paid teleport, and until when
constexpr size_t kChaosLockMobValue = 0;
constexpr size_t kChaosLockDeadlineValue = 1;
constexpr int32_t kChaosLock = SkillIdValue(SkillId::kDSlayer2ChaosLock);

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point now) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             now.time_since_epoch())
      .count();
}

}  // namespace

// is_powerguard_applied 0xCDFF80 and SetDamaged 0x150BA9A test n above 0
LONEMS_SKILL_HANDLER(SkillId::kDSlayer2Vengeance) {
  const stat::TemporaryStatEntry guard = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kPowerGuard, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&guard, 1));
}

// get_mob_damage_by_powerguard 0xCE0606 skips the half HP cap the text has
LONEMS_SKILL_EVENT(SkillId::kDSlayer2Vengeance, SkillEvent::kMobHitReflected) {
  const SkillEventData::MobHitReflected& hit = event.mob_hit_reflected;
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || hit.skill_id != skill.skill_id() ||
      user.temporary_stats().GetValue(CharacterTemporaryStat::kPowerGuard) <=
          0) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(hit.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t by_hp = int64_t{std::min(hit.hit_damage, hit.hp_before_hit)} *
                        data.y() / kPercent;
  const int64_t amount =
      std::min({int64_t{hit.damage}, by_hp,
                mob->max_hp() / constants::kVengeanceReflectCapDivisor});
  if (amount < hit.damage) {
    util::LogWarn("[Skill] {} reflected {} at mob {}, at most {}",
                  user.character_id(), hit.damage, hit.mob_id, amount);
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  std::ignore = field->DamageMob(
      hit.mob_id,
      field::MobDamageRequest{.attacker = user.character_id(),
                              .amount = amount,
                              .source = mob::MobDamageSource::kAttack,
                              .show_hp_to = &user},
      now);
  mob = field->mob_pool().Find(hit.mob_id);
  if (mob == nullptr || mob->dead() || mob->IsBossMob() ||
      !RollSkillProp(*field, data.prop())) {
    return;
  }
  const mob::MobTemporaryStatEntry freeze{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = skill.skill_id(),
      .expire = now + std::chrono::seconds(data.sub_time())};
  std::ignore =
      field->SetMobTemporaryStat(hit.mob_id, std::span(&freeze, 1), now);
}

// TryRegisterTeleport 0x14D2B0A names the mob it found around the user
LONEMS_SKILL_USE_GATE(SkillId::kDSlayer2ChaosLock) {
  const field::Field* field = user.field();
  const std::span<const uint32_t> mobs = request.target_mobs.list();
  if (field == nullptr || mobs.empty()) {
    return std::string_view("no target mob");
  }
  const mob::Mob* mob = field->mob_pool().Find(mobs.front());
  if (mob == nullptr || mob->dead()) {
    return std::string_view("its target mob is not in the field");
  }
  const combat::AttackReach reach =
      combat::GetAttackReach(skill.GetLevelData(level));
  if (std::abs(mob->x() - user.position().x) >
          constants::kChaosLockSearchReach + reach.x ||
      std::abs(mob->y() - user.position().y) >
          constants::kChaosLockSearchReach + reach.y) {
    return std::string_view("its target mob is out of reach");
  }
  return std::nullopt;
}

// The CP 229 paid the force, so the hit after the teleport is free
LONEMS_SKILL_HANDLER(SkillId::kDSlayer2ChaosLock) {
  std::ignore = user.SetSkillValue(kChaosLock, kChaosLockMobValue,
                                   request.target_mobs.list().front());
  std::ignore = user.SetSkillValue(
      kChaosLock, kChaosLockDeadlineValue,
      util::NowSteadyMillis() + constants::kChaosLockHitWindow.count());
}

// Without a paid teleport the hit pays as any attack
LONEMS_ATTACK_GATE(SkillId::kDSlayer2ChaosLock) {
  const int64_t deadline =
      user.skill_values().Get(kChaosLock, kChaosLockDeadlineValue);
  if (deadline <= 0) {
    return AttackGate{.result = AttackGateResult::kAllow, .reason = {}};
  }
  user.ClearSkillValues(kChaosLock);
  return AttackGate{.result = SteadyMillis(now) <= deadline
                                  ? AttackGateResult::kAllowFree
                                  : AttackGateResult::kAllow,
                    .reason = {}};
}

// Its text: a chance to stun. Not used on bosses
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer2ChaosLock) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

}  // namespace lonems::game::skill

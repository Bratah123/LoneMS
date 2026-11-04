#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
// The SkillValues slot of 4330009 holding its last trigger's steady millis
constexpr size_t kShadowMeldTriggerValue = 0;
// 0x15356D0 finds at most this many mobs to chain
constexpr size_t kChainsOfHellMaxTargets = 1;
// A CP 111 hit of -1 is an evasion, 0 a guard or a block
constexpr int32_t kEvadedHitDamage = -1;

[[nodiscard]] bool IsDarkSightKeepExempt(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kDual4ChainsOfHell);
}

}  // namespace

// Its text: on a dodge, attack up for time and a critical, every 5 seconds
bool TriggerShadowMeld(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  const int64_t now_millis = util::NowSteadyMillis();
  const int64_t last =
      user.skill_values().Get(skill.skill_id(), kShadowMeldTriggerValue);
  if (level <= 0 || user.dead() ||
      (last != 0 &&
       now_millis - last < constants::kShadowMeldCooldown.count())) {
    return false;
  }
  std::ignore =
      user.SetSkillValue(skill.skill_id(), kShadowMeldTriggerValue, now_millis);
  const stat::TemporaryStatEntry meld = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndiePAD, skill.GetLevelData(level).indie_pad(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&meld, 1));
  return true;
}

LONEMS_SKILL_HANDLER(SkillId::kDual4MirrorImage) {
  ApplyShadowPartner(user, skill, level);
}

// No client code reads its prop, attacks keep Dark Sight on that roll
LONEMS_SKILL_EVENT(SkillId::kDual4AdvancedDarkSight,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || attack.result == nullptr ||
      IsDarkSightKeepExempt(attack.skill_id) ||
      user.temporary_stats().GetReason(CharacterTemporaryStat::kDarkSight) !=
          SkillIdValue(SkillId::kRogueDarkSight) ||
      RollSkillProp(*field, skill.GetLevelData(level).prop())) {
    return;
  }
  user.ResetTemporaryStat(SkillIdValue(SkillId::kRogueDarkSight));
}

// Its text: x percent of the damage dealt on prop, at most 20% of max HP
LONEMS_SKILL_EVENT(SkillId::kDual4LifeDrain, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || user.dead() ||
      attack.result == nullptr) {
    return;
  }
  int64_t dealt = 0;
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    dealt += std::max<int64_t>(target.damage, 0);
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (dealt <= 0 || !RollSkillProp(*field, data.prop())) {
    return;
  }
  const int64_t cap = int64_t{user.basic_stat().mhp} *
                      constants::kLifeDrainMaxHpRate / kPercent;
  const int64_t heal = std::min(dealt * data.x() / kPercent, cap);
  if (heal > 0) {
    user.IncHp(static_cast<int32_t>(heal));
  }
}

LONEMS_SKILL_EVENT(SkillId::kDual4ShadowMeld, SkillEvent::kMobHitMissed) {
  if (level <= 0 || event.mob_hit_missed.damage != kEvadedHitDamage ||
      !TriggerShadowMeld(user, skill, level)) {
    return;
  }
  SendDodgeSkillReadyOnEvasion(user, skill.skill_id(), event.mob_hit_missed);
}

// 0x15356D0 sends at most one mob, found in range ahead of the user
LONEMS_SKILL_USE_GATE(SkillId::kDual4ChainsOfHell) {
  const std::span<const uint32_t> targets = request.target_mobs.list();
  if (targets.size() > kChainsOfHellMaxTargets) {
    return std::string_view("more than one chained mob");
  }
  if (targets.empty()) {
    return std::nullopt;
  }
  const field::Field* field = user.field();
  const mob::Mob* mob =
      field != nullptr ? field->mob_pool().Find(targets.front()) : nullptr;
  if (mob == nullptr || mob->dead()) {
    return std::string_view("the chained mob is not alive in the field");
  }
  const int32_t reach =
      skill.GetLevelData(level).range() + constants::kCastPointSlack;
  const int32_t dx = mob->x() - user.position().x;
  const int32_t ahead = request.facing_left ? -dx : dx;
  if (ahead < -constants::kCastPointSlack || ahead > reach ||
      std::abs(mob->y() - user.position().y) > reach) {
    return std::string_view("the chained mob is out of range");
  }
  return std::nullopt;
}

// Its text: invincible while pulling and 3 seconds after, then one hit
LONEMS_SKILL_HANDLER(SkillId::kDual4ChainsOfHell) {
  const std::span<const uint32_t> targets = request.target_mobs.list();
  if (targets.empty()) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  user.SetSerialAttack(
      combat::SerialAttack{.skill_id = skill.skill_id(),
                           .mob_id = targets.front(),
                           .earliest = now + constants::kSerialAttackMinDelay -
                                       constants::kSerialAttackEarlySlack,
                           .expires = now + constants::kSerialAttackTimeout});
  const stat::TemporaryStatClock::time_point stat_now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry invincible =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kSkillMobStatusActive, skill, level, stat_now);
  const std::chrono::milliseconds invincible_time =
      constants::kSerialAttackMinDelay + constants::kChainsOfHellInvincibleTime;
  invincible.duration_ms = static_cast<int32_t>(invincible_time.count());
  invincible.expire = stat_now + invincible_time;
  user.SetTemporaryStat(std::span(&invincible, 1));
  if (field::Field* field = user.field(); field != nullptr) {
    field->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteChainsOfHell(
            user.character_id(), skill.skill_id(),
            user.character_data().character_stat().level, level,
            request.facing_left, targets.front()),
        &user);
  }
}

// TryDoingSerialAttack 0x1531EA0: the cast paid, one hit on the chained mob
LONEMS_ATTACK_GATE(SkillId::kDual4ChainsOfHell) {
  using combat::AttackGate;
  using combat::AttackGateResult;
  const std::optional<combat::SerialAttack> serial = user.TakeSerialAttack();
  if (!serial || serial->skill_id != request.skill_id) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "serial attack with no Chains of Hell cast"};
  }
  if (now < serial->earliest || now > serial->expires) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "serial attack outside its window"};
  }
  if (std::ranges::any_of(request.target_list(),
                          [&](const combat::AttackTarget& target) {
                            return target.mob_id != serial->mob_id;
                          })) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "serial attack on a mob it did not chain"};
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

// Its text: stuns the pulled mob on prop for time. Not bosses
LONEMS_ATTACK_HANDLER(SkillId::kDual4ChainsOfHell) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

}  // namespace lonems::game::skill

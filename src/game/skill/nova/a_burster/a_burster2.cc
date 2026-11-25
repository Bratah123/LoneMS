#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <tuple>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/a_burster_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/cygnus/cygnus.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_force_atom.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kLovelyStingExplosion =
    SkillIdValue(SkillId::kUnknownABurster2Skill1006);

[[nodiscard]] bool HoldsOwnLovelyStingMark(const mob::Mob& mob,
                                           const uint32_t character_id) {
  const mob::MobTemporaryStatEntry* mark =
      mob.GetTemporaryStat(mob::MobStatFlag::kExplosion);
  return mark != nullptr &&
         mark->reason == SkillIdValue(SkillId::kABurster2LovelySting) &&
         std::cmp_equal(mark->extra[mob::kExplosionOwnerExtra], character_id);
}

// The splash hits around its LP 619 point, near one of the mobs it lists
void SetLovelyStingOrigin(user::User& user,
                          const combat::AttackRequest& request,
                          const wz::SkillLevelData& skill) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.has_attack_point) {
    return;
  }
  const combat::AttackReach reach = combat::GetAttackReach(skill);
  for (const combat::AttackTarget& target : request.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (mob != nullptr && !mob->dead() &&
        std::abs(mob->x() - request.point_x) <= reach.x &&
        std::abs(mob->y() - request.point_y) <= reach.y) {
      user.combat().SetAttackOrigin(
          request.skill_id,
          combat::AttackPoint{.x = request.point_x, .y = request.point_y}, 0);
      return;
    }
  }
}

}  // namespace

// Every live target it damaged carries the mark its next press detonates
LONEMS_ATTACK_HANDLER(SkillId::kABurster2LovelySting) {
  if (skill.time() <= 0) {
    return;
  }
  mob::MobTemporaryStatEntry mark{
      .stat = mob::MobStatFlag::kExplosion,
      .value = constants::kLovelyStingMarkCount,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  mark.extra[mob::kExplosionOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  SetHitMobStatus(user, result, std::span(&mark, 1), skill.prop(), true);
}

// The press sends CP 655 for every marked mob: LP 619 at each own mark
LONEMS_SKILL_EVENT(SkillId::kABurster2LovelySting,
                   SkillEvent::kMobExplosionStart) {
  SkillEventData::MobExplosionStart& start = event.mob_explosion_start;
  field::Field* field = user.field();
  if (level <= 0 || start.accepted || field == nullptr ||
      start.skill_id != constants::kLovelyStingExplosionStartSkill) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(start.mob_id);
  if (mob == nullptr || mob->dead() ||
      !HoldsOwnLovelyStingMark(*mob, user.character_id())) {
    return;
  }
  const int32_t x = mob->x();
  const int32_t y = mob->y();
  user.socket().SendPacket(net::packets::user::UserExplosionAttack(
      kLovelyStingExplosion, x, y, start.mob_id, kUnreadExplosionKey));
  user.force_atom().IssueForceAtomPermit(kLovelyStingExplosion, start.mob_id,
                                         std::chrono::steady_clock::now());
  mob::MobStatFlags flags;
  flags.Set(mob::MobStatFlag::kExplosion);
  std::ignore = field->ResetMobTemporaryStat(start.mob_id, flags,
                                             field::FieldClock::now());
  start.accepted = true;
}

// is_explosion_skill 0x140E510: 65101006 fires only from an LP 619
LONEMS_ATTACK_GATE(SkillId::kUnknownABurster2Skill1006) {
  if (!user.force_atom().TakeForceAtomPermit(request.skill_id,
                                             request.target_list(), now)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no LP 619 explosion granted it"};
  }
  SetLovelyStingOrigin(user, request, skill);
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

LONEMS_SKILL_HANDLER(SkillId::kABurster2PowerTransfer) {
  stat::TemporaryStatEntry gauge =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kPowerTransferGauge,
                             constants::kPowerTransferStartGauge, skill, level,
                             stat::TemporaryStatClock::now());
  gauge.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&gauge, 1));
}

// Its text: the shield takes in y percent of the damage dealt, up to max HP
LONEMS_SKILL_EVENT(SkillId::kABurster2PowerTransfer,
                   SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const stat::TemporaryStatEntry* gauge = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kPowerTransferGauge);
  if (level <= 0 || result == nullptr || user.dead() || gauge == nullptr ||
      gauge->reason != skill.skill_id()) {
    return;
  }
  const int64_t pool =
      std::min(int64_t{gauge->value} + SumAttackDamage(*result) *
                                           skill.GetLevelData(level).y() /
                                           util::kPercent32,
               int64_t{user.stat().basic_stat().mhp});
  if (pool <= gauge->value) {
    return;
  }
  FillPowerTransferGauge(user, *gauge, pool);
}

LONEMS_SKILL_EVENT(SkillId::kABurster2PowerTransfer, SkillEvent::kHit) {
  DrainPowerTransferGauge(user, skill.skill_id(), event.hit.power_transfer);
}

}  // namespace lonems::game::skill

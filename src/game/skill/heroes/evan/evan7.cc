#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

[[nodiscard]] bool HoldsKillerWingsMark(const user::User& user) {
  return user.temporary_stats().GetReason(
             CharacterTemporaryStat::kGuidedBullet) ==
         SkillIdValue(SkillId::kEvan7KillerWings);
}

void ResetKillerWingsMark(user::User& user) {
  if (HoldsKillerWingsMark(user)) {
    user.ResetTemporaryStat(SkillIdValue(SkillId::kEvan7KillerWings));
  }
}

}  // namespace

// Its text: a prop roll stuns a normal target for time s
LONEMS_ATTACK_HANDLER(SkillId::kEvan7FireBreath) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

// is_guided_bullet_skill 0xC697F0: a GuidedBullet mark the next shots home on
LONEMS_ATTACK_HANDLER(SkillId::kEvan7KillerWings) {
  BurnHitMobs(user, result,
              SkillBurn{.skill_id = request.skill_id,
                        .lines = std::max(skill.attack_count(), 1),
                        .dot = skill.dot(),
                        .interval_seconds = skill.dot_interval(),
                        .time_seconds = skill.dot_time(),
                        .max_super_pos = 0});
  field::Field* field = user.field();
  const auto target = std::ranges::find_if(
      result.target_list(), [](const combat::AttackTargetResult& hit) {
        return hit.damage > 0 && !hit.killed;
      });
  if (field == nullptr || target == result.target_list().end()) {
    return;
  }
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (HoldsKillerWingsMark(user) &&
      std::cmp_equal(temporary.GetExtra(CharacterTemporaryStat::kGuidedBullet,
                                        stat::kGuidedBulletMobExtra),
                     target->mob_id)) {
    return;
  }
  const stat::TemporaryStatEntry mark = stat::MakeGuidedBullet(
      request.skill_id, target->mob_id, user.character_id(),
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&mark, 1));
  field->user_pool().Broadcast(
      net::packets::mob_pool::MobAffectedByUserSkill(
          target->mob_id, request.skill_id,
          user.GetLearnedSkill(request.skill_id).level),
      nullptr);
}

// CMob::UpdateAffectedSkillList 0xAC2A7C never ends the mark, the server does
LONEMS_SKILL_EVENT(SkillId::kEvan7KillerWings, SkillEvent::kFieldTick) {
  const field::Field* field = user.field();
  if (field == nullptr || !HoldsKillerWingsMark(user)) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(
      static_cast<uint32_t>(user.temporary_stats().GetExtra(
          CharacterTemporaryStat::kGuidedBullet, stat::kGuidedBulletMobExtra)));
  if (mob == nullptr || mob->dead()) {
    ResetKillerWingsMark(user);
  }
}

// The marked mob's object id means nothing in the field entered
LONEMS_SKILL_EVENT(SkillId::kEvan7KillerWings, SkillEvent::kEnterField) {
  ResetKillerWingsMark(user);
}

LONEMS_SKILL_HANDLER(SkillId::kEvan7MagicResistance) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 2> entries{};
  size_t count = 0;
  entries[count++] = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kMagicResistance, data.x(), skill, level, now);
  if (data.indie_mdd() != 0) {
    entries[count++] = MakeSkillTemporaryStat(
        CharacterTemporaryStat::kIndieMDD, data.indie_mdd(), skill, level, now);
  }
  user.SetTemporaryStat(std::span(entries).first(count));
}

}  // namespace lonems::game::skill

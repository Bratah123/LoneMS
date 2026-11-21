#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/cygnus/cygnus.h"
#include "game/skill/cygnus/wind_breaker/wind_breaker.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kWindBreaker4AlbatrossMax) {
  ApplyAlbatross(user, skill, level);
}

// GetAddEvasionBySkill reads IllusionStep's prop for this reason
LONEMS_SKILL_HANDLER(SkillId::kWindBreaker4TouchOfTheWind) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDEXR, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kACCR, data.y(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIllusionStep, data.prop(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHPR,
                             data.indie_mhp_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// The class has no Sharp Eyes hypers, and the Bowmaster's are never learned
LONEMS_SKILL_HANDLER(SkillId::kWindBreaker4SharpEyes) {
  ApplySharpEyes(user, skill, level, SkillId::kBowMasterSharpEyesPersist,
                 SkillId::kBowMasterSharpEyesGuardbreak,
                 SkillId::kBowMasterSharpEyesCriticalChance);
}

LONEMS_SKILL_HANDLER(SkillId::kWindBreaker4StormBringer) {
  const stat::TemporaryStatEntry buff = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kStormBringer, constants::kStormBringerActive,
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&buff, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kWindBreaker4GloryOfTheGuardians) {
  ApplyGloryOfTheGuardians(user, skill, level);
}

// LP 619 at one hit mob, where the client fires 13121009 a moment later
LONEMS_ATTACK_HANDLER(SkillId::kWindBreaker4SpiralingVortex1002) {
  const field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr || user.dead()) {
    return;
  }
  std::array<const combat::AttackTargetResult*, combat::kMaxAttackTargets>
      hit{};
  size_t count = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (count < hit.size() && !target.killed && target.damage > 0 &&
        mob != nullptr && !mob->dead()) {
      hit[count++] = &target;
    }
  }
  if (count == 0) {
    return;
  }
  const combat::AttackTargetResult& center = *hit[static_cast<size_t>(
      field->rng()->NextInt(0, static_cast<int32_t>(count) - 1))];
  const int32_t splash =
      SkillIdValue(SkillId::kWindBreaker4SpiralingVortex1009);
  user.socket().SendPacket(net::packets::user::UserExplosionAttack(
      splash, center.x, center.y, center.mob_id, kUnreadExplosionKey));
  user.IssueForceAtomPermit(splash, center.mob_id,
                            std::chrono::steady_clock::now());
}

// is_explosion_skill 0x140E510: 13121009 fires only from an LP 619
LONEMS_ATTACK_GATE(SkillId::kWindBreaker4SpiralingVortex1009) {
  if (!user.TakeForceAtomPermit(request.skill_id, request.target_list(), now)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no LP 619 explosion granted it"};
  }
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

// Its text: damage over time dot every dotInterval seconds for dotTime
LONEMS_ATTACK_HANDLER(SkillId::kWindBreaker4Monsoon) {
  BurnHitMobs(user, result,
              SkillBurn{.skill_id = request.skill_id,
                        .dot = skill.dot(),
                        .interval_seconds = std::max(skill.dot_interval(), 1),
                        .time_seconds = skill.dot_time()});
}

// get_upgrade_skill 0xCE0FD0 casts it in Emerald Flower's place once learned
LONEMS_SKILL_HANDLER(SkillId::kWindBreaker4EmeraldDust) {
  std::ignore =
      user.RemoveSummoned(SkillIdValue(SkillId::kWindBreaker3EmeraldFlower),
                          summoned::SummonedLeaveType::kDefault);
}

LONEMS_SKILL_EVENT(SkillId::kWindBreaker4EmeraldDust, SkillEvent::kFieldTick) {
  TickEmeraldAura(user, skill, level, kEmeraldDustAura);
}

LONEMS_SKILL_EVENT(SkillId::kWindBreaker4StormBringer,
                   SkillEvent::kAttackResolved) {
  IssueStormBringerAtoms(user, skill, level, event.attack_resolved);
}

}  // namespace lonems::game::skill

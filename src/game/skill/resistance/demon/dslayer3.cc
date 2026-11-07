#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/demon_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/demon/demon.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
// The SkillValues of 31110009: when the last Max Fury recovery came
constexpr size_t kMaxFuryTickValue = 0;

[[nodiscard]] bool HitAny(const combat::AttackResult& result) {
  return std::ranges::any_of(result.target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0;
                             });
}

}  // namespace

// The replay's own CheckMissByGuardSkill 0x1498740 roll. No client reads y, z
LONEMS_SKILL_EVENT(SkillId::kDSlayer3PossessedAegis,
                   SkillEvent::kMobHitMissed) {
  if (level <= 0 || !event.mob_hit_missed.guard_replayed || user.dead()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t heal = int64_t{user.basic_stat().mhp} * data.y() / kPercent;
  if (heal > 0) {
    user.IncHp(static_cast<int32_t>(heal));
  }
  IncFury(user, data.z());
}

// Its text: recovers y Fury every 4 seconds
LONEMS_SKILL_EVENT(SkillId::kDSlayer3MaxFury, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead() || user.field() == nullptr) {
    return;
  }
  const int32_t id = skill.skill_id();
  const int64_t now = util::NowSteadyMillis();
  const int64_t last = user.skill_values().Get(id, kMaxFuryTickValue);
  if (last > 0 && now - last < constants::kMaxFuryInterval.count()) {
    return;
  }
  std::ignore = user.SetSkillValue(id, kMaxFuryTickValue, now);
  if (last > 0) {
    IncFury(user, skill.GetLevelData(level).y());
  }
}

// Its text: a chance to stun. Not used on bosses
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer3VortexOfDoom) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

// Its text: recovers up to x% of HP. OnEffect 0x1467A25 draws the amount
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer3RavenStorm) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead() || !HitAny(result)) {
    return;
  }
  const int64_t max_hp = user.basic_stat().mhp;
  const int64_t missing = max_hp - user.character_data().character_stat().hp;
  const auto heal = static_cast<int32_t>(
      std::clamp<int64_t>(max_hp * skill.x() / kPercent, 0, missing));
  if (heal <= 0) {
    return;
  }
  user.IncHp(heal);
  const int32_t level = user.GetLearnedSkill(request.skill_id).level;
  user.socket().SendPacket(net::packets::user::UserEffectLocalSkillAffectedHeal(
      request.skill_id, level, heal));
  field->user_pool().BroadcastCoalesced(
      net::packets::user::UserEffectRemoteSkillAffectedHeal(
          user.character_id(), request.skill_id, level, heal),
      &user);
}

// Skill.wz x, y and z: DEF percent, ASR and TER
LONEMS_SKILL_HANDLER(SkillId::kDSlayer3BlackHeartedStrength) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDDR, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, data.y(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR, data.z(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// ShowAffectedSkill 0xAD35A2 draws the burn of reason 31111005
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer3CarrionBreath) {
  BurnHitMobs(user, result,
              SkillBurn{.skill_id = request.skill_id,
                        .lines = request.hit_count,
                        .dot = skill.dot(),
                        .interval_seconds = skill.dot_interval(),
                        .time_seconds = skill.dot_time(),
                        .max_super_pos = 0,
                        .keep_one_hp = false});
}

}  // namespace lonems::game::skill

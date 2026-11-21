#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/combat_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/heroes/shade/shade.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Takes one Spirit Ward charge, the last one ends the ward
void SpendSpiritWard(user::User& user) {
  const stat::TemporaryStatEntry* ward =
      user.temporary_stats().Get(CharacterTemporaryStat::kSpiritGuard);
  if (ward == nullptr) {
    return;
  }
  if (ward->value <= 1) {
    user.ResetTemporaryStat(ward->reason);
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry left = *ward;
  --left.value;
  left.duration_ms = static_cast<int32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(left.expire - now)
          .count());
  user.SetTemporaryStat(std::span(&left, 1));
}

[[nodiscard]] bool HoldsIncarnationGuard(const user::User& user,
                                         const int32_t skill_id) {
  return user.temporary_stats().GetReason(
             CharacterTemporaryStat::kNotDamaged) == skill_id;
}

}  // namespace

LONEMS_ATTACK_HANDLER(SkillId::kHidden4BombPunch) {
  OpenShadeChain(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kHidden4BombPunch2ndHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kHidden4BombPunch2ndHit) {
  OpenShadeChain(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kHidden4BombPunch3rdHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kHidden4BombPunch3rdHit) {
  OpenShadeChain(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kHidden4BombPunch4thHit) {
  return TakeShadeChain(user, request.skill_id, now);
}

// Its text: a prop% stun of time s, which no boss takes
LONEMS_ATTACK_HANDLER(SkillId::kHidden4BombPunch4thHit) {
  if (skill.time() <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

// Its text: dot% of the hit every dotInterval s for dotTime s
LONEMS_ATTACK_HANDLER(SkillId::kHidden4DeathMark) {
  BurnHitMobs(user, result,
              SkillBurn{.skill_id = request.skill_id,
                        .lines = std::max<int32_t>(request.hit_count, 1),
                        .dot = skill.dot(),
                        .interval_seconds = std::max(skill.dot_interval(), 1),
                        .time_seconds = skill.dot_time(),
                        .max_super_pos = 0,
                        .keep_one_hp = false});
}

// Its text: x% of the mark's damage comes back as HP
LONEMS_SKILL_EVENT(SkillId::kHidden4DeathMark, SkillEvent::kMobBurnTick) {
  const SkillEventData::MobBurnTick& tick = event.mob_burn_tick;
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || user.dead() ||
      tick.skill_id != skill.skill_id()) {
    return;
  }
  const int64_t max_hp = user.basic_stat().mhp;
  const int64_t missing = max_hp - user.character_data().character_stat().hp;
  const auto heal = static_cast<int32_t>(std::clamp<int64_t>(
      tick.dealt * skill.GetLevelData(level).x() / util::kPercent, 0, missing));
  if (heal <= 0) {
    return;
  }
  user.IncHp(heal);
  user.socket().SendPacket(net::packets::user::UserEffectLocalSkillAffectedHeal(
      skill.skill_id(), level, heal));
  field->user_pool().BroadcastCoalesced(
      net::packets::user::UserEffectRemoteSkillAffectedHeal(
          user.character_id(), skill.skill_id(), level, heal),
      &user);
}

// UpdateRepeatSkillEffect 0x1461923 shows SpiritGuard n of r 25121209
LONEMS_SKILL_HANDLER(SkillId::kHidden4SpiritWard) {
  const stat::TemporaryStatEntry ward = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kSpiritGuard, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&ward, 1));
}

// SetDamaged 0x150A9F0 reads no SpiritGuard, so the server spends n
LONEMS_SKILL_EVENT(SkillId::kHidden4SpiritWard, SkillEvent::kHit) {
  if (event.hit.prevented || event.hit.damage <= 0 || !HoldsSpiritWard(user)) {
    return;
  }
  event.hit.prevented = true;
  SpendSpiritWard(user);
}

LONEMS_SKILL_EVENT(SkillId::kHidden4SpiritWard, SkillEvent::kDiseaseIncoming) {
  if (event.disease_incoming.prevented || !HoldsSpiritWard(user)) {
    return;
  }
  event.disease_incoming.prevented = true;
  SpendSpiritWard(user);
}

// IsSacrosanctity 0x14104EA: NotDamaged of r 25121030 while the key is held
LONEMS_SKILL_EVENT(SkillId::kHidden4SpiritIncarnation,
                   SkillEvent::kSkillPrepared) {
  if (user.temporary_stats().Get(CharacterTemporaryStat::kNotDamaged) !=
          nullptr &&
      !HoldsIncarnationGuard(user, skill.skill_id())) {
    return;
  }
  stat::TemporaryStatEntry guard = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kNotDamaged, kNotDamagedActive, skill, level,
      stat::TemporaryStatClock::now());
  guard.caster_only = true;
  user.SetTemporaryStat(std::span(&guard, 1));
}

// OnKeyDownSkillEnd 0x15048E2 sends its CP 230 at the release
LONEMS_SKILL_EVENT(SkillId::kHidden4SpiritIncarnation,
                   SkillEvent::kComboRequest) {
  if (event.combo_request.kind == ComboRequestKind::kClear &&
      HoldsIncarnationGuard(user, skill.skill_id())) {
    user.ResetTemporaryStat(skill.skill_id());
  }
}

LONEMS_SKILL_EVENT(SkillId::kHidden4SpiritIncarnation, SkillEvent::kFieldTick) {
  if (!HoldsIncarnationGuard(user, skill.skill_id())) {
    return;
  }
  const auto& hold = user.keydown_hold();
  if (!hold || hold->skill_id != skill.skill_id() || hold->released ||
      user.dead() ||
      stat::TemporaryStatClock::now() - hold->last_request >
          constants::kKeydownHoldTimeout) {
    user.ResetTemporaryStat(skill.skill_id());
  }
}

LONEMS_SKILL_EVENT(SkillId::kHidden4SpiritIncarnation,
                   SkillEvent::kEnterField) {
  if (HoldsIncarnationGuard(user, skill.skill_id())) {
    user.ResetTemporaryStat(skill.skill_id());
  }
}

LONEMS_SKILL_HANDLER(SkillId::kHidden4SpiritBondMax) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBDR,
                             data.indie_bdr(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieIgnoreMobpdpR,
                             data.indie_ignore_mobpdp_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBooster,
                             data.indie_booster(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kHidden4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kHidden4HeroicMemories) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kHidden4HeroWill) { CureMobDiseases(user); }

}  // namespace lonems::game::skill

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
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/cygnus/cygnus.h"
#include "game/skill/cygnus/soul_fighter/soul_fighter.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Impaling Rays' text: "Affects boss monsters."
constexpr bool kImpalingRaysOnBosses = true;
// CMob::SendExplosionStart 0xAB7F50 sends CP 655 only while +1408 is nonzero
constexpr int32_t kSoulExplosionArmed = 1;
// How long SoulExplosion outlives the Freeze, for the client's CP 655
constexpr std::chrono::milliseconds kSoulExplosionGraceMs{3000};
// OnExplosionAttack 0x14D6B40 reads the count only for the Ember 12121003
constexpr int32_t kExplosionAttackCount = 1;
// The Equinox halves and both stances, which its end leaves to one stance
constexpr std::array kEquinoxReasons = {
    SkillId::kSoulFighter4EquinoxCycleFallingMoon,
    SkillId::kSoulFighter4EquinoxCycleRisingSun,
    SkillId::kSoulFighter2FallingMoon,
    SkillId::kSoulFighter3RisingSun,
};

[[nodiscard]] SkillId GetEquinoxHalf(const Pose pose) {
  return pose == Pose::kFallingMoon
             ? SkillId::kSoulFighter4EquinoxCycleFallingMoon
             : SkillId::kSoulFighter4EquinoxCycleRisingSun;
}

// Hand of Light and Soul Forge share LightOfSpirit, so one ends the other
void ApplyLightOfSpirit(user::User& user, const wz::SkillEntry& skill,
                        const int32_t level, const SkillId other,
                        const bool max_damage_over) {
  user.ResetTemporaryStat(SkillIdValue(other));
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 3> entries{};
  size_t count = 0;
  entries[count++] = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kLightOfSpirit, data.x(), skill, level, now);
  entries[count++] = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndiePAD, data.indie_pad(), skill, level, now);
  if (max_damage_over) {
    entries[count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMaxDamageOver,
                               data.indie_max_damage_over(), skill, level, now);
  }
  user.SetTemporaryStat(std::span(entries).first(count));
}

}  // namespace

// CUserLocal::DoActiveSkill 0x154B832: StringPool 4363 without a usable pose
LONEMS_SKILL_USE_GATE(SkillId::kSoulFighter4EquinoxCycle) {
  if (GetHeldPose(user) == Pose::kNone) {
    return std::string_view("Equinox Cycle without a pose");
  }
  return std::nullopt;
}

// GlimmeringTime and the half of the stance the held pose lacks
LONEMS_SKILL_HANDLER(SkillId::kSoulFighter4EquinoxCycle) {
  const Pose half = GetOtherPose(GetHeldPose(user));
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, kMaxStanceStats + 1> entries{};
  entries[0] = MakeSkillTemporaryStat(CharacterTemporaryStat::kGlimmeringTime,
                                      kGlimmeringTimeActive, skill, level, now);
  // A recast keeps the half the first cast set, the pose may have flipped since
  if (IsEquinoxActive(user)) {
    user.SetTemporaryStat(std::span(entries).first(1));
    return;
  }
  const size_t count =
      1 + MakeStanceStats(user, half, SkillIdValue(GetEquinoxHalf(half)),
                          std::span(entries).subspan<1>(), now);
  for (stat::TemporaryStatEntry& entry : std::span(entries).subspan(1)) {
    HoldUntilToggledOff(entry, now);
  }
  user.SetTemporaryStat(std::span(entries).first(count));
}

// TryDoingMeleeAttack 0x14E2F34 blocks the next attack until PoseType moves
LONEMS_SKILL_EVENT(SkillId::kSoulFighter4EquinoxCycle,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (!IsEquinoxActive(user) || user.dead() ||
      !IsSkillOnlyIfInPose(attack.skill_id)) {
    return;
  }
  const Pose pose = GetHeldPose(user);
  if (pose != Pose::kNone) {
    SetPoseOnly(user, GetOtherPose(pose), PoseChange::kSilent);
  }
}

// The stance the last flip showed stays, at its own values
LONEMS_SKILL_EVENT(SkillId::kSoulFighter4EquinoxCycle,
                   SkillEvent::kTemporaryStatEnded) {
  const Pose pose = GetHeldPose(user);
  for (const SkillId reason : kEquinoxReasons) {
    user.ResetTemporaryStat(SkillIdValue(reason));
  }
  if (pose != Pose::kNone) {
    ApplyStance(user, pose, PoseChange::kSilent);
  }
}

// get_stance_skill_id 0xC715B0 names 11121006 as job 1112's Stance skill
LONEMS_SKILL_HANDLER(SkillId::kSoulFighter4SoulPledge) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieAllStat,
                             data.indie_all_stat(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieCr, data.indie_cr(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.prop(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kSoulFighter4SoulForge) {
  ApplyLightOfSpirit(user, skill, level, SkillId::kSoulFighterHandOfLight,
                     true);
}

LONEMS_SKILL_HANDLER(SkillId::kSoulFighter4GloryOfTheGuardians) {
  ApplyGloryOfTheGuardians(user, skill, level);
}

// CMob::OnStatReset 0xAEE8E0 sends CP 655 when this Freeze of the caster ends
LONEMS_ATTACK_HANDLER(SkillId::kSoulFighter4ImpalingRays) {
  if (skill.prop() <= 0 || skill.time() <= 0) {
    return;
  }
  const field::FieldClock::time_point freeze_end =
      field::FieldClock::now() + std::chrono::seconds(skill.time());
  std::array<mob::MobTemporaryStatEntry, 2> stats{};
  stats[0] = {.stat = mob::MobStatFlag::kFreeze,
              .value = kSkillMobStatusActive,
              .reason = request.skill_id,
              .expire = freeze_end};
  stats[1] = {.stat = mob::MobStatFlag::kSoulExplosion,
              .value = kSoulExplosionArmed,
              .reason = request.skill_id,
              .expire = freeze_end + kSoulExplosionGraceMs};
  stats[1].extra[mob::kSoulExplosionArmedExtra] = kSoulExplosionArmed;
  stats[1].extra[mob::kSoulExplosionReasonExtra] = request.skill_id;
  stats[1].extra[mob::kSoulExplosionCasterExtra] =
      static_cast<int32_t>(user.character_id());
  SetHitMobStatus(user, result, stats, skill.prop(), kImpalingRaysOnBosses);
}

// The Freeze ended on the caster's client: LP 619 and one 11121013 permit
LONEMS_SKILL_EVENT(SkillId::kSoulFighter4ImpalingRays,
                   SkillEvent::kMobExplosionStart) {
  SkillEventData::MobExplosionStart& start = event.mob_explosion_start;
  field::Field* field = user.field();
  if (level <= 0 || start.accepted || field == nullptr) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(start.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const mob::MobTemporaryStatEntry* armed =
      mob->GetTemporaryStat(mob::MobStatFlag::kSoulExplosion);
  const mob::MobTemporaryStatEntry* freeze =
      mob->GetTemporaryStat(mob::MobStatFlag::kFreeze);
  if (armed == nullptr || armed->reason != skill.skill_id() ||
      std::cmp_not_equal(armed->extra[mob::kSoulExplosionCasterExtra],
                         user.character_id()) ||
      (freeze != nullptr && freeze->reason == skill.skill_id())) {
    return;
  }
  const int32_t x = mob->x();
  const int32_t y = mob->y();
  mob::MobStatFlags flags;
  flags.Set(mob::MobStatFlag::kSoulExplosion);
  std::ignore = field->ResetMobTemporaryStat(start.mob_id, flags,
                                             field::FieldClock::now());
  const int32_t explosion =
      SkillIdValue(SkillId::kSoulFighter4ImpalingRaysDummy);
  user.socket().SendPacket(net::packets::user::UserExplosionAttack(
      explosion, x, y, start.mob_id, kExplosionAttackCount));
  user.IssueForceAtomPermit(explosion, start.mob_id,
                            std::chrono::steady_clock::now());
  start.accepted = true;
}

// is_explosion_skill 0x140E510: 11121013 fires only from an LP 619
LONEMS_ATTACK_GATE(SkillId::kSoulFighter4ImpalingRaysDummy) {
  if (!user.TakeForceAtomPermit(request.skill_id, request.target_list(), now)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no LP 619 explosion granted it"};
  }
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

}  // namespace lonems::game::skill

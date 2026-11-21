#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/cygnus/flame_wizard/flame_wizard.h"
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
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Ember 363 n, which no v162 client code reads past the icon
constexpr int32_t kIgnitionActive = 1;
// MobStat Ember n: Towering Inferno's MDamageForPvM tests it for nonzero
constexpr int32_t kEmberActive = 1;
// MobStat Ember u (+964), which no client path traced reads
constexpr int32_t kUnknownEmberU964 = 0;
// The Ember's CP 655 is taken from this long before its end
constexpr std::chrono::milliseconds kExplosionStartSlack{1000};
// and until this long after it, for a late mob stat expiry and the trip back
constexpr std::chrono::milliseconds kExplosionStartLate{3000};
// Max Ignition 12120049 x is the burn interval cut in hundredths of a second
constexpr int32_t kMaxIgnitionIntervalStep = 10;
// The shortest burn tick the server runs
constexpr int32_t kMinIgnitionInterval = 100;
// ScaleOwnedElementModifier 0xD024B0 mode 1: the owner and its party
constexpr int32_t kOwnedElementOwnerAndParty = 1;
// The 12101025 SkillValues slot: the steady ms the trail ends
constexpr size_t kFlashfireEndValue = 0;
// CFlameWizardHelper::Update 0x89E3D1 drops a reserve point after 120 s
constexpr std::chrono::milliseconds kFlashfireClientTrailLife{120000};
// The return point may differ this much from the stored trail
constexpr int32_t kFlashfireSlack = 10;
// SetReserveTeleport 0x89F440 marks 15 above the floor under (x, y - 15)
constexpr int32_t kFlashfireMarkRise = 15;

// Fires of Creation's spirit cuts an ignited mob's element resistance
void SetSpiritElementCut(const user::User& user, field::Field& field,
                         const uint32_t mob_id,
                         const field::FieldClock::time_point expire,
                         const field::FieldClock::time_point now) {
  const summoned::Summoned* spirit = FindFlameSpirit(user);
  if (spirit == nullptr) {
    return;
  }
  const stat::LearnedSkill learned = user.GetLearnedSkill(spirit->skill_id());
  if (!learned.learned()) {
    return;
  }
  const wz::SkillLevelData data = learned.data();
  if (!RollSkillProp(field, data.prop())) {
    return;
  }
  mob::MobTemporaryStatEntry cut{.stat = mob::MobStatFlag::kTrueSight,
                                 .value = data.x(),
                                 .reason = spirit->skill_id(),
                                 .expire = expire};
  cut.extra[mob::kTrueSightValueExtra] = data.x();
  cut.extra[mob::kTrueSightReasonExtra] = spirit->skill_id();
  cut.extra[mob::kTrueSightTimeExtra] = static_cast<int32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(expire - now)
          .count());
  cut.extra[mob::kTrueSightOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  cut.extra[mob::kTrueSightPartyExtra] =
      static_cast<int32_t>(user.party_members().party_id);
  cut.extra[mob::kTrueSightPartyRateExtra] = data.w();
  cut.extra[mob::kTrueSightModeExtra] = kOwnedElementOwnerAndParty;
  std::ignore = field.SetMobTemporaryStat(mob_id, std::span(&cut, 1), now);
}

// The burn, Ember and the explosion ticket of one Ignition proc
void Ignite(user::User& user, const wz::SkillEntry& skill, const int32_t level,
            const combat::AttackTargetResult& target, const int32_t lines) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t seconds = data.dot_time();
  if (seconds <= 0) {
    return;
  }
  const int64_t dot =
      int64_t{data.dot()} +
      GetLearnedData(user, SkillId::kFlameWizard4WildBlaze).y() +
      GetLearnedData(user, SkillId::kFlameWizard4IgnitionReinforce).dot();
  const int32_t interval = std::max(
      std::max(data.dot_interval(), 1) * util::kMillisPerSecond32 -
          GetLearnedData(user, SkillId::kFlameWizard4IgnitionMaxIgnition).x() *
              kMaxIgnitionIntervalStep,
      kMinIgnitionInterval);
  const int32_t duration = seconds * util::kMillisPerSecond32;
  const field::FieldClock::time_point now = field::FieldClock::now();
  const field::FieldClock::time_point end =
      now + std::chrono::milliseconds(duration);
  const int64_t mean = target.damage / std::max(lines, 1);
  std::ignore = field->SetMobBurned(
      target.mob_id,
      mob::BurnedInfo{.character_id = user.character_id(),
                      .skill_id = skill.skill_id(),
                      .damage = static_cast<int32_t>(std::clamp<int64_t>(
                          mean * dot / util::kPercent, 1, INT32_MAX)),
                      .interval = interval,
                      .end = end,
                      .dot_animation = interval + duration,
                      .dot_count = duration / interval},
      now);
  mob::MobTemporaryStatEntry ember{.stat = mob::MobStatFlag::kEmber,
                                   .value = kEmberActive,
                                   .reason = skill.skill_id(),
                                   .expire = end};
  ember.extra[mob::kEmberValueExtra] = kEmberActive;
  ember.extra[mob::kEmberReasonExtra] = skill.skill_id();
  ember.extra[mob::kEmberTimeExtra] = duration;
  ember.extra[mob::kEmberOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  ember.extra[mob::kEmberUnknownExtra] = kUnknownEmberU964;
  if (!field->SetMobTemporaryStat(target.mob_id, std::span(&ember, 1), now)) {
    return;
  }
  user.ArmExplosion(SkillIdValue(SkillId::kUnknownFlameWizard2Skill29),
                    target.mob_id, end - kExplosionStartSlack,
                    end + kExplosionStartLate, now);
  SetSpiritElementCut(user, *field, target.mob_id, end, now);
}

[[nodiscard]] int64_t FlashfireEnd(const user::User& user) {
  return user.skill_values().Get(SkillIdValue(SkillId::kFlameWizard2Flashfire),
                                 kFlashfireEndValue);
}

}  // namespace

// The v162 CTS 394 is a PAD stat, so the buff's icon goes on Ember 363
LONEMS_SKILL_HANDLER(SkillId::kFlameWizard2Ignition) {
  const stat::TemporaryStatEntry ignition =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEmber, kIgnitionActive,
                             skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&ignition, 1));
}

// Every hit of the caster's own attacks rolls prop per target
LONEMS_SKILL_EVENT(SkillId::kFlameWizard2Ignition,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& resolved = event.attack_resolved;
  const stat::TemporaryStats& temporary = user.temporary_stats();
  field::Field* field = user.field();
  if (level <= 0 || resolved.result == nullptr || resolved.request == nullptr ||
      field == nullptr || !temporary.IsSet(CharacterTemporaryStat::kEmber) ||
      temporary.GetReason(CharacterTemporaryStat::kEmber) != skill.skill_id() ||
      resolved.skill_id == SkillIdValue(SkillId::kUnknownFlameWizard2Skill29)) {
    return;
  }
  const int32_t prop = skill.GetLevelData(level).prop();
  const int32_t lines = std::max<int32_t>(resolved.request->hit_count, 1);
  for (const combat::AttackTargetResult& target :
       resolved.result->target_list()) {
    if (target.killed || target.damage <= 0 || !RollSkillProp(*field, prop)) {
      continue;
    }
    Ignite(user, skill, level, target, lines);
  }
}

// The Ember ended on the caster's client: LP 619 with a fresh key
LONEMS_SKILL_EVENT(SkillId::kFlameWizard2Ignition,
                   SkillEvent::kMobExplosionStart) {
  SkillEventData::MobExplosionStart& start = event.mob_explosion_start;
  if (level <= 0 || start.accepted || start.skill_id != skill.skill_id()) {
    return;
  }
  start.accepted = user.IssueExplosionAttack(
      SkillIdValue(SkillId::kUnknownFlameWizard2Skill29), start.mob_id,
      std::chrono::steady_clock::now());
}

// DoActiveSkill_Ember 0x1530320 fires it only from an LP 619, at its point
LONEMS_ATTACK_GATE(SkillId::kUnknownFlameWizard2Skill29) {
  const std::optional<combat::AttackPoint> point =
      user.TakeExplosionAttack(request.skill_id, request.explosion_key, now);
  if (!point) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no LP 619 explosion issued its key"};
  }
  user.SetAttackOrigin(request.skill_id, *point, 0);
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

LONEMS_SKILL_USE_GATE(SkillId::kFlameWizard2Flashfire) {
  if (!request.reserve_teleport) {
    return std::string_view("no reserve point");
  }
  const ReserveTeleport& teleport = *request.reserve_teleport;
  if (!teleport.can_trace) {
    const field::Field* field = user.field();
    const std::optional<field::FootholdPoint> floor =
        field == nullptr ? std::nullopt
                         : field::GetFootholdUnderneath(
                               field->field_template(), teleport.position.x,
                               teleport.position.y - kFlashfireMarkRise);
    if (!floor ||
        std::abs(teleport.reserve.x - teleport.position.x) > kFlashfireSlack ||
        std::abs(teleport.reserve.y - (floor->y - kFlashfireMarkRise)) >
            kFlashfireSlack ||
        std::abs(teleport.position.x - user.position().x) >
            constants::kCastPointSlack ||
        std::abs(teleport.position.y - user.position().y) >
            constants::kCastPointSlack) {
      return std::string_view("the trail point is not where the user stands");
    }
    return std::nullopt;
  }
  const std::optional<user::Flashfire>& trail = user.remote_state().flashfire;
  if (!trail || !trail->position ||
      util::NowSteadyMillis() > FlashfireEnd(user)) {
    return std::string_view("no live trail to return to");
  }
  if (std::abs(request.reserve_teleport->reserve.x - trail->position->x) >
          kFlashfireSlack ||
      std::abs(request.reserve_teleport->reserve.y - trail->position->y) >
          kFlashfireSlack) {
    return std::string_view("the return point is not the trail's");
  }
  return std::nullopt;
}

// CFlameWizardHelper::SetReserveTeleport 0x89F440, or the return to it
LONEMS_SKILL_HANDLER(SkillId::kFlameWizard2Flashfire) {
  if (!request.reserve_teleport) {
    return;
  }
  if (request.reserve_teleport->can_trace) {
    // ClearReserveTeleport 0x89D9B0 only clears, so the server moves the user
    if (const std::optional<user::Flashfire>& trail =
            user.remote_state().flashfire;
        trail && trail->position) {
      user.socket().SendPacket(net::packets::user::UserTeleportByCalling(
          false, net::packets::user::TeleportCallingType::kNoEcho,
          user.character_id(), trail->position->x, trail->position->y));
    }
    user.ClearFlashfireTrail(true);
    user.ClearSkillValues(skill.skill_id());
    return;
  }
  const auto life = std::min<std::chrono::milliseconds>(
      std::chrono::seconds(skill.GetLevelData(level).time()),
      kFlashfireClientTrailLife);
  std::ignore = user.SetSkillValue(skill.skill_id(), kFlashfireEndValue,
                                   util::NowSteadyMillis() + life.count());
  user.SetFlashfireTrail(
      level, static_cast<int16_t>(request.reserve_teleport->reserve.x),
      static_cast<int16_t>(request.reserve_teleport->reserve.y));
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard2Flashfire, SkillEvent::kFieldTick) {
  if (!user.remote_state().flashfire ||
      util::NowSteadyMillis() <= FlashfireEnd(user)) {
    return;
  }
  user.ClearFlashfireTrail(false);
  user.ClearSkillValues(skill.skill_id());
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard2WordOfFire) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMAD,
                             data.indie_mad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBooster,
                             data.indie_booster(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// x percent of the max MP back at once
LONEMS_SKILL_HANDLER(SkillId::kFlameWizard2ControlledBurn) {
  const int64_t mp = int64_t{user.basic_stat().mmp} *
                     skill.GetLevelData(level).x() / util::kPercent;
  if (mp > 0) {
    user.IncMp(static_cast<int32_t>(std::min<int64_t>(mp, INT32_MAX)));
  }
}

}  // namespace lonems::game::skill

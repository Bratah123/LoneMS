#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/sengoku/kanna/kanna_combat.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "world/party/party.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;

constexpr int32_t kPercent = 100;
// FindParty 0x1531470 reads one bit per party slot, every slot here
constexpr uint8_t kAllPartySlotBits =
    (1U << world::party::kMaxPartyMembers) - 1;
// Monkey Spirits' SkillValues: the steady ms its next CP 107 must come by
constexpr size_t kMonkeySpiritsDeadlineValue = 0;
// Monkey Spirits' SkillValues: the passes the jug already sent
constexpr size_t kMonkeySpiritsPassesValue = 1;
// The jug lands within this long of the fan attack that called the monkey
constexpr std::chrono::milliseconds kMonkeySpiritsWindow{3000};
// CGrenade::Update 0x8DB10D attacks again per new mob, to get_max_mob_count
constexpr int64_t kMaxMonkeySpiritsPasses = 6;
// TryDoingRepeatSkill 0x15565A0 repeats 42121054 while its n is nonzero
constexpr int32_t kBlackheartedCurseActive = 1;

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point now) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             now.time_since_epoch())
      .count();
}

void HealPercentOfMaxHp(user::User& user, const int64_t percent) {
  const int64_t amount = int64_t{user.basic_stat().mhp} * percent / kPercent;
  if (amount > 0 && !user.dead()) {
    user.IncHp(util::ClampToInt32(amount));
  }
}

void StunHitMobs(const user::User& user, const combat::AttackResult& result,
                 const int32_t skill_id, const wz::SkillLevelData& data) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(data.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), data.prop(), false);
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kKanna4MightyShikigamiHaunting) {
  CastShikigamiBuff(user, skill, level, skill.GetLevelData(level).x());
}

// Its text: the tree heals the party in lt2 / rb2 by x % (+ 42120048's x)
LONEMS_ATTACK_HANDLER(SkillId::kKanna4FallingSakura) {
  if (user.dead()) {
    return;
  }
  const stat::LearnedSkill vitality =
      user.GetLearnedSkill(SkillIdValue(SkillId::kKanna4FallingSakuraVitality));
  const int64_t percent =
      int64_t{skill.x()} + (vitality.learned() ? vitality.data().x() : 0);
  HealPercentOfMaxHp(user, percent);
  std::array<user::User*, world::party::kMaxPartyMembers> targets{};
  const size_t count =
      FindPartySkillTargets(user, request.skill_id,
                            PartySkillRect{.left = skill.lt2_x(),
                                           .top = skill.lt2_y(),
                                           .right = skill.rb2_x(),
                                           .bottom = skill.rb2_y()},
                            kAllPartySlotBits, targets);
  field::Field* field = user.field();
  for (user::User* member : std::span(targets).first(count)) {
    HealPercentOfMaxHp(*member, percent);
    member->socket().SendPacket(
        net::packets::user::UserEffectLocalSkillAffected(request.skill_id,
                                                         request.skill_level));
    if (field != nullptr) {
      field->user_pool().BroadcastCoalesced(
          net::packets::user::UserEffectRemoteSkillAffected(
              member->character_id(), request.skill_id, request.skill_level),
          member);
    }
  }
}

// A fan attack that hit lets one monkey jug through, free
LONEMS_SKILL_EVENT(SkillId::kKanna4MonkeySpirits, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  if (level <= 0 || result == nullptr || result->target_count == 0 ||
      event.attack_resolved.skill_id == skill.skill_id()) {
    return;
  }
  std::ignore = user.SetSkillValue(
      skill.skill_id(), kMonkeySpiritsDeadlineValue,
      SteadyMillis(std::chrono::steady_clock::now() + kMonkeySpiritsWindow));
  std::ignore =
      user.SetSkillValue(skill.skill_id(), kMonkeySpiritsPassesValue, 0);
}

// Every pass of the jug is free, at most kMaxMonkeySpiritsPasses per call
LONEMS_ATTACK_GATE(SkillId::kKanna4MonkeySpirits) {
  const int64_t deadline =
      user.skill_values().Get(request.skill_id, kMonkeySpiritsDeadlineValue);
  const int64_t passes =
      user.skill_values().Get(request.skill_id, kMonkeySpiritsPassesValue);
  if (deadline == 0 || SteadyMillis(now) > deadline ||
      passes >= kMaxMonkeySpiritsPasses) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "a Monkey Spirits jug with no fan attack"};
  }
  std::ignore = user.SetSkillValue(request.skill_id, kMonkeySpiritsPassesValue,
                                   passes + 1);
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

// Its text: a kill by the jug has a prop % chance at expR % more EXP
LONEMS_ATTACK_HANDLER(SkillId::kKanna4MonkeySpirits) {
  const field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const wz::MobTemplate* mob =
        wz::MobInfo::Get().GetMobTemplate(target.template_id);
    if (!target.killed || mob == nullptr ||
        !RollSkillProp(*field, skill.prop())) {
      continue;
    }
    const int64_t bonus = int64_t{mob->exp()} * skill.exp_r() / kPercent;
    if (bonus > 0) {
      std::ignore = user.IncExp(bonus, true);
    }
  }
}

// A toggle: NautilusFinalAttack 408 r 42121054, held until cancelled
LONEMS_SKILL_HANDLER(SkillId::kKanna4BlackheartedCurse) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry curse =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kNautilusFinalAttack,
                             kBlackheartedCurseActive, skill, level, now);
  HoldUntilToggledOff(curse, now);
  user.SetTemporaryStat(std::span(&curse, 1));
}

LONEMS_ATTACK_HANDLER(SkillId::kKanna4BindingTempest) {
  StunHitMobs(user, result, request.skill_id, skill);
}

LONEMS_ATTACK_HANDLER(SkillId::kKanna4VeritablePandemonium) {
  StunHitMobs(user, result, request.skill_id, skill);
}

// One barrier per user, time s plus 42120049's time
LONEMS_SKILL_HANDLER(SkillId::kKanna4BellflowerBarrier) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const field::FieldPoint point{.x = user.position().x, .y = user.position().y};
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(data, point, request.facing_left);
  if (!rect) {
    return;
  }
  const stat::LearnedSkill persist = user.GetLearnedSkill(
      SkillIdValue(SkillId::kKanna4BellflowerBarrierPersist));
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> oldest =
             pool.FindOldestOwned(user.character_id(), skill.skill_id())) {
    pool.Remove(*oldest, false, field->user_pool());
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  field::AffectedArea area;
  area.owner_id = user.character_id();
  area.skill_id = skill.skill_id();
  area.level = static_cast<uint8_t>(
      std::clamp<int32_t>(level, 0, std::numeric_limits<uint8_t>::max()));
  area.rect = *rect;
  area.x = static_cast<int16_t>(point.x);
  area.y = static_cast<int16_t>(point.y);
  area.flip = !request.facing_left;
  area.created = now;
  area.expires =
      now + std::chrono::seconds(
                data.time() + (persist.learned() ? persist.data().time() : 0));
  std::ignore = pool.Create(area, field->user_pool());
}

LONEMS_SKILL_HANDLER(SkillId::kKanna4DawnWarriorMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kKanna4BlossomingDawnHeroWill) {
  CureMobDiseases(user);
}

// IndieDamR and IndieMaxDamageOver, shared with the party's Sengoku members
LONEMS_SKILL_HANDLER(SkillId::kKanna4PrincessVow) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kKanna4Foxfire, SkillEvent::kMobHitReflected) {
  ReflectFoxfire(user, skill, level, event.mob_hit_reflected);
}

}  // namespace lonems::game::skill

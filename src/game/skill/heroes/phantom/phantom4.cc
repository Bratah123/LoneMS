#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>
#include <utility>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/phantom_constants.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/heroes/phantom/phantom.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kMillisPerSecond = 1000;
constexpr int32_t kPenombre = SkillIdValue(SkillId::kPhantom4Penombre1003);

// Vol d'Ame's text lists its buffs weakest first, the strongest one applies
enum class StolenMobBuff : uint8_t {
  kNone,
  kPower,
  kGuard,
  kCounter,
  kInvincible,
};

[[nodiscard]] bool Holds(const mob::Mob& mob, const mob::MobStatFlag stat) {
  return mob.GetTemporaryStat(stat) != nullptr;
}

[[nodiscard]] StolenMobBuff GetStrongestMobBuff(const mob::Mob& mob) {
  using mob::MobStatFlag;
  if (Holds(mob, MobStatFlag::kPImmune) && Holds(mob, MobStatFlag::kMImmune)) {
    return StolenMobBuff::kInvincible;
  }
  if (Holds(mob, MobStatFlag::kPCounter) ||
      Holds(mob, MobStatFlag::kMCounter)) {
    return StolenMobBuff::kCounter;
  }
  if (Holds(mob, MobStatFlag::kPGuardUp) ||
      Holds(mob, MobStatFlag::kMGuardUp) || Holds(mob, MobStatFlag::kPImmune) ||
      Holds(mob, MobStatFlag::kMImmune)) {
    return StolenMobBuff::kGuard;
  }
  if (Holds(mob, MobStatFlag::kPowerUp) || Holds(mob, MobStatFlag::kMagicUp)) {
    return StolenMobBuff::kPower;
  }
  return StolenMobBuff::kNone;
}

// The mob buffs of the listed mobs in reach go, the strongest one is kept
[[nodiscard]] StolenMobBuff StealMobBuffs(const user::User& user,
                                          const wz::SkillLevelData& data,
                                          const SkillUseRequest& request) {
  field::Field* field = user.field();
  const user::FieldPosition& caster = user.position();
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = caster.x, .y = caster.y}, (caster.move_action & 1) != 0);
  if (field == nullptr || !rect) {
    return StolenMobBuff::kNone;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  StolenMobBuff strongest = StolenMobBuff::kNone;
  int32_t count = 0;
  for (const uint32_t mob_id : request.target_mobs.list()) {
    if (count >= data.mob_count()) {
      break;
    }
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !rect->Contains({.x = mob->x(), .y = mob->y()},
                        constants::kPartySkillRangeSlackX)) {
      continue;
    }
    ++count;
    strongest = std::max(strongest, GetStrongestMobBuff(*mob));
    std::ignore =
        field->ResetMobTemporaryStat(mob_id, GetMobBuffStats(*mob), now);
  }
  return strongest;
}

[[nodiscard]] stat::TemporaryStatEntry MakeVolDAmeStat(
    const StolenMobBuff buff, const wz::SkillEntry& skill, const int32_t level,
    const stat::TemporaryStatClock::time_point now) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (buff == StolenMobBuff::kInvincible) {
    return MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                                  kNotDamagedActive, skill, level, now);
  }
  stat::TemporaryStatEntry entry;
  switch (buff) {
    case StolenMobBuff::kCounter:
      entry = MakeSkillTemporaryStat(CharacterTemporaryStat::kPowerGuard,
                                     data.y(), skill, level, now);
      break;
    case StolenMobBuff::kGuard:
      entry = MakeSkillTemporaryStat(CharacterTemporaryStat::kDamAbsorbShield,
                                     data.x(), skill, level, now);
      break;
    case StolenMobBuff::kPower:
    case StolenMobBuff::kNone:
    case StolenMobBuff::kInvincible:
      entry = MakeSkillTemporaryStat(CharacterTemporaryStat::kEPAD, data.epad(),
                                     skill, level, now);
      break;
  }
  entry.duration_ms = data.sub_time() * kMillisPerSecond;
  entry.expire = now + std::chrono::milliseconds(entry.duration_ms);
  return entry;
}

// MakeAffectedAreaLayer 0x4C16E0 drops the cards on lt2 / rb2 at each mob
void CreateRoseCarteAreas(user::User& user,
                          const combat::AttackRequest& request,
                          const wz::SkillLevelData& skill,
                          const combat::AttackResult& result) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  const auto level =
      static_cast<uint8_t>(user.GetLearnedSkill(request.skill_id).level);
  const field::AffectedAreaClock::time_point now =
      field::AffectedAreaClock::now();
  const auto cap = static_cast<size_t>(std::max(skill.mob_count(), 1));
  size_t created = 0;
  for (const combat::AttackTargetResult& hit : result.target_list()) {
    if (created == cap) {
      break;
    }
    const field::FieldPoint point{.x = hit.x, .y = hit.y};
    const std::optional<field::AffectedAreaRect> cards =
        field::MakeSkillSecondRect(skill, point, request.left);
    if (!cards) {
      util::LogWarn("[Skill] {} Carte Rose Finale {} has no lt2 / rb2",
                    user.character_id(), request.skill_id);
      return;
    }
    field::AffectedArea area;
    area.type = field::AffectedAreaType::kUserSkill;
    area.owner_id = user.character_id();
    area.skill_id = request.skill_id;
    area.level = level;
    area.rect = *cards;
    area.x = hit.x;
    area.y = hit.y;
    area.flip = !request.left;
    area.created = now;
    area.expires = now + std::chrono::seconds(skill.time());
    if (field->affected_area_pool().Create(area, field->user_pool()) ==
        nullptr) {
      return;
    }
    ++created;
  }
}

}  // namespace

// Carte Blanche's proc, at Carte Noir's prop and with its card
LONEMS_SKILL_EVENT(SkillId::kPhantom4CarteNoir, SkillEvent::kAttackResolved) {
  ProcCartes(user, skill, level, event.attack_resolved);
}

// Its text: ignores y% of weapon defense for time s, then 24121010 follows
LONEMS_ATTACK_HANDLER(SkillId::kPhantom4Penombre1003) {
  combat::OpenAddAttack(user, kPenombre, request.skill_id,
                        constants::kPhantomAddAttackWindow);
  const stat::LearnedSkill penombre = user.GetLearnedSkill(request.skill_id);
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (!penombre.learned() ||
      (temporary.IsSet(CharacterTemporaryStat::kIgnoreMobpdpR) &&
       temporary.GetReason(CharacterTemporaryStat::kIgnoreMobpdpR) !=
           request.skill_id)) {
    return;
  }
  const stat::TemporaryStatEntry ignore = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIgnoreMobpdpR, skill.y(), *penombre.entry,
      penombre.level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&ignore, 1));
}

LONEMS_ATTACK_GATE(SkillId::kPhantom4Penombre1010) {
  return combat::TakeAddAttack(user, kPenombre, request.skill_id, now);
}

// Skill.wz [mob] x on each mob it hits, for time s
LONEMS_ATTACK_HANDLER(SkillId::kPhantom4Penombre1010) {
  const mob::MobTemporaryStatEntry defense{
      .stat = mob::MobStatFlag::kPDR,
      .value = skill.x(),
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&defense, 1), kSkillPropAlways, true);
}

LONEMS_SKILL_HANDLER(SkillId::kPhantom4PriereDAria) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDamR, data.dam_r(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIgnoreMobpdpR, data.x(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// DoActiveSkill 0x154B2B0 casts it through DoActiveSkill_StatChange flag 4
LONEMS_SKILL_HANDLER(SkillId::kPhantom4VolDAme) {
  const StolenMobBuff buff =
      StealMobBuffs(user, skill.GetLevelData(level), request);
  if (buff == StolenMobBuff::kNone) {
    util::LogDebug("[Skill] {} Vol d'Ame found no mob buff",
                   user.character_id());
    return;
  }
  const stat::TemporaryStatEntry stolen =
      MakeVolDAmeStat(buff, skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&stolen, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kPhantom4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kPhantom4HeroWill) { CureMobDiseases(user); }

// CanReceivePartySkill keeps the party copy to hero classes
LONEMS_SKILL_HANDLER(SkillId::kPhantom4HeroicMemories) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_ATTACK_HANDLER(SkillId::kPhantom4CarteRoseFinale) {
  CreateRoseCarteAreas(user, request, skill, result);
}

// The client reads v and x itself, w and z are the server's drop and drain
LONEMS_SKILL_HANDLER(SkillId::kPhantom4FinalJudgmentDraw) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  stat::TemporaryStatEntry judgement = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kFinalJudgement, constants::kFinalJudgementActive,
      skill, level, stat::TemporaryStatClock::now());
  judgement.extra[constants::kFinalJudgementDropExtra] = data.w();
  judgement.extra[constants::kFinalJudgementDrainExtra] = data.z();
  user.SetTemporaryStat(std::span(&judgement, 1));
}

// The Drain card's hook takes this share too while that card is up
LONEMS_SKILL_EVENT(SkillId::kPhantom4FinalJudgmentDraw,
                   SkillEvent::kAttackResolved) {
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (event.attack_resolved.result == nullptr ||
      temporary.GetReason(CharacterTemporaryStat::kFinalJudgement) !=
          skill.skill_id() ||
      temporary.GetValue(CharacterTemporaryStat::kJudgement) ==
          std::to_underlying(constants::JudgementCard::kDrain)) {
    return;
  }
  DrainByJudgement(user, *event.attack_resolved.result);
}

}  // namespace lonems::game::skill

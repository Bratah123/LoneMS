#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/page.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "world/party/party.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The resist seconds ShowTimeResist 0xAD46C0 prints, rounded up
[[nodiscard]] uint16_t SmiteResistSeconds(
    const field::FieldClock::duration remaining) {
  const auto seconds =
      std::chrono::ceil<std::chrono::seconds>(remaining).count();
  return static_cast<uint16_t>(
      std::clamp<int64_t>(seconds, 0, std::numeric_limits<uint16_t>::max()));
}

// Every ChargeBuff reader tests n above 0, then reads the learned Blast
constexpr int32_t kChargeBuffActive = 1;

// FindParty 0x1531470 gives one bit, slot i at 1 << (5 - i)
[[nodiscard]] user::User* FindGuardianTarget(const user::User& caster,
                                             const wz::SkillLevelData& data,
                                             const uint8_t bits) {
  constexpr size_t kSlots = world::party::kMaxPartyMembers;
  const field::Field* field = caster.field();
  if (field == nullptr || std::popcount(bits) != 1 || bits >= (1U << kSlots)) {
    return nullptr;
  }
  const auto slot = kSlots - 1 - static_cast<size_t>(std::countr_zero(bits));
  const uint32_t target_id = caster.party().party_members().character_ids[slot];
  if (target_id == 0 || target_id == caster.character_id()) {
    return nullptr;
  }
  user::User* target = field->user_pool().Find(target_id);
  const user::FieldPosition& from = caster.position();
  if (target == nullptr || !target->dead() ||
      !target->party().party_members().FindSlot(caster.character_id()) ||
      !IsInPartySkillRange(
          data, {.x = from.x, .y = from.y}, (from.move_action & 1) != 0,
          {.x = target->position().x, .y = target->position().y})) {
    return nullptr;
  }
  return target;
}

}  // namespace

LONEMS_ATTACK_HANDLER(SkillId::kPaladinDivineCharge) {
  ApplyChargeStatuses(user, request, skill, result);
}

// At full charges Blast spends them for ChargeBuff, Blast time long
LONEMS_ATTACK_HANDLER(SkillId::kPaladinBlast) {
  const int32_t full = GetMaxElementalCharges(user);
  const stat::LearnedSkill blast =
      user.skills().GetLearnedSkill(SkillIdValue(SkillId::kPaladinBlast));
  if (full <= 0 || !blast.learned() || result.target_count == 0 ||
      GetElementalCharges(user.buffs().temporary_stats()) < full) {
    return;
  }
  ResetElementalCharge(user);
  const stat::TemporaryStatEntry buff = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kChargeBuff, kChargeBuffActive, *blast.entry,
      blast.level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&buff, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kPaladinMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kPaladinEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kPaladinHeroWill) { CureMobDiseases(user); }

LONEMS_SKILL_BUFF(SkillId::kPaladinElementalForce,
                  {CharacterTemporaryStat::kIndieDamR,
                   wz::SkillField::kIndieDamR})

// SetDamaged 0x150AB24 sends no CP 111 while NotDamaged n is set
LONEMS_SKILL_BUFF(SkillId::kPaladinSacrosanctity,
                  {CharacterTemporaryStat::kNotDamaged, kNotDamagedActive})

// The nearest dead member stands up, both are invincible for time
LONEMS_SKILL_HANDLER(SkillId::kPaladinGuardian) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatEntry guard = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kNotDamaged, kNotDamagedActive, skill, level,
      stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&guard, 1));
  const uint8_t bits =
      request.affected_member_bits.value_or(kNoPartyMemberBits);
  if (bits == kNoPartyMemberBits) {
    return;
  }
  user::User* target = FindGuardianTarget(user, data, bits);
  if (target == nullptr) {
    util::LogInfo("[Skill] {} Guardian found no dead member for bits {:#x}",
                  user.character_id(), bits);
    return;
  }
  target->combat().ReviveInPlace(skill.skill_id(), level,
                                 user::kReviveFullHpPercent);
  target->buffs().SetTemporaryStat(std::span(&guard, 1));
}

// The client deals 1 to a non-boss, so the server leaves it at 1 HP
LONEMS_ATTACK_HANDLER(SkillId::kPaladinHeavenHammer) {
  field::Field* field = user.field();
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (field == nullptr || entry == nullptr || !entry->deadly_attack()) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (user.field() != field) {
      return;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        mob->mob_template().boss() != 0 || mob->link_hp_target() != 0 ||
        mob->hp() <= 1) {
      continue;
    }
    std::ignore = field->DamageMob(
        target.mob_id,
        field::MobDamageRequest{.attacker = user.character_id(),
                                .amount = mob->hp() - 1,
                                .source = mob::MobDamageSource::kAttack,
                                .show_hp_to = &user},
        now);
  }
}

void ApplySmite(const user::User& user, const combat::AttackResult& result,
                const int32_t skill_id, const wz::SkillLevelData& skill) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  constexpr int32_t kSmiteShield = SkillIdValue(SkillId::kPaladinSmiteShield);
  const bool shield = skill_id == kSmiteShield;
  const auto now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry bind{
      .stat = shield ? mob::MobStatFlag::kStun : mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = skill_id,
      .expire = now + std::chrono::seconds(skill.time())};
  int32_t resist_seconds = skill.x();
  if (shield) {
    const auto* lash = wz::SkillInfo::Get().GetSkill(
        SkillIdValue(SkillId::kResHybrid4EntanglingLash));
    resist_seconds =
        lash != nullptr ? lash->GetLevelData(lash->max_level()).x() : 0;
  }
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (user.field() != field) {
      return;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const bool boss = mob->IsBossMob();
    const auto end = mob->GetTimeResistEnd(kSmiteShield);
    const bool resisted = boss && end > now;
    if (shield || !resisted) {
      if (!shield && !RollSkillProp(*field, skill.prop())) {
        continue;
      }
      std::ignore = field->ResetMobTemporaryStat(target.mob_id,
                                                 GetMobBuffStats(*mob), now);
    }
    if (resisted) {
      field->user_pool().Broadcast(net::packets::mob_pool::MobTimeResist(
          target.mob_id, skill_id, SmiteResistSeconds(end - now),
          user.character_id()));
      continue;
    }
    if (!field->SetMobTemporaryStat(target.mob_id, std::span(&bind, 1), now) ||
        !boss || resist_seconds <= 0) {
      continue;
    }
    if (mob::Mob* bound = field->mob_pool().Find(target.mob_id)) {
      const std::chrono::seconds resist(resist_seconds);
      bound->SetTimeResist(kSmiteShield, now + resist);
      field->user_pool().Broadcast(net::packets::mob_pool::MobTimeResist(
          target.mob_id, skill_id, SmiteResistSeconds(resist),
          user.character_id()));
    }
  }
}

LONEMS_ATTACK_HANDLER(SkillId::kPaladinSmiteShield) {
  ApplySmite(user, result, request.skill_id, skill);
}

}  // namespace lonems::game::skill

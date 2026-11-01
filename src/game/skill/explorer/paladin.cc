#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/page.h"
#include "game/skill/explorer/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "world/party/party.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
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
  const uint32_t target_id = caster.party_members().character_ids[slot];
  if (target_id == 0 || target_id == caster.character_id()) {
    return nullptr;
  }
  user::User* target = field->user_pool().Find(target_id);
  const user::FieldPosition& from = caster.position();
  if (target == nullptr || !target->dead() ||
      !target->party_members().FindSlot(caster.character_id()) ||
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
      user.GetLearnedSkill(SkillIdValue(SkillId::kPaladinBlast));
  if (full <= 0 || !blast.learned() || result.target_count == 0 ||
      GetElementalCharges(user.temporary_stats()) < full) {
    return;
  }
  ResetElementalCharge(user);
  const stat::TemporaryStatEntry buff = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kChargeBuff, kChargeBuffActive, *blast.entry,
      blast.level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&buff, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kPaladinMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kPaladinEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kPaladinHeroWill) { CureMobDiseases(user); }

LONEMS_SKILL_HANDLER(SkillId::kPaladinElementalForce) {
  const stat::TemporaryStatEntry force =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             skill.GetLevelData(level).indie_dam_r(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&force, 1));
}

// SetDamaged 0x150AB24 sends no CP 111 while NotDamaged n is set
LONEMS_SKILL_HANDLER(SkillId::kPaladinSacrosanctity) {
  const stat::TemporaryStatEntry sacrosanct = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kNotDamaged, kNotDamagedActive, skill, level,
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&sacrosanct, 1));
}

// The nearest dead member stands up, both are invincible for time
LONEMS_SKILL_HANDLER(SkillId::kPaladinGuardian) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatEntry guard = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kNotDamaged, kNotDamagedActive, skill, level,
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&guard, 1));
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
  target->ReviveInPlace(skill.skill_id(), level);
  target->SetTemporaryStat(std::span(&guard, 1));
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

// 1220051's coolTimeR has no traced client reader, so the server cuts it
LONEMS_SKILL_COOLTIME(SkillId::kPaladinHeavenHammer) {
  const int32_t cooltime = skill.GetLevelData(level).cooltime();
  const stat::LearnedSkill cutter = user.GetLearnedSkill(
      SkillIdValue(SkillId::kPaladinHeavenHammerCooldownCutter));
  if (!cutter.learned()) {
    return cooltime;
  }
  return cooltime * (kPercent - cutter.data().cool_time_r()) / kPercent;
}

// Every buff of each live target ends, then a non-boss is stunned for time
LONEMS_ATTACK_HANDLER(SkillId::kPaladinSmiteShield) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kMobStatusActive,
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(skill.time())};
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (user.field() != field) {
      return;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const bool boss = mob->mob_template().boss() != 0;
    std::ignore =
        field->ResetMobTemporaryStat(target.mob_id, GetMobBuffStats(*mob), now);
    if (!boss) {
      std::ignore =
          field->SetMobTemporaryStat(target.mob_id, std::span(&stun, 1), now);
    }
  }
}

}  // namespace lonems::game::skill

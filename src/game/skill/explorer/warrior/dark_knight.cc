#include "game/skill/explorer/warrior/dark_knight.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/character/character_stat.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// CheckReincarnation 0x16D56E0 -> CWvsContext+28756, a SkillValues slot
constexpr size_t kReincarnationDamageValue = 0;
// CheckReincarnation 0x16D56E0 -> CWvsContext+28760, a SkillValues slot
constexpr size_t kReincarnationPddRValue = 1;

// CUser::IsReincarnation 0x1410050 needs Reincarnation n to be exactly this
constexpr int32_t kReincarnationActive = 1;

// The SkillValues slot of 1320011, the steady clock ms of its last heal
constexpr size_t kRevengeHealTimeValue = 0;

struct LearnedSkill {
  const wz::SkillEntry* skill = nullptr;
  int32_t level = 0;

  [[nodiscard]] wz::SkillLevelData data() const {
    return skill->GetLevelData(level);
  }
};

std::optional<LearnedSkill> FindLearned(const user::User& user,
                                        const SkillId id) {
  const SkillLevel level =
      GetSkillLevel(user.character_data(), SkillIdValue(id));
  if (level.level <= 0 || level.entry == nullptr) {
    return std::nullopt;
  }
  return LearnedSkill{.skill = level.entry, .level = level.level};
}

bool HoldsReason(const user::User& user, const SkillId id) {
  const int32_t reason = SkillIdValue(id);
  return std::ranges::any_of(user.buffs().temporary_stats().entries(),
                             [reason](const stat::TemporaryStatEntry& entry) {
                               return entry.reason == reason;
                             });
}

// The damage and pddR CheckReincarnation stores while HP is at its line
struct Reincarnation {
  int32_t damage = 0;
  int32_t pdd_r = 0;
};

// CWvsContext::CheckReincarnation 0x16D56E0, with integer math as the client
Reincarnation ComputeReincarnation(const user::User& user,
                                   const LearnedSkill& pact) {
  const wz::SkillLevelData data = pact.data();
  if (const int32_t hp = user.character_data().character_stat().hp;
      hp < user.stat().basic_stat().mhp * data.x() / util::kPercent32) {
    return {};
  }
  Reincarnation result{.damage = data.damage(), .pdd_r = data.pdd_r()};
  if (const std::optional<LearnedSkill> hyper =
          FindLearned(user, SkillId::kDarkKnightFinalPactDamage)) {
    result.damage += hyper->data().damage();
  }
  return result;
}

}  // namespace

int32_t GetReincarnationDamage(const SkillValues& values) {
  return static_cast<int32_t>(
      values.Get(SkillIdValue(SkillId::kDarkKnightFinalPact16),
                 kReincarnationDamageValue));
}

int32_t GetReincarnationPddR(const SkillValues& values) {
  return static_cast<int32_t>(values.Get(
      SkillIdValue(SkillId::kDarkKnightFinalPact16), kReincarnationPddRValue));
}

bool IsReincarnation(const stat::TemporaryStats& temporary) {
  const stat::TemporaryStatEntry* not_damaged =
      temporary.Get(CharacterTemporaryStat::kNotDamaged);
  const stat::TemporaryStatEntry* reincarnation =
      temporary.Get(CharacterTemporaryStat::kReincarnation);
  return not_damaged != nullptr && reincarnation != nullptr &&
         not_damaged->reason == SkillIdValue(SkillId::kDarkKnightFinalPact19) &&
         reincarnation->value == kReincarnationActive;
}

// UpdatePassiveSkillData 0x152C8AD skips it while CWvsContext+28756 is 0
LONEMS_PASSIVE_SKILL_GATE(SkillId::kDarkKnightFinalPact16) {
  return values != nullptr && GetReincarnationDamage(*values) != 0;
}

// CUserLocal::UpdatePassiveSkillData 0x152C8AD gates 1320048 on the same
LONEMS_PASSIVE_SKILL_GATE(SkillId::kDarkKnightFinalPactCriticalChance) {
  return values != nullptr && GetReincarnationDamage(*values) != 0;
}

// CWvsContext::CheckReincarnation 0x16D56E0
LONEMS_SKILL_EVENT(SkillId::kDarkKnightFinalPact16, SkillEvent::kStatChanged) {
  if (!event.stat_changed.set_field &&
      (event.stat_changed.flags & character::cs::kHp) == 0) {
    return;
  }
  constexpr int32_t kpact_id = SkillIdValue(SkillId::kDarkKnightFinalPact16);
  Reincarnation next;
  if (user.character_data().character_stat().job ==
          job::JobId(job::Job::kDarkKnight) &&
      level > 0) {
    next = ComputeReincarnation(user,
                                LearnedSkill{.skill = &skill, .level = level});
  }
  const SkillValues& values = user.skills().skill_values();
  if (values.Get(kpact_id, kReincarnationDamageValue) == next.damage &&
      values.Get(kpact_id, kReincarnationPddRValue) == next.pdd_r) {
    return;
  }
  // One CP 255 from the client covers both values
  std::array<int64_t, kSkillValueCount> pact{};
  pact[kReincarnationDamageValue] = next.damage;
  pact[kReincarnationPddRValue] = next.pdd_r;
  std::ignore = user.combat().SetClientCalcDamageValues(kpact_id, pact);
  user.stat().RecalcStats(stat::StatLayer::kPassiveSkill);
}

// A lethal hit starts the pact: full HP and MP, invincible until z kills
LONEMS_SKILL_EVENT(SkillId::kDarkKnightFinalPact16, SkillEvent::kHit) {
  if (!event.hit.lethal || level <= 0 ||
      IsReincarnation(user.buffs().temporary_stats())) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int32_t pact_id = SkillIdValue(SkillId::kDarkKnightFinalPact19);
  const wz::SkillEntry* pact = wz::SkillInfo::Get().GetSkill(pact_id);
  if (pact == nullptr || user.skills().IsSkillCoolingDown(pact_id, now)) {
    return;
  }
  const int32_t pact_level = std::min(level, pact->max_level());
  const wz::SkillLevelData data = pact->GetLevelData(pact_level);
  event.hit.prevented = true;
  const stat::TemporaryStatClock::time_point stat_now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry reincarnation =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kReincarnation, data.x(),
                             *pact, pact_level, stat_now);
  reincarnation.extra[0] = data.z();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, *pact, pact_level, stat_now),
      reincarnation,
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), *pact, pact_level, stat_now),
  };
  user.buffs().SetTemporaryStat(entries);
  const character::CharacterStat& stat = user.character_data().character_stat();
  user.stat().IncHp(user.stat().basic_stat().mhp - stat.hp);
  user.stat().IncMp(user.stat().basic_stat().mmp - stat.mp);
  int32_t cooltime = data.cooltime();
  if (const std::optional<LearnedSkill> cutter =
          FindLearned(user, SkillId::kDarkKnightFinalPactCooldownCutter)) {
    cooltime -= cooltime * cutter->data().cool_time_r() / util::kPercent32;
  }
  user.skills().SetSkillCooltime(pact_id, cooltime, now);
  const int32_t gungnir = SkillIdValue(SkillId::kDarkKnightGungnirDescent);
  if (user.skills().IsSkillCoolingDown(gungnir, now)) {
    user.skills().SetSkillCooltime(gungnir, 0, now);
  }
  util::LogInfo("[Skill] {} Final Pact: {} kills in {} s", user.character_id(),
                data.z(), data.time());
}

// The invincibility of Final Pact takes no damage
LONEMS_SKILL_EVENT(SkillId::kDarkKnightFinalPact19, SkillEvent::kHit) {
  if (IsReincarnation(user.buffs().temporary_stats())) {
    event.hit.prevented = true;
  }
}

// Reincarnation extra 0 is the kills still owed. A boss hit counts as one
LONEMS_SKILL_EVENT(SkillId::kDarkKnightFinalPact19,
                   SkillEvent::kAttackResolved) {
  const stat::TemporaryStatEntry* owed = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kReincarnation);
  if (owed == nullptr || owed->reason != skill.skill_id() ||
      owed->extra[0] <= 0 || event.attack_resolved.result == nullptr) {
    return;
  }
  int32_t kills = 0;
  for (const combat::AttackTargetResult& target :
       event.attack_resolved.result->target_list()) {
    const wz::MobTemplate* mob =
        wz::MobInfo::Get().GetMobTemplate(target.template_id);
    const bool boss_hit =
        mob != nullptr && mob->boss() != 0 && target.damage > 0;
    if (target.killed || boss_hit) {
      ++kills;
    }
  }
  if (kills == 0) {
    return;
  }
  stat::TemporaryStatEntry next = *owed;
  next.extra[0] = std::max(0, next.extra[0] - kills);
  user.buffs().SetTemporaryStat(std::span(&next, 1));
}

// The pact ended with kills owed, so the user dies
LONEMS_SKILL_EVENT(SkillId::kDarkKnightFinalPact19,
                   SkillEvent::kTemporaryStatEnded) {
  const auto owed = std::ranges::find(event.temporary_stat_ended.entries,
                                      CharacterTemporaryStat::kReincarnation,
                                      &stat::TemporaryStatEntry::stat);
  if (owed == event.temporary_stat_ended.entries.end() || owed->extra[0] <= 0 ||
      user.dead()) {
    return;
  }
  util::LogInfo("[Skill] {} Final Pact ended with {} kills owed",
                user.character_id(), owed->extra[0]);
  user.combat().OnHit(user.character_data().character_stat().hp);
}

// Final Pact and Sacrifice both ignore the Gungnir's Descent cooldown
LONEMS_SKILL_COOLTIME(SkillId::kDarkKnightGungnirDescent) {
  if (IsReincarnation(user.buffs().temporary_stats()) ||
      HoldsReason(user, SkillId::kDarkKnightSacrifice)) {
    return 0;
  }
  return skill.GetLevelData(level).cooltime();
}

LONEMS_SKILL_HANDLER(SkillId::kDarkKnightMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kDarkKnightHeroWill) { CureMobDiseases(user); }

// Absorbs the Evil Eye: y percent of max HP, IgnoreMobpdpR x and IndieBDR
LONEMS_SKILL_HANDLER(SkillId::kDarkKnightSacrifice) {
  if (user.summoned().FindSummoned(SkillIdValue(SkillId::kSpearmanEvilEye)) ==
      nullptr) {
    util::LogDebug("[Skill] {} used Sacrifice with no Evil Eye",
                   user.character_id());
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIgnoreMobpdpR, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBDR,
                             data.indie_bdr(), skill, level, now),
  };
  std::ignore =
      user.summoned().RemoveSummoned(SkillIdValue(SkillId::kSpearmanEvilEye),
                                     summoned::SummonedLeaveType::kDefault);
  user.buffs().SetTemporaryStat(entries);
  const int64_t heal =
      int64_t{user.stat().basic_stat().mhp} * data.y() / util::kPercent32;
  const int64_t room = int64_t{user.stat().basic_stat().mhp} -
                       user.character_data().character_stat().hp;
  if (std::min(heal, room) > 0) {
    user.stat().IncHp(static_cast<int32_t>(std::min(heal, room)));
  }
  const std::chrono::steady_clock::time_point steady_now =
      std::chrono::steady_clock::now();
  const int32_t gungnir = SkillIdValue(SkillId::kDarkKnightGungnirDescent);
  if (user.skills().IsSkillCoolingDown(gungnir, steady_now)) {
    user.skills().SetSkillCooltime(gungnir, 0, steady_now);
  }
}

LONEMS_SKILL_HANDLER(SkillId::kDarkKnightEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_BUFF(SkillId::kDarkKnightDarkThirst,
                  {CharacterTemporaryStat::kIndiePAD,
                   wz::SkillField::kIndiePad})

// While Dark Thirst runs, x percent of the damage dealt comes back as HP
LONEMS_SKILL_EVENT(SkillId::kDarkKnightDarkThirst,
                   SkillEvent::kAttackResolved) {
  if (!HoldsReason(user, SkillId::kDarkKnightDarkThirst) ||
      event.attack_resolved.result == nullptr || user.dead()) {
    return;
  }
  const int64_t damage = SumAttackDamage(*event.attack_resolved.result);
  const int32_t thirst_level = level > 0 ? level : 1;
  const int64_t heal =
      damage * skill.GetLevelData(thirst_level).x() / util::kPercent32;
  const int64_t room = int64_t{user.stat().basic_stat().mhp} -
                       user.character_data().character_stat().hp;
  if (std::min(heal, room) > 0) {
    user.stat().IncHp(static_cast<int32_t>(std::min(heal, room)));
  }
}

// Heals x percent of the damage to live targets, capped at y percent of max HP
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kSpearmanEvilEye,
                               SkillId::kDarkKnightRevengeOfTheEvilEye) {
  const int32_t revenge_id =
      SkillIdValue(SkillId::kDarkKnightRevengeOfTheEvilEye);
  const int64_t now_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count();
  const int64_t last =
      user.skills().skill_values().Get(revenge_id, kRevengeHealTimeValue);
  const int64_t cooltime_ms = int64_t{skill.cooltime()} * 1000;
  if (user.dead() || (last != 0 && now_ms - last < cooltime_ms)) {
    return;
  }
  int64_t damage = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (!target.killed) {
      damage += std::max<int64_t>(0, target.damage);
    }
  }
  const int64_t mhp = user.stat().basic_stat().mhp;
  const int64_t room = mhp - user.character_data().character_stat().hp;
  const int64_t heal = std::min({damage * skill.x() / util::kPercent32,
                                 mhp * skill.y() / util::kPercent32, room});
  if (heal <= 0) {
    return;
  }
  std::ignore =
      user.skills().SetSkillValue(revenge_id, kRevengeHealTimeValue, now_ms);
  user.stat().IncHp(static_cast<int32_t>(heal));
}

// Dark Impale z is the percent chance to KO each surviving non-boss target
LONEMS_ATTACK_HANDLER(SkillId::kDarkKnightDarkImpale) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr || skill.z() <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (user.field() != field) {
      return;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead() ||
        mob->mob_template().boss() != 0 || !RollSkillProp(*field, skill.z())) {
      continue;
    }
    std::ignore = field->KillMob(user, target.mob_id, now);
  }
}

}  // namespace lonems::game::skill
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <tuple>
#include <utility>

#include "game/character/character_stat.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/item/body_part.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The attacks test nIgnoreAllCounter, PDamageForPvM nIgnoreAllImmune, for 0
constexpr int32_t kOverdriveActive = 1;

struct RingStat {
  CharacterTemporaryStat stat;
  int32_t value;
};

void SetRingStats(user::User& user, const wz::SkillEntry& skill,
                  const int32_t level, const std::span<const RingStat> stats) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 4> entries{};
  size_t count = 0;
  for (const RingStat& ring : stats) {
    if (count == entries.size()) {
      break;
    }
    entries.at(count++) =
        MakeSkillTemporaryStat(ring.stat, ring.value, skill, level, now);
  }
  user.buffs().SetTemporaryStat(std::span(entries).first(count));
}

combat::MainStats RingMainStats(const user::User& user) {
  const item::WeaponType weapon =
      GetWornWeaponType(user.character_data(), item::BodyPart::kWeapon);
  const combat::MainStats main = combat::GetMainStatsByWT(
      std::to_underlying(weapon), user.stat().basic_stat());
  if (main.str || main.dex || main.int_ || main.luk) {
    return main;
  }
  // GetMainStatValueByWT 0xD05B80 lacks these, CalcDamageByWT leads with them
  switch (weapon) {
    case item::WeaponType::kScepter:
    case item::WeaponType::kFan:
      return {.int_ = true};
    case item::WeaponType::kKatana:
      return {.str = true};
    default:
      return {};
  }
}

int64_t RingMainStatValue(const user::User& user) {
  const combat::MainStats main = RingMainStats(user);
  const stat::BasicStat& stat = user.stat().basic_stat();
  return int64_t{main.str ? stat.str : 0} + (main.dex ? stat.dex : 0) +
         (main.int_ ? stat.int_ : 0) + (main.luk ? stat.luk : 0);
}

int32_t PercentOf(const int64_t base, const int32_t percent) {
  return static_cast<int32_t>(base * percent / util::kPercent);
}

void SetStatJump(user::User& user, const wz::SkillEntry& skill,
                 const int32_t level, const CharacterTemporaryStat stat,
                 const int64_t base) {
  const std::array stats = {RingStat{
      .stat = stat, .value = PercentOf(base, skill.GetLevelData(level).x())}};
  SetRingStats(user, skill, level, stats);
}

int64_t WeaponDefaultAttack(const user::User& user) {
  const int32_t weapon = combat::WornWeaponItemId(user.character_data());
  const wz::ItemTemplate* item =
      weapon == 0 ? nullptr : wz::ItemInfo::Get().GetItem(weapon);
  return item == nullptr ? 0 : std::max(item->inc_pad(), item->inc_mad());
}

[[nodiscard]] bool IsCrisisAtOrBelow(const int64_t value, const int64_t max,
                                     const int32_t percent) {
  return max > 0 && value * util::kPercent <= max * percent;
}

// The M and HM ring texts leave out the classes that use no MP
[[nodiscard]] bool HasCrisisMp(const user::User& user) {
  const int32_t job = user.character_data().character_stat().job;
  return !job::IsDemonJob(job) && !job::IsZeroJob(job);
}

// No client code triggers 80000299-80000303, so a server event does here
void CastTriggeredRing(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level,
                       const std::span<const SkillStat> rows) {
  if (user.skills().TakeSkillCooltime(skill, level,
                                      std::chrono::steady_clock::now())) {
    SetSkillStats(user, skill, level, rows);
  }
}

[[nodiscard]] bool IsCrisisStatChange(const user::User& user,
                                      const int32_t level,
                                      const uint64_t flags) {
  namespace cs = character::cs;
  return level > 0 && !user.dead() &&
         (flags & (cs::kHp | cs::kMhp | cs::kMp | cs::kMmp)) != 0;
}

}  // namespace

// CVecCtrlUser::WorkUpdateActive 0x16117F1 stops the move of this reason
LONEMS_SKILL_BUFF(SkillId::kCommonRingOfRestraint,
                  {CharacterTemporaryStat::kIndiePADR,
                   wz::SkillField::kIndiePadR},
                  {CharacterTemporaryStat::kIndieMADR,
                   wz::SkillField::kIndieMadR},
                  {CharacterTemporaryStat::kSelfWeakness, wz::SkillField::kX})

// PDamageForPvM 0xD31A0A raises a lower base damage to nSetBaseDamageByBuff
LONEMS_SKILL_BUFF(SkillId::kCommonUltimatumRing,
                  {CharacterTemporaryStat::kSetBaseDamageByBuff,
                   wz::SkillField::kX})

LONEMS_SKILL_BUFF(SkillId::kCommonLimitRing,
                  {CharacterTemporaryStat::kLimitMP, wz::SkillField::kX},
                  {CharacterTemporaryStat::kIndieBDR,
                   wz::SkillField::kIndieBdr})

LONEMS_SKILL_BUFF(SkillId::kCommonHealthCutRing,
                  {CharacterTemporaryStat::kMHPCutR, wz::SkillField::kX},
                  {CharacterTemporaryStat::kIndieBDR,
                   wz::SkillField::kIndieBdr})

LONEMS_SKILL_BUFF(SkillId::kCommonManaCutRing,
                  {CharacterTemporaryStat::kMMPCutR, wz::SkillField::kX},
                  {CharacterTemporaryStat::kIndieIgnoreMobpdpR,
                   wz::SkillField::kIndieIgnoreMobpdpR})

LONEMS_SKILL_BUFF(SkillId::kCommonDurabilityRing,
                  {CharacterTemporaryStat::kIndieMHPR,
                   wz::SkillField::kIndieMhpR})

LONEMS_SKILL_BUFF(SkillId::kCommonMaxCriticalRing,
                  {CharacterTemporaryStat::kIndieCrMax, wz::SkillField::kX})

LONEMS_SKILL_HANDLER(SkillId::kCommonCriticalDefenseRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieIgnoreMobpdpR,
              combat::GetCriticalProb(user.character_data(),
                                      user.stat().secondary_stat(),
                                      user.stat().passive_skill_data(),
                                      user.buffs().temporary_stats(),
                                      user.stat().additional_item_effect()));
}

// PDamageForPvM 0xD30925 and MDamageForPvM 0xD350D9 take this as the rate
LONEMS_SKILL_HANDLER(SkillId::kCommonCriticalShiftRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieCr,
              RingMainStatValue(user));
}

// 0xCE3104 and 0xD0C0F9 take this reason's IndieStance as the stance
LONEMS_SKILL_HANDLER(SkillId::kCommonStanceShiftRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieStance,
              RingMainStatValue(user));
}

LONEMS_SKILL_HANDLER(SkillId::kCommonTotallingRing) {
  const stat::BasicStat& basic = user.stat().basic_stat();
  const int32_t value =
      PercentOf(int64_t{basic.str} + basic.dex + basic.int_ + basic.luk,
                skill.GetLevelData(level).x());
  const combat::MainStats main = RingMainStats(user);
  std::array<RingStat, 4> stats{};
  size_t count = 0;
  for (const auto& [is_main, stat] :
       {std::pair(main.str, CharacterTemporaryStat::kIndieSTR),
        std::pair(main.dex, CharacterTemporaryStat::kIndieDEX),
        std::pair(main.int_, CharacterTemporaryStat::kIndieINT),
        std::pair(main.luk, CharacterTemporaryStat::kIndieLUK)}) {
    if (is_main) {
      stats.at(count++) = RingStat{.stat = stat, .value = value};
    }
  }
  SetRingStats(user, skill, level, std::span(stats).first(count));
}

LONEMS_SKILL_HANDLER(SkillId::kCommonLevelJumpSRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieSTR,
              user.stat().basic_stat().level);
}

LONEMS_SKILL_HANDLER(SkillId::kCommonLevelJumpDRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieDEX,
              user.stat().basic_stat().level);
}

LONEMS_SKILL_HANDLER(SkillId::kCommonLevelJumpIRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieINT,
              user.stat().basic_stat().level);
}

LONEMS_SKILL_HANDLER(SkillId::kCommonLevelJumpLRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieLUK,
              user.stat().basic_stat().level);
}

LONEMS_SKILL_HANDLER(SkillId::kCommonWeaponJumpSRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieSTR,
              WeaponDefaultAttack(user));
}

LONEMS_SKILL_HANDLER(SkillId::kCommonWeaponJumpDRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieDEX,
              WeaponDefaultAttack(user));
}

LONEMS_SKILL_HANDLER(SkillId::kCommonWeaponJumpIRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieINT,
              WeaponDefaultAttack(user));
}

LONEMS_SKILL_HANDLER(SkillId::kCommonWeaponJumpLRing) {
  SetStatJump(user, skill, level, CharacterTemporaryStat::kIndieLUK,
              WeaponDefaultAttack(user));
}

LONEMS_SKILL_BUFF(SkillId::kCommonSwiftRing,
                  {CharacterTemporaryStat::kIndieBooster,
                   wz::SkillField::kIndieBooster})

LONEMS_SKILL_BUFF(SkillId::kCommonOverdriveRing,
                  {CharacterTemporaryStat::kIgnoreAllCounter, kOverdriveActive},
                  {CharacterTemporaryStat::kIgnoreAllImmune, kOverdriveActive})

LONEMS_SKILL_BUFF(SkillId::kCommonBerserkerRing,
                  {CharacterTemporaryStat::kIndieIgnoreMobpdpR,
                   wz::SkillField::kIndieIgnoreMobpdpR},
                  {CharacterTemporaryStat::kIndiePDDR,
                   wz::SkillField::kIndiePddR},
                  {CharacterTemporaryStat::kIndieMDDR,
                   wz::SkillField::kIndieMddR})

// SetDamaged 0x150BB5B reflects nReflectDamR percent, at most mob max HP / 2
LONEMS_SKILL_BUFF(SkillId::kCommonReflectiveRing,
                  {CharacterTemporaryStat::kReflectDamR, wz::SkillField::kX})

LONEMS_SKILL_EVENT(SkillId::kCommonReflectiveRing,
                   SkillEvent::kMobHitReflected) {
  const SkillEventData::MobHitReflected& hit = event.mob_hit_reflected;
  const int32_t rate = user.buffs().temporary_stats().GetValue(
      CharacterTemporaryStat::kReflectDamR);
  field::Field* field = user.field();
  // A PowerGuard skill's hook takes a reflect that names its skill
  if (level <= 0 || rate <= 0 || field == nullptr || hit.skill_id != 0) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(hit.mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  const int64_t amount = std::min(
      {int64_t{hit.damage}, int64_t{hit.hit_damage} * rate / util::kPercent32,
       mob->max_hp() / 2});
  if (amount <= 0) {
    return;
  }
  std::ignore = field->DamageMob(
      hit.mob_id,
      field::MobDamageRequest{.attacker = user.character_id(),
                              .amount = amount,
                              .source = mob::MobDamageSource::kAttack,
                              .show_hp_to = &user},
      field::FieldClock::now());
}

LONEMS_SKILL_HANDLER(SkillId::kCommonCleansingRing) {
  const field::Field* field = user.field();
  if (field != nullptr &&
      RollSkillProp(*field, skill.GetLevelData(level).prop())) {
    CureMobDiseases(user);
  }
}

LONEMS_SKILL_BUFF(SkillId::kCommonRiskTakerRing,
                  {CharacterTemporaryStat::kIndiePADR,
                   wz::SkillField::kIndiePadR},
                  {CharacterTemporaryStat::kIndieMADR,
                   wz::SkillField::kIndieMadR})

LONEMS_SKILL_EVENT(SkillId::kCommonRiskTakerRing, SkillEvent::kHit) {
  if (event.hit.damage > 0 && !event.hit.prevented) {
    user.buffs().ResetTemporaryStat(skill.skill_id());
  }
}

LONEMS_SKILL_EVENT(SkillId::kCommonCrisisHRing, SkillEvent::kStatChanged) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (!IsCrisisStatChange(user, level, event.stat_changed.flags) ||
      !IsCrisisAtOrBelow(user.character_data().character_stat().hp,
                         user.stat().basic_stat().mhp, data.x())) {
    return;
  }
  static constexpr std::array<SkillStat, 3> kRows = {
      SkillStat{CharacterTemporaryStat::kIndiePDDR, wz::SkillField::kY},
      SkillStat{CharacterTemporaryStat::kIndieMDDR, wz::SkillField::kY},
      SkillStat{CharacterTemporaryStat::kIndieEVAR, wz::SkillField::kY}};
  CastTriggeredRing(user, skill, level, kRows);
}

LONEMS_SKILL_EVENT(SkillId::kCommonCrisisMRing, SkillEvent::kStatChanged) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (!IsCrisisStatChange(user, level, event.stat_changed.flags) ||
      !HasCrisisMp(user) ||
      !IsCrisisAtOrBelow(user.character_data().character_stat().mp,
                         user.stat().basic_stat().mmp, data.x())) {
    return;
  }
  static constexpr std::array<SkillStat, 3> kRows = {
      SkillStat{CharacterTemporaryStat::kIndiePDDR, wz::SkillField::kY},
      SkillStat{CharacterTemporaryStat::kIndieMDDR, wz::SkillField::kY},
      SkillStat{CharacterTemporaryStat::kIndieEVAR, wz::SkillField::kY}};
  CastTriggeredRing(user, skill, level, kRows);
}

LONEMS_SKILL_EVENT(SkillId::kCommonCrisisHmRing, SkillEvent::kStatChanged) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const character::CharacterStat& stat = user.character_data().character_stat();
  if (!IsCrisisStatChange(user, level, event.stat_changed.flags) ||
      !HasCrisisMp(user) ||
      !IsCrisisAtOrBelow(stat.hp, user.stat().basic_stat().mhp, data.x()) ||
      !IsCrisisAtOrBelow(stat.mp, user.stat().basic_stat().mmp, data.x())) {
    return;
  }
  static constexpr std::array<SkillStat, 2> kRows = {
      SkillStat{CharacterTemporaryStat::kIndiePADR, wz::SkillField::kY},
      SkillStat{CharacterTemporaryStat::kIndieMADR, wz::SkillField::kY}};
  CastTriggeredRing(user, skill, level, kRows);
}

LONEMS_SKILL_EVENT(SkillId::kCommonCleanStanceRing, SkillEvent::kDiseaseEnded) {
  if (level <= 0 || user.dead()) {
    return;
  }
  static constexpr std::array<SkillStat, 1> kRows = {
      SkillStat{CharacterTemporaryStat::kIndieStance, wz::SkillField::kX}};
  CastTriggeredRing(user, skill, level, kRows);
}

LONEMS_SKILL_EVENT(SkillId::kCommonCleanDefenseRing,
                   SkillEvent::kDiseaseEnded) {
  if (level <= 0 || user.dead()) {
    return;
  }
  static constexpr std::array<SkillStat, 1> kRows = {
      SkillStat{CharacterTemporaryStat::kIndieAsrR, wz::SkillField::kX}};
  CastTriggeredRing(user, skill, level, kRows);
}

}  // namespace lonems::game::skill

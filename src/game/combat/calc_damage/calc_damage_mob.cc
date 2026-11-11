#include "game/combat/calc_damage/calc_damage_mob.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/combat.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {
namespace {

using skill::SkillId;
using stat::CharacterTemporaryStat;
using util::AddWrapped;
using util::MulWrapped;
using util::TruncateToInt32;

// calc_evar 0xD034E0 constants (0x1AC8498, 0x1AF9268) and its evasion cap
constexpr double kEvarBase = 5.0;
constexpr double kEvarSqrtRate = 1.2;
constexpr int32_t kMaxEvar = 90;
// adjust_base_depense 0xD032E0 (0x1B055C8, 0x1AC7890, 0x1B0AE18)
constexpr double kDefenseFlatRate = 0.25;
constexpr double kDefenseRoundUp = 0.5;
constexpr double kPvpDefenseRate = 0.125;
constexpr int32_t kPvpLevelStep = 5;
constexpr int32_t kMaxPvpLevelBonus = 10;
constexpr int32_t kPvpDamageR = 20;
constexpr int32_t kMaxPvpDamageR = 70;
// nPvPModeType that turns on the PvP terms of adjust_base_depense
constexpr int32_t kPvpModeTypeDefense = 3;
// CalcDamage::GetMobBaseDamageRange 0xD05990 (0x1AC8088)
constexpr double kMobDamageMinRate = 0.85;
// get_modifed_level 0xD059C0 adds this while MaxLevelBuff is an Empress Prayer
constexpr int32_t kEmpressPrayerLevelBonus = 40;
// P/MDamageForMvP clamp the mob's attack to 0..99999
constexpr int32_t kMaxMobAttack = 99999;
// P/MDamageForMvP clamp the user's defense: 20000 for a Page line job
constexpr int32_t kMaxDefense = 9999;
constexpr int32_t kMaxPageDefense = 20000;
// P/MDamageForMvP clamp the result to 1..50000000 (0x1B09600)
constexpr double kMaxMobDamage = 50000000.0;
// GetStarForceDamageRate scales the damage by 3 - 2 * rate (0x1AC8090)
constexpr double kStarForceBase = 3.0;
// The vehicle PDamageForMvP cuts by 20% (table 0x1B0A7E8 holds it)
constexpr int32_t kDamageCutVehicle = 1932215;
constexpr double kDamageCutVehicleRate = 20.0;
// SpiritLink n bit that turns on Ahoy Mateys' damage cut
constexpr int32_t kSpiritLinkAhoyMateysBit = 0x8;
// The equip id / 10 a Thief's shield slot may hold instead of a shield
constexpr int32_t kThiefShieldSlotItemGroup = 135228;
// CheckP/MDamageMiss clamp the mob's ACC to 0..9999
constexpr int32_t kMaxMobAcc = 9999;
// GetMesoGuardReduce 0xD06580: half the damage, up to all with Meso Mastery
constexpr int32_t kMesoGuardBaseRate = 50;
constexpr int32_t kMesoGuardMaxRate = 100;
// The mob skills whose levels hold the mark increases
constexpr int32_t kDeathMarkMobSkill = 175;
constexpr int32_t kPainMarkMobSkill = 179;
// P/MDamageForMvP read addDam[CTS 385 n] of mob skill 800's first level
constexpr int32_t kAddDamMobSkill = 800;
constexpr int32_t kAddDamMobSkillLevel = 1;
constexpr int32_t kMaxDeathMarkLevel = 3;
constexpr int32_t kMobSkillLevelShift = 16;
constexpr int32_t kMobSkillIdMask = 0xFFFF;
constexpr double kPercent = 100.0;
// CMobTemplate::LoadAttackInfoData 0xAFBA30 reads attacks 0..16 and defaults
// attackRatio to 100. No v162.4 Mob.wz attack sets it to 0
constexpr int32_t kMaxMobAttackIndex = 16;
constexpr int32_t kDefaultAttackRatio = 100;

// The mob PAD / MAD temporary stat reasons P/MDamageForMvP read as a percent
constexpr std::array<SkillId, 6> kPercentPadReasons = {
    SkillId::kKnightThreaten,        SkillId::kDSlayer4DemonCry,
    SkillId::kNightLordFrailtyCurse, SkillId::kCrusaderPanic,
    SkillId::kHayato4HitokiriStrike, SkillId::kCommon2HitokiriStrike,
};
constexpr std::array<SkillId, 5> kPercentMadReasons = {
    SkillId::kKnightThreaten,        SkillId::kDSlayer4DemonCry,
    SkillId::kCrusaderPanic,         SkillId::kHayato4HitokiriStrike,
    SkillId::kCommon2HitokiriStrike,
};

// SetTrueDamaged 0x150E1A0: Barrier zeroes 9300166's hit in field type 13
constexpr int32_t kFixDamRBarrierFieldType = 13;
constexpr int32_t kFixDamRBarrierMob = 9300166;
// SetTrueDamaged keeps every cut at least 1
constexpr int32_t kMinFixDamRHit = 1;

// GetCounterDamage 0xD08860 rolls the global RNG only for a prob below this
constexpr int32_t kMaxCounterProb = 100;
// GetCounterDamage adds it to the third seed of the spread's CRand32
constexpr uint32_t kCounterSeedOffset = 10;
// A PCounter from mob skill 145 at these levels ends when its t passes
constexpr int32_t kTimedCounterMobSkill = 145;
constexpr std::array<int32_t, 2> kTimedCounterLevels = {18, 19};
// GetCounterDamage counts these skills as a magic attack (type 2)
constexpr std::array<SkillId, 6> kMagicCounterSkills = {
    SkillId::kArchmageFirePoisonInfernoAura,
    SkillId::kArchmageFirePoisonMegiddoFlame,
    SkillId::kArchmageFirePoisonMegiddoFlameDummy,
    SkillId::kKanna4BlackheartedCurse,
    SkillId::kArchmageThunderColdLightningOrb,
    SkillId::kFlameWizard4DragonBlaze1054,
};
// GetCounterDamage never counters these skills
constexpr std::array<SkillId, 2> kNoCounterSkills = {
    SkillId::kLuminous2BlindingPillar,
    SkillId::kZero3AdvancedBladeTempestDrawIn,
};
// The ids is_ignore_pcounter_skill 0xCE0B60 passes with no learned check
constexpr std::array<SkillId, 17> kIgnorePCounterSkills = {
    SkillId::kHidden4FireFoxSpirits110,
    SkillId::kCannonShooter4RollingRainbow,
    SkillId::kUnknownHunterSkill10,
    SkillId::kPaladinSmiteShield,
    SkillId::kWizardFirePoisonIgnite,
    SkillId::kBowMasterEnchantedQuiver17,
    SkillId::kPhantom4CarteNoir,
    SkillId::kSoulFighter4ImpalingRaysDummy,
    SkillId::kPhantom2CarteBlanche,
    SkillId::kHidden2FoxSpirits9,
    SkillId::kHidden2FoxSpirits10,
    SkillId::kDAvenger4NetherShield,
    SkillId::kHidden4FireFoxSpirits115,
    SkillId::kUnknownDAvenger4Skill1014,
    SkillId::kABurster3SoulSeeker1007,
    SkillId::kABurster3SoulSeeker1100,
    SkillId::kABurster4SoulSeekerExpert,
};
// The Morph reasons TryDoingMeleeAttack and TryDoingShootAttack test
constexpr std::array<SkillId, 3> kIgnorePCounterMorphs = {
    SkillId::kKaiser3FinalForm,
    SkillId::kKaiser4FinalForm,
    SkillId::kKaiser4FinalTrance,
};

// An int division the client would fault on returns 0 here
[[nodiscard]] constexpr int32_t DivPercent(const int32_t a, const int32_t b) {
  return MulWrapped(a, b) / 100;
}

[[nodiscard]] constexpr int32_t ClampInt(const int32_t value, const int32_t low,
                                         const int32_t high) {
  if (value <= low) {
    return low;
  }
  return value >= high ? high : value;
}

[[nodiscard]] int32_t SqrtFloor(const double value) {
  return TruncateToInt32(std::sqrt(value));
}

// P/MDamageForMvP call GetMultilateralBuff only for these jobs
[[nodiscard]] bool IsMultilateralJob(const int32_t job) {
  return job / 100 == 36 || job == 3002;
}

// The non-cash equip at a body part, CharacterData +723 for the shield slot
[[nodiscard]] int32_t NormalEquipItemId(
    const character::CharacterData& character, const item::BodyPart part) {
  const inventory::InventoryItem* equipped =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(-std::to_underlying(part)));
  return equipped == nullptr ? 0 : item::Base(equipped->item).item_id;
}

[[nodiscard]] bool IsPageLineJob(const int32_t job) {
  return job == 120 || job == 121 || job == 122;
}

[[nodiscard]] bool IsShadowerLineJob(const int32_t job) {
  return job == 420 || job == 421 || job == 422;
}

[[nodiscard]] bool IsXenonJob(const int32_t job) {
  return job / 100 == 36 || job == 3002;
}

template <size_t N>
[[nodiscard]] bool HasReason(const std::array<SkillId, N>& reasons,
                             const int32_t reason) {
  return std::ranges::any_of(reasons, [reason](const SkillId id) {
    return SkillIdValue(id) == reason;
  });
}

[[nodiscard]] LearnedSkill FindSkill(const CalcDamageSkillSource* skills,
                                     const SkillId id) {
  if (skills == nullptr) {
    return {};
  }
  return skills->GetSkill(SkillIdValue(id));
}

}  // namespace

void MobHitRand::SetSeed(const uint32_t seed1, const uint32_t seed2,
                         const uint32_t seed3) {
  hit_.Seed(seed1, seed2, seed3);
  mob_damage_.Seed(seed1, seed2, seed3);
  in_step_ = true;
}

void MobHitRand::Draw(MobHitRandoms& randoms) {
  for (uint32_t& value : randoms) {
    value = hit_.Random();
  }
}

std::optional<size_t> MobHitRand::DrawMatching(const uint32_t sent,
                                               const size_t max_steps,
                                               MobHitRandoms& randoms) {
  Rand32 probe = hit_;
  for (size_t step = 0; step < max_steps; ++step) {
    if (probe.Random() != sent) {
      continue;
    }
    randoms[0] = sent;
    for (size_t i = 1; i < kMobHitRandomCount; ++i) {
      randoms[i] = probe.Random();
    }
    hit_ = probe;
    return step;
  }
  return std::nullopt;
}

uint32_t MobHitRand::PeekMobDamage() const {
  Rand32 probe = mob_damage_;
  return probe.Random();
}

void MobHitRand::SkipMobDamage() { static_cast<void>(mob_damage_.Random()); }

// calc_evar 0xD034E0
int32_t CalcEvar(const int32_t eva, const int32_t mob_acc, const int32_t level,
                 const int32_t mob_level, const int32_t er) {
  const double base =
      kEvarBase - static_cast<double>(SqrtFloor(eva)) * kEvarSqrtRate;
  const int32_t acc_term = TruncateToInt32(
      static_cast<double>(SqrtFloor(mob_acc)) * kEvarSqrtRate + base);
  const int32_t difference = er - acc_term;
  int32_t evar = difference > 0 ? difference : 0;
  if (mob_level > level) {
    evar -= std::min(2 * (mob_level - level), evar);
  }
  return evar >= kMaxEvar ? kMaxEvar : evar;
}

// CalcDamage::CalcEvaByIgnoreEvasion 0xD036E0
int32_t CalcEvaByIgnoreEvasion(const int32_t evar,
                               const int32_t ignore_evasion) {
  const int32_t capped = evar >= 100 ? 100 : evar;
  return MulWrapped(capped, 100 - ignore_evasion) / 100;
}

// adjust_base_depense 0xD032E0
double AdjustBaseDepense(const double damage, const int32_t defense,
                         const int32_t mob_level, const int32_t level,
                         const int32_t damage_r, const int32_t reduce,
                         const int32_t ignore, const int32_t battle_pvp,
                         const bool pvp_mode) {
  int32_t flat = 0;
  if (battle_pvp != 1) {
    flat = TruncateToInt32(static_cast<double>(defense) * kDefenseFlatRate +
                           kDefenseRoundUp);
  }
  const double scaled = battle_pvp != 0 && !pvp_mode
                            ? static_cast<double>(defense) * kPvpDefenseRate
                            : kDefenseRoundUp * static_cast<double>(defense);
  int32_t root = SqrtFloor(scaled);
  const int32_t ignore_r = ClampInt(ignore, 0, 100);
  if (pvp_mode && level < mob_level) {
    root += std::min(std::abs(mob_level - level) / kPvpLevelStep,
                     kMaxPvpLevelBonus);
  }
  const double rate_term = std::max(
      static_cast<double>(MulWrapped(root, 100 - ignore_r)) / kPercent, 0.0);
  int32_t rate = damage_r + TruncateToInt32(rate_term);
  if (pvp_mode) {
    rate += kPvpDamageR;
  }
  if (battle_pvp == 0 && level < mob_level) {
    const auto gap = static_cast<uint32_t>(std::abs(mob_level - level));
    flat -= std::min(static_cast<int32_t>(4 * gap), flat);
    rate -= std::min(static_cast<int32_t>(2 * gap), rate);
  }
  if (pvp_mode) {
    rate = ClampInt(rate, 0, kMaxPvpDamageR);
  }
  const double after_flat = damage - static_cast<double>(flat);
  const double reduced =
      std::min(damage * static_cast<double>(100 - rate) / kPercent, after_flat);
  const double result = reduced - static_cast<double>(reduce);
  if (!(result > 1.0)) {
    return 1.0;
  }
  return static_cast<double>(TruncateToInt32(result));
}

// CalcDamage::GetMobBaseDamageRange 0xD05990
double GetMobBaseDamageRange(const int32_t damage, const uint32_t random) {
  return GetRand(random, static_cast<double>(damage),
                 kMobDamageMinRate * static_cast<double>(damage));
}

// get_modifed_level 0xD059C0
int32_t GetModifedLevel(const int32_t level, const MobHitBuffs& buffs) {
  int32_t modified = level & 0xFF;
  if (buffs.max_level_buff > 0 &&
      (buffs.max_level_buff_reason ==
           SkillIdValue(SkillId::kNoblesseEmpressPrayer) ||
       buffs.max_level_buff_reason ==
           SkillIdValue(SkillId::kMichael0EmpressPrayer))) {
    modified += kEmpressPrayerLevelBonus;
  }
  return modified;
}

// CalcDamage::GetDeathMarkIncrease 0xD06780
int32_t GetDeathMarkIncrease(const int32_t reason, const int32_t n) {
  const int32_t level = reason >> kMobSkillLevelShift;
  if ((reason & kMobSkillIdMask) != kDeathMarkMobSkill || level < 1 ||
      level > kMaxDeathMarkLevel) {
    return 0;
  }
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(kDeathMarkMobSkill, level);
  if (data == nullptr) {
    return 0;
  }
  int32_t increase = 0;
  if (n == 1) {
    increase = data->x;
  } else if (n == 2) {
    increase = data->y;
  }
  return increase > 0 ? increase : 0;
}

// CalcDamage::GetPainMarkIncrease 0xD06800
int32_t GetPainMarkIncrease(const int32_t reason, const int32_t n) {
  const int32_t level = reason >> kMobSkillLevelShift;
  if ((reason & kMobSkillIdMask) != kPainMarkMobSkill || level <= 0) {
    return 0;
  }
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(kPainMarkMobSkill, level);
  if (data == nullptr) {
    return 0;
  }
  const int32_t increase = MulWrapped(n, data->x);
  return increase > 0 ? increase : 0;
}

// CalcDamage::GetMesoGuardReduce 0xD06580
int32_t GetMesoGuardReduce(const CalcDamageSkillSource& skills,
                           const int64_t money, const double damage) {
  double capped = 1.0;
  if (!(damage <= 1.0)) {
    capped = kMaxMobDamage > damage ? damage : kMaxMobDamage;
  }
  const int32_t whole = TruncateToInt32(capped);
  const LearnedSkill guard =
      skills.GetSkill(SkillIdValue(SkillId::kThiefMesoguard));
  if (!guard.learned()) {
    return 0;
  }
  const int32_t guard_x = guard.data().x();
  int32_t cost_r = guard_x;
  int32_t reduce_r = kMesoGuardBaseRate;
  const LearnedSkill mastery =
      skills.GetSkill(SkillIdValue(SkillId::kThiefMasterMesoMastery));
  if (mastery.learned()) {
    const wz::SkillLevelData mastery_data = mastery.data();
    reduce_r = ClampInt(mastery_data.v() + kMesoGuardBaseRate,
                        kMesoGuardBaseRate, kMesoGuardMaxRate);
    const int32_t lowered = guard_x - mastery_data.w();
    cost_r = std::min(lowered <= 0 ? 0 : lowered, guard_x);
  }
  auto reduce = static_cast<int32_t>(static_cast<int64_t>(whole) * reduce_r /
                                     kMesoGuardMaxRate);
  const auto cost =
      static_cast<int32_t>(static_cast<int64_t>(reduce) * cost_r / 100);
  if (money < cost && cost_r != 0) {
    reduce = static_cast<int32_t>(100 * money / cost_r);
  }
  if (reduce < 0) {
    return whole;
  }
  return reduce >= whole ? whole : reduce;
}

int64_t GetMesoGuardCost(const CalcDamageSkillSource& skills,
                         const int32_t reduce) {
  const LearnedSkill guard =
      skills.GetSkill(SkillIdValue(SkillId::kThiefMesoguard));
  if (!guard.learned() || reduce <= 0) {
    return 0;
  }
  const int32_t guard_x = guard.data().x();
  int32_t cost_r = guard_x;
  const LearnedSkill mastery =
      skills.GetSkill(SkillIdValue(SkillId::kThiefMasterMesoMastery));
  if (mastery.learned()) {
    const int32_t lowered = guard_x - mastery.data().w();
    cost_r = std::min(lowered <= 0 ? 0 : lowered, guard_x);
  }
  return static_cast<int64_t>(reduce) * cost_r / kMesoGuardMaxRate;
}

// CalcDamage::CheckPDamageMiss 0xD11130 / CheckMDamageMiss 0xD112A0
bool CheckDamageMiss(const bool magic, const uint32_t random,
                     const MobHitUser& user, const MobHitMob& mob,
                     const int32_t er, const int32_t ignore_evasion) {
  if (mob.unknown_1072 != 0) {
    return false;
  }
  const MobHitBuffs& buffs = user.buffs;
  if (buffs.blessing_armor > 0 || buffs.holy_magic_shell > 0 ||
      buffs.lapidification > 0 || buffs.vamp_death > 0) {
    return true;
  }
  int32_t total_er = er;
  if (buffs.item_evade > 0) {
    total_er += buffs.item_evade;
  }
  const int32_t eva = magic ? user.eva_magic : user.eva_physical;
  const int32_t mob_acc =
      ClampInt(AddWrapped(mob.acc, mob.acc_n), 0, kMaxMobAcc);
  int32_t evar = CalcEvar(eva, mob_acc, GetModifedLevel(user.level, buffs),
                          mob.level, total_er);
  evar = CalcEvaByIgnoreEvasion(evar, ignore_evasion);
  return !(static_cast<double>(evar) < GetRand(random, kPercent, 0.0));
}

// CalcDamage::PDamageForMvP 0xD11550 / MDamageForMvP 0xD11E40
MobDamage DamageForMvP(const bool magic, const uint32_t random0,
                       Rand32& mob_damage_rand, const MobHitUser& user,
                       const MobHitMob& mob, const MobHitAttack& attack) {
  MobDamage out;
  if (attack.has_attack_info && attack.attack_success_prop > 0 &&
      random0 % 100U > static_cast<uint32_t>(attack.attack_success_prop)) {
    out.attack_success_failed = true;
    return out;
  }
  int32_t er = user.psd_er;
  if ((user.shield ||
       user.shield_slot_item_id / 10 == kThiefShieldSlotItemGroup) &&
      IsShadowerLineJob(user.job)) {
    const LearnedSkill mastery =
        FindSkill(user.skills, SkillId::kThiefShieldMastery);
    if (mastery.learned()) {
      er += mastery.data().er();
    }
  }
  const int32_t multilateral =
      IsXenonJob(user.job) ? user.multilateral_evasion : 0;
  const int32_t ignore = attack.has_attack_info ? attack.ignore_evasion : 0;
  if (CheckDamageMiss(magic, random0, user, mob, er + multilateral, ignore)) {
    out.missed = true;
    return out;
  }
  return LandedDamageForMvP(magic, mob_damage_rand, user, mob, attack);
}

MobDamage LandedDamageForMvP(const bool magic, Rand32& mob_damage_rand,
                             const MobHitUser& user, const MobHitMob& mob,
                             const MobHitAttack& attack) {
  MobDamage out;
  const MobHitBuffs& buffs = user.buffs;
  int32_t base = 0;
  if (attack.has_attack_info) {
    base = magic ? attack.mad : attack.pad;
  } else {
    base = magic ? mob.mad : mob.pad;
  }
  if (mob.forced) {
    base = magic ? mob.forced_mad : mob.forced_pad;
  }
  const int32_t temp_n = magic ? mob.mad_n : mob.pad_n;
  const int32_t temp_reason = magic ? mob.mad_reason : mob.pad_reason;
  const bool percent = magic ? HasReason(kPercentMadReasons, temp_reason)
                             : HasReason(kPercentPadReasons, temp_reason);
  int32_t attack_value = 0;
  if (temp_n != 0 && percent) {
    attack_value =
        TruncateToInt32((static_cast<double>(temp_n) / kPercent + 1.0) *
                        static_cast<double>(base));
  } else {
    attack_value = AddWrapped(base, temp_n);
  }
  attack_value = ClampInt(attack_value, 0, kMaxMobAttack);
  attack_value = ClampInt(
      AddWrapped(attack_value, magic ? mob.add_buff_mad : mob.add_buff_pad), 0,
      kMaxMobAttack);
  out.mob_random_drawn = true;
  double damage = GetMobBaseDamageRange(attack_value, mob_damage_rand.Random());
  const int32_t defense =
      ClampInt(magic ? user.mdd : user.pdd, 0,
               IsPageLineJob(user.job) ? kMaxPageDefense : kMaxDefense);
  const int32_t to_reduce = magic ? user.psd_pdd2mdx : user.psd_mdd2pdx;
  const int32_t reduce =
      to_reduce > 0
          ? DivPercent(to_reduce, magic ? user.basic_pdd : user.basic_mdd)
          : 0;
  damage = AdjustBaseDepense(
      damage, defense, mob.level, GetModifedLevel(user.level, buffs),
      magic ? user.psd_md_r : user.psd_pd_r, reduce, 0, user.battle_pvp,
      user.pvp_mode_type == kPvpModeTypeDefense);
  damage -= static_cast<double>(buffs.invincible) * damage / kPercent;
  damage -= static_cast<double>(buffs.howling_defence) * damage / kPercent;
  if (buffs.riding_vehicle_id == kDamageCutVehicle) {
    damage -= kDamageCutVehicleRate * damage / kPercent;
  }
  if (buffs.meso_guard != 0 && user.skills != nullptr) {
    out.meso_guard_reduce =
        GetMesoGuardReduce(*user.skills, user.money, damage);
  }
  const int32_t up = magic ? mob.magic_up_n : mob.power_up_n;
  if (up != 0) {
    damage = static_cast<double>(up) * damage / kPercent;
  }
  if (buffs.larkness_reason ==
          SkillIdValue(SkillId::kLuminousJrEquilibrium219) ||
      buffs.larkness_reason ==
          SkillIdValue(SkillId::kLuminousJrEquilibrium220)) {
    damage = 1.0;
  }
  if (buffs.death_mark != 0) {
    damage +=
        static_cast<double>(buffs.death_mark_increase) * damage / kPercent;
  }
  if (buffs.pain_mark != 0) {
    damage += static_cast<double>(buffs.pain_mark_increase) * damage / kPercent;
  }
  if (buffs.cross_over_chain_x0 != 0) {
    damage -= static_cast<double>(buffs.cross_over_chain_x0);
  }
  if (!magic && (buffs.spirit_link & kSpiritLinkAhoyMateysBit) != 0) {
    const LearnedSkill ahoy =
        FindSkill(user.skills, SkillId::kCaptainAhoyMateys);
    if (ahoy.learned()) {
      damage -= static_cast<double>(ahoy.data().y()) * damage / kPercent;
    }
  }
  const double star_force = GetStarForceDamageRate(user.star_force_class);
  damage = (kStarForceBase - (star_force + star_force)) * damage;
  if (buffs.add_dam_out_of_range) {
    out.unsupported = true;
  } else if (buffs.add_dam_stack != 0) {
    damage += static_cast<double>(buffs.add_dam_rate) * damage / kPercent;
  }
  double capped = 1.0;
  if (!(damage <= 1.0)) {
    capped = kMaxMobDamage < damage || kMaxMobDamage == damage ? kMaxMobDamage
                                                               : damage;
  }
  out.damage = TruncateToInt32(capped);
  return out;
}

bool IsFixDamRAttack(const MobHitAttack& attack) {
  return attack.has_attack_info &&
         (attack.fix_dam_r > 0 || attack.fix_damage > 0);
}

namespace {

// FixDamRForMvP 0xD10A00 types 1 and 3: the MvP defense on a fixed damage
[[nodiscard]] int32_t DefendFixDamR(const MobHitUser& user,
                                    const MobHitMob& mob, const bool magic,
                                    const int32_t damage) {
  const int32_t defense =
      ClampInt(magic ? user.mdd : user.fix_dam_r_pdd, 0,
               IsPageLineJob(user.job) ? kMaxPageDefense : kMaxDefense);
  const int32_t to_reduce = magic ? user.psd_pdd2mdx : user.psd_mdd2pdx;
  const int32_t reduce =
      to_reduce > 0
          ? DivPercent(to_reduce, magic ? user.basic_pdd : user.basic_mdd)
          : 0;
  return TruncateToInt32(AdjustBaseDepense(
      static_cast<double>(damage), defense, mob.level,
      GetModifedLevel(user.level, user.buffs),
      magic ? user.psd_md_r : user.psd_pd_r, reduce, 0, user.battle_pvp,
      user.pvp_mode_type == kPvpModeTypeDefense));
}

// The cut SetTrueDamaged takes off a hit, never below 1
[[nodiscard]] int32_t CutFixDamR(const int32_t damage, const int32_t base,
                                 const int32_t rate) {
  return std::max(
      static_cast<int32_t>(damage - static_cast<int64_t>(base) * rate / 100),
      kMinFixDamRHit);
}

}  // namespace

int32_t FixDamRForMvP(const MobHitUser& user, const MobHitMob& mob,
                      const MobHitAttack& attack) {
  const auto rate_damage = static_cast<int32_t>(
      static_cast<int64_t>(attack.fix_dam_r) * user.max_hp / 100);
  switch (static_cast<FixDamRType>(attack.fix_dam_r_type)) {
    case FixDamRType::kMaxHpRate:
      return rate_damage;
    case FixDamRType::kMaxHpRateDefended:
      return DefendFixDamR(user, mob, attack.magic, rate_damage);
    case FixDamRType::kFixDamage:
      return attack.fix_damage;
    case FixDamRType::kFixDamageDefendedPlusPad: {
      const int32_t defended =
          DefendFixDamR(user, mob, attack.magic, attack.fix_damage);
      return static_cast<int32_t>(
          static_cast<int64_t>(defended) * mob.pad / 100 + rate_damage);
    }
  }
  return 0;
}

int32_t GetFixDamRHitDamage(const MobHitUser& user, const MobHitMob& mob,
                            const MobHitAttack& attack, const FixDamRHit& hit) {
  int32_t base = FixDamRForMvP(user, mob, attack);
  if (hit.zero_double) {
    base = static_cast<int32_t>(static_cast<int64_t>(base) * 2);
  }
  int32_t damage = base;
  const MobHitBuffs& buffs = user.buffs;
  if (base > 0) {
    if (static_cast<FixDamRType>(attack.fix_dam_r_type) ==
        FixDamRType::kMaxHpRateDefended) {
      if (IsEquilibriumSkill(buffs.larkness_reason)) {
        damage = kMinFixDamRHit;
      } else if (buffs.bless_of_darkness > 0) {
        if (const LearnedSkill blessing =
                FindSkill(user.skills, SkillId::kLuminous2BlackBlessing);
            blessing.learned()) {
          damage = CutFixDamR(damage, damage, blessing.data().x());
        }
      }
    }
    if (buffs.elemental_charge_hit_cut > 0) {
      damage = CutFixDamR(damage, base, buffs.elemental_charge_hit_cut);
    }
    if (buffs.blessing_armor > 0) {
      damage = CutFixDamR(
          damage, base,
          FindSkill(user.skills, SkillId::kKnightDivineShield).data().y());
    }
    if (hit.smokescreen_y > 0) {
      damage = CutFixDamR(damage, base, hit.smokescreen_y);
    }
  }
  if (attack.damage_sharing_time != 0 && hit.damage_share_count > 0) {
    damage /= hit.damage_share_count;
  }
  if (buffs.barrier != 0 && hit.field_type == kFixDamRBarrierFieldType &&
      hit.template_id == kFixDamRBarrierMob) {
    damage = 0;
  }
  return damage;
}

MobHitBuffs MakeMobHitBuffs(const stat::TemporaryStats& temporary) {
  MobHitBuffs buffs;
  buffs.max_level_buff =
      temporary.GetValue(CharacterTemporaryStat::kMaxLevelBuff);
  buffs.max_level_buff_reason =
      temporary.GetReason(CharacterTemporaryStat::kMaxLevelBuff);
  buffs.blessing_armor =
      temporary.GetValue(CharacterTemporaryStat::kBlessingArmor);
  buffs.holy_magic_shell =
      temporary.GetValue(CharacterTemporaryStat::kHolyMagicShell);
  buffs.lapidification =
      temporary.GetValue(CharacterTemporaryStat::kLapidification);
  buffs.vamp_death = temporary.GetValue(CharacterTemporaryStat::kVampDeath);
  buffs.item_evade = temporary.GetValue(CharacterTemporaryStat::kItemEvade);
  buffs.invincible = temporary.GetValue(CharacterTemporaryStat::kInvincible);
  buffs.howling_defence =
      temporary.GetValue(CharacterTemporaryStat::kHowlingDefence);
  buffs.meso_guard = temporary.GetValue(CharacterTemporaryStat::kMesoGuard);
  buffs.larkness_reason =
      temporary.GetReason(CharacterTemporaryStat::kLarkness);
  buffs.death_mark = temporary.GetValue(CharacterTemporaryStat::kDeathMark);
  buffs.death_mark_increase = GetDeathMarkIncrease(
      temporary.GetReason(CharacterTemporaryStat::kDeathMark),
      buffs.death_mark);
  buffs.pain_mark = temporary.GetValue(CharacterTemporaryStat::kPainMark);
  buffs.pain_mark_increase = GetPainMarkIncrease(
      temporary.GetReason(CharacterTemporaryStat::kPainMark), buffs.pain_mark);
  buffs.cross_over_chain_x0 =
      temporary.GetExtra(CharacterTemporaryStat::kCrossOverChain, 0);
  buffs.spirit_link = temporary.GetValue(CharacterTemporaryStat::kSpiritLink);
  buffs.add_dam_stack =
      temporary.GetValue(CharacterTemporaryStat::kMobAddDamStack);
  if (buffs.add_dam_stack != 0) {
    const wz::MobSkillLevelData* data =
        wz::SkillInfo::Get().GetMobSkillLevelData(kAddDamMobSkill,
                                                  kAddDamMobSkillLevel);
    const std::span<const int32_t> add_dam =
        data == nullptr ? std::span<const int32_t>() : data->add_dam;
    if (buffs.add_dam_stack > 0 &&
        static_cast<size_t>(buffs.add_dam_stack) < add_dam.size()) {
      buffs.add_dam_rate = add_dam[static_cast<size_t>(buffs.add_dam_stack)];
    } else {
      buffs.add_dam_out_of_range = true;
    }
  }
  buffs.riding_vehicle_id =
      temporary.GetValue(CharacterTemporaryStat::kRideVehicle);
  buffs.bless_of_darkness =
      temporary.GetValue(CharacterTemporaryStat::kBlessOfDarkness);
  buffs.elemental_charge_hit_cut =
      temporary.GetExtra(CharacterTemporaryStat::kElementalCharge,
                         stat::kElementalChargeHitCutExtra);
  buffs.barrier = temporary.GetValue(CharacterTemporaryStat::kBarrier);
  return buffs;
}

MobHitAttack MakeMobHitAttack(const wz::MobTemplate& mob,
                              const int32_t attack_index) {
  MobHitAttack hit;
  const std::span<const wz::MobAttackInfo> attacks = mob.attacks();
  if (attack_index < 0 || attack_index > kMaxMobAttackIndex ||
      static_cast<size_t>(attack_index) >= attacks.size()) {
    return hit;
  }
  const wz::MobAttackInfo& attack = attacks[static_cast<size_t>(attack_index)];
  const int32_t ratio =
      attack.attack_ratio == 0 ? kDefaultAttackRatio : attack.attack_ratio;
  hit.has_attack_info = true;
  hit.pad = DivPercent(mob.pa_damage(), ratio);
  hit.mad = DivPercent(mob.ma_damage(), ratio);
  hit.ignore_evasion = attack.ignore_evasion;
  hit.magic = attack.magic != 0;
  hit.deadly_attack = attack.deadly_attack != 0;
  hit.mp_burn = attack.mp_burn;
  hit.not_miss_attack = attack.not_miss_attack != 0;
  hit.fix_dam_r = attack.fix_dam_r;
  hit.fix_dam_r_type = attack.fix_dam_r_type;
  hit.fix_damage = attack.fix_damage;
  hit.damage_sharing_time = attack.damage_sharing_time;
  return hit;
}

MobHitUser MakeMobHitUser(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::SecondaryStat& secondary, const stat::PassiveSkillData& psd,
    const stat::TemporaryStats& temporary, const CalcDamageSkillSource& skills,
    const int32_t reincarnation, const int32_t star_force_class) {
  const character::CharacterStat& stat = character.character_stat();
  MobHitUser user;
  user.skills = &skills;
  user.job = basic.job;
  user.level = stat.level;
  user.money = stat.money;
  user.shield = stat::IsShieldEquipped(character);
  user.eva_physical = secondary.GetEva(character, temporary, psd.eva_r,
                                       psd.eva_x, stat::CalcBasePeva(basic));
  user.eva_magic = secondary.GetEva(character, temporary, psd.eva_r, psd.eva_x,
                                    stat::CalcBaseMeva(basic));
  const int32_t base_pdd = stat::CalcBasePdd(basic);
  const int32_t base_mdd = stat::CalcBaseMdd(basic);
  user.basic_mdd = secondary.GetBasicMdd(base_mdd, character, temporary,
                                         psd.mdd_r, psd.mdd_x);
  user.max_hp = basic.mhp;
  const int32_t mdd_to_pdd = DivPercent(psd.mdd2pdd, user.basic_mdd);
  user.pdd =
      secondary.GetPdd(base_pdd, character, temporary, psd.pdd_r, psd.pdd_x,
                       user.shield, reincarnation, mdd_to_pdd);
  user.fix_dam_r_pdd =
      reincarnation == 0
          ? user.pdd
          : secondary.GetPdd(base_pdd, character, temporary, psd.pdd_r,
                             psd.pdd_x, user.shield, 0, mdd_to_pdd);
  user.basic_pdd = secondary.GetBasicPdd(base_pdd, character, temporary,
                                         psd.pdd_r, psd.pdd_x);
  user.mdd =
      secondary.GetMdd(base_mdd, character, temporary, psd.mdd_r, psd.mdd_x,
                       user.shield, DivPercent(psd.pdd2mdd, user.basic_pdd));
  user.psd_er = psd.er;
  user.psd_pd_r = psd.pd_r;
  user.psd_md_r = psd.md_r;
  user.psd_mdd2pdx = psd.mdd2pdx;
  user.psd_pdd2mdx = psd.pdd2mdx;
  if (IsMultilateralJob(basic.job)) {
    user.multilateral_evasion =
        stat::GetMultilateralBuff(character, stat::MultilateralBuff::kEvasion);
  }
  user.shield_slot_item_id =
      NormalEquipItemId(character, item::BodyPart::kShield);
  user.pvp_mode_type = stat.pvp_mode_type;
  user.star_force_class = star_force_class;
  user.buffs = MakeMobHitBuffs(temporary);
  return user;
}

std::optional<int32_t> GetCounterDamage(const CounterMob& mob,
                                        const CounterAttack& attack) {
  if (mob.aggro_rank != 0) {
    return 0;
  }
  if (mob.counter_prob > 0 && mob.counter_prob < kMaxCounterProb) {
    return std::nullopt;
  }
  const int32_t skill = attack.skill_id;
  const CounterAttackType type = HasReason(kMagicCounterSkills, skill)
                                     ? CounterAttackType::kMagic
                                     : attack.type;
  const bool magic = type == CounterAttackType::kMagic;
  const bool physical =
      type == CounterAttackType::kMelee || type == CounterAttackType::kShoot;
  if (attack.ignore.physical && physical) {
    return 0;
  }
  if (attack.ignore.all || HasReason(kNoCounterSkills, skill) ||
      (attack.ignore.magic && magic)) {
    return 0;
  }
  if (skill == SkillIdValue(SkillId::kAran2BodyPressure) &&
      type == CounterAttackType::kBody) {
    return 0;
  }
  const int32_t pcounter_level = mob.pcounter_reason >> kMobSkillLevelShift;
  if (mob.pcounter_n != 0 &&
      (mob.pcounter_reason & kMobSkillIdMask) == kTimedCounterMobSkill &&
      std::ranges::contains(kTimedCounterLevels, pcounter_level) &&
      mob.pcounter_expired) {
    return 0;
  }
  const int32_t n = magic ? mob.mcounter_n : mob.pcounter_n;
  const auto w = static_cast<uint32_t>(magic ? mob.mcounter_w : mob.pcounter_w);
  if (w == 0) {
    return n;
  }
  const uint32_t time = attack.update_time;
  Rand32 spread;
  spread.SetSeed(time,
                 static_cast<uint32_t>(skill) + time +
                     static_cast<uint32_t>(attack.mob_count),
                 time + static_cast<uint32_t>(attack.line_count) +
                     static_cast<uint32_t>(attack.action) + kCounterSeedOffset);
  const uint32_t half = static_cast<uint32_t>(static_cast<int32_t>(w) / 2);
  return static_cast<int32_t>(static_cast<uint32_t>(n) + spread.Random() % w -
                              half);
}

bool IsIgnorePCounterSkill(const int32_t skill_id,
                           const CalcDamageSkillSource& skills) {
  if (skill::IsMarkOfNightLordSkill(skill_id) &&
      skills.GetSkill(skill_id).learned()) {
    return true;
  }
  if (HasReason(kIgnorePCounterSkills, skill_id)) {
    return true;
  }
  if (skill_id == SkillIdValue(SkillId::kResHybrid3AegisSystem)) {
    return skills.GetSkill(skill_id).learned();
  }
  if (skill_id == SkillIdValue(SkillId::kDSlayer4DarkMetamorphosis)) {
    return skills
        .GetSkill(SkillIdValue(SkillId::kDSlayer4DarkMetamorphosisEnhance))
        .learned();
  }
  return false;
}

CounterIgnoreFlags GetCounterIgnoreFlags(const CounterAttackType type,
                                         const int32_t skill_id,
                                         const wz::SkillEntry* const entry,
                                         const stat::TemporaryStats& temporary,
                                         const CalcDamageSkillSource& skills,
                                         const bool clone) {
  CounterIgnoreFlags flags;
  const int32_t morph = temporary.GetReason(CharacterTemporaryStat::kMorph);
  if (type != CounterAttackType::kMagic) {
    flags.physical =
        HasReason(kIgnorePCounterMorphs, morph) ||
        temporary.GetValue(CharacterTemporaryStat::kIgnorePCounter) != 0;
  }
  if (type == CounterAttackType::kMelee) {
    flags.physical = flags.physical || IsIgnorePCounterSkill(skill_id, skills);
    flags.magic =
        (skill_id == SkillIdValue(SkillId::kArchmageFirePoisonInfernoAura) &&
         temporary.GetValue(CharacterTemporaryStat::kFireAura) != 0) ||
        skill_id == SkillIdValue(SkillId::kArchmageFirePoisonMegiddoFlame) ||
        skill_id == SkillIdValue(SkillId::kArchmageFirePoisonMegiddoFlameDummy);
  }
  if (IsEquilibriumSkill(
          temporary.GetReason(CharacterTemporaryStat::kLarkness))) {
    flags.magic = true;
  }
  if (type == CounterAttackType::kMelee) {
    const bool nautilus =
        temporary.GetValue(CharacterTemporaryStat::kNautilusFinalAttack) != 0;
    flags.magic =
        flags.magic ||
        (nautilus &&
         (skill_id == SkillIdValue(SkillId::kKanna4BlackheartedCurse) ||
          skill_id == SkillIdValue(SkillId::kKanna4MonkeySpirits)));
    flags.physical = flags.physical || flags.magic;
  }
  if (entry != nullptr && entry->ignore_counter()) {
    flags.physical = true;
    flags.magic = true;
  }
  if (clone && type != CounterAttackType::kMagic) {
    flags.physical = true;
    flags.magic = true;
  }
  flags.all =
      temporary.GetValue(CharacterTemporaryStat::kIgnoreAllCounter) != 0;
  return flags;
}

int32_t ReduceCounterByBlessOfDarkness(const int32_t counter,
                                       const stat::TemporaryStats& temporary,
                                       const CalcDamageSkillSource& skills) {
  if (counter <= 0 ||
      temporary.GetValue(CharacterTemporaryStat::kBlessOfDarkness) <= 0) {
    return counter;
  }
  const LearnedSkill blessing =
      skills.GetSkill(SkillIdValue(SkillId::kLuminous2BlackBlessing));
  if (!blessing.learned()) {
    return counter;
  }
  return counter - MulWrapped(counter, blessing.data().x()) / 100;
}

}  // namespace lonems::game::combat

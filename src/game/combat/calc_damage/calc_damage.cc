#include "game/combat/calc_damage/calc_damage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <string_view>

#include "game/combat/calc_damage/calc_damage_summon.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/constants/instance/commerce_constants.h"
#include "game/item/body_part.h"
#include "game/mob/mob.h"
#include "game/skill/skill.h"
#include "game/skill/skill_level.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

// CRand32::Seed 0x719160 ORs these into the three seeds
constexpr uint32_t kSeed1Bits = 0x100000;
constexpr uint32_t kSeed2Bits = 0x1000;
constexpr uint32_t kSeed3Bits = 0x10;

// get_rand 0xD05150: the roll is r % 10000000 scaled by dbl_1ADCF50
constexpr uint32_t kRandModulus = 10000000;
constexpr double kRandScale = 9999999.0;

// adjust_ramdom_damage 0xD05930 caps the mastery fraction at dbl_1B095F8
constexpr double kMaxMasteryRate = 0.95;

// GetInsightAccBonus 0xD053C0 dword_1B0A510, indexed by insight level / 5
constexpr auto kInsightAccBonus = std::to_array<int32_t>(
    {0,   10,  15,  25,  40,  60,  85,  115, 150, 190, 235,
     285, 340, 400, 465, 535, 610, 690, 775, 865, 960});
constexpr int32_t kMaxTraitLevel = 100;
constexpr int32_t kTraitLevelStep = 5;

// calc_base_damage2 0xD031C0 adds a1 / 7 to the main stat
constexpr int32_t kByHpExtraDivisor = 7;
// CalcDamageByHP 0xD06420 adds dbl_1B0AD68 to the job constant
constexpr double kByHpDamageRate = 1.3;
// GetStarForceClassByParam 0x880C20: the star percent each class starts at
constexpr auto kStarForceClassPercents =
    std::to_array<int32_t>({10, 30, 50, 70, 100});
constexpr int32_t kStarForcePercentScale = 100;

}  // namespace

Rand32::Rand32(const uint32_t seed1, const uint32_t seed2,
               const uint32_t seed3) {
  Seed(seed1, seed2, seed3);
}

void Rand32::Seed(const uint32_t seed1, const uint32_t seed2,
                  const uint32_t seed3) {
  seed1_ = seed1 | kSeed1Bits;
  seed2_ = seed2 | kSeed2Bits;
  seed3_ = seed3 | kSeed3Bits;
}

void Rand32::SetSeed(const uint32_t seed1, const uint32_t seed2,
                     const uint32_t seed3) {
  seed1_ = seed1;
  seed2_ = seed2;
  seed3_ = seed3;
}

// Three LFSRs, shifts and masks as in CRand32::Random 0x40CC10
uint32_t Rand32::Random() {
  seed1_ = (seed1_ << 12) ^ (seed1_ >> 19) ^
           (((seed1_ >> 6) ^ (seed1_ << 12)) & 0x1FFF);
  seed2_ = (seed2_ << 4) ^ (seed2_ >> 25) ^
           (((seed2_ << 4) ^ (seed2_ >> 23)) & 0x7F);
  seed3_ = (seed3_ >> 11) ^ (seed3_ << 17) ^
           (((seed3_ >> 8) ^ (seed3_ << 17)) & 0x1FFFFF);
  return seed1_ ^ seed2_ ^ seed3_;
}

void CalcDamage::SetSeed(const uint32_t seed1, const uint32_t seed2,
                         const uint32_t seed3) {
  rand_.Seed(seed1, seed2, seed3);
  in_step_ = true;
}

void CalcDamage::Draw(CalcDamageRandoms& randoms) {
  for (uint32_t& random : randoms) {
    random = rand_.Random();
  }
}

void CalcDamage::Skip(const size_t targets) {
  for (size_t i = 0; i < targets * kCalcDamageRandomCount; ++i) {
    rand_.Random();
  }
}

double GetRand(const uint32_t random, const double a, const double b) {
  if (a == b) {
    return a;
  }
  const double low = a > b ? b : a;
  const double high = a > b ? a : b;
  return low + (static_cast<double>(random % kRandModulus) * (high - low) /
                kRandScale);
}

double AdjustRandomDamage(const double base, const uint32_t random,
                          const double mastery_const, const int32_t mastery) {
  double rate = (static_cast<double>(mastery) / 100.0) + mastery_const;
  rate = std::min(rate, kMaxMasteryRate);
  return GetRand(
      random, base,
      static_cast<double>(util::TruncateToInt32((rate * base) + 0.5)));
}

double GetMasteryConstByWT(const int32_t weapon_type) {
  switch (weapon_type) {
    case 21:
    case 37:
    case 38:
    case 55:
      return 0.25;
    case 22:
    case 45:
    case 46:
    case 47:
    case 49:
    case 52:
    case 53:
      return 0.15;
    default:
      return 0.2;
  }
}

double GetJobDamageConst(const int32_t job) {
  switch (job) {
    case 110:
    case 111:
    case 112:
      return 0.1;
    case 200:
    case 210:
    case 211:
    case 212:
    case 220:
    case 221:
    case 222:
    case 230:
    case 231:
    case 232:
    case 1200:
    case 1210:
    case 1211:
    case 1212:
      return 0.2;
    default:
      return 0.0;
  }
}

double GetStarForceDamageRate(const int32_t star_force_class) {
  switch (star_force_class) {
    case 4:
      return 0.7;
    case 3:
      return 0.5;
    case 2:
      return 0.3;
    case 1:
      return 0.1;
    case 0:
      return 0.0;
    default:
      return 1.0;
  }
}

int32_t GetStarForceClassByParam(const int32_t total_chuc,
                                 const int32_t barrier) {
  if (barrier <= 0) {
    return CalcDamageAttack::kMaxStarForceClass;
  }
  const int32_t percent =
      util::MulWrapped(kStarForcePercentScale, total_chuc) / barrier;
  return static_cast<int32_t>(std::ranges::count_if(
      kStarForceClassPercents,
      [percent](const int32_t start) { return percent >= start; }));
}

double GetLevelDifferenceRate(const int32_t level_difference) {
  const int32_t clamped = std::clamp(level_difference, -5, 5);
  return (static_cast<double>(clamped + 5) * 0.02) + 1.0;
}

int32_t GetHitRate(const int32_t acc, const int32_t mob_eva,
                   const int32_t level, const int32_t mob_level,
                   const int32_t psd_ar, const int32_t temporary_ar) {
  int32_t rate = static_cast<int32_t>(std::sqrt(static_cast<double>(acc))) +
                 temporary_ar + psd_ar -
                 static_cast<int32_t>(std::sqrt(static_cast<double>(mob_eva))) +
                 105;
  rate = std::min(rate, 100);
  if (mob_level > level) {
    rate -= std::min(2 * (mob_level - level), rate);
  }
  return rate;
}

int32_t GetInsightAccBonus(const int32_t insight) {
  if (insight > kMaxTraitLevel || insight < 0) {
    return 0;
  }
  return kInsightAccBonus[static_cast<size_t>(insight / kTraitLevelStep)];
}

double GetCharismaIgnoreDefense(const int32_t charisma) {
  if (charisma > kMaxTraitLevel || charisma < 0) {
    return 0.0;
  }
  const int32_t steps = charisma / kTraitLevelStep;
  return 0.5 * static_cast<double>(steps);
}

int32_t CalcBaseDamage(const int32_t main, const int32_t second,
                       const int32_t third, const int32_t attack,
                       const double k) {
  return util::TruncateToInt32(
      (static_cast<double>(third + second + (4 * main)) / 100.0 *
       (static_cast<double>(attack) * k)) +
      0.5);
}

bool IsShootAction(const int32_t action) {
  if (action >= 22 && action <= 59) {
    return true;
  }
  switch (action) {
    case 84:
    case 114:
    case 123:
    case 124:
    case 125:
    case 129:
    case 130:
    case 136:
    case 137:
    case 156:
    case 214:
    case 217:
    case 295:
    case 296:
    case 327:
    case 383:
    case 777:
    case 778:
    case 780:
    case 840:
    case 841:
    case 876:
      return true;
    default:
      return false;
  }
}

std::string_view CalcDamageSupportName(const CalcDamageSupport support) {
  switch (support) {
    case CalcDamageSupport::kExact:
      return "exact";
    case CalcDamageSupport::kTemporaryStat:
      return "temporary stat";
    case CalcDamageSupport::kSkillBranch:
      return "skill branch";
    case CalcDamageSupport::kMissingInput:
      return "missing input";
    case CalcDamageSupport::kMob:
      return "mob";
    case CalcDamageSupport::kAttackDistance:
      return "attack distance";
    case CalcDamageSupport::kItemAddition:
      return "item addition";
    case CalcDamageSupport::kMobStatOutOfStep:
      return "mob status out of step";
    case CalcDamageSupport::kSummonedAttack:
      return "summoned attack";
    case CalcDamageSupport::kManaBurnMobMp:
      return "mana burn mob mp";
    case CalcDamageSupport::kLineCount:
      return "line count";
  }
  return "unknown";
}

namespace {

// is_stealable_skill 0x6A0C90
constexpr auto kStealableSkills = std::to_array<int32_t>({
    1001003, 1001005, 1001008, 1101006, 1101011, 1101013, 1111008, 1111010,
    1111012, 1121016, 1121052, 1121053, 1121054, 1201011, 1201012, 1201013,
    1211008, 1211010, 1211011, 1211012, 1211013, 1211014, 1221004, 1221009,
    1221011, 1221014, 1221015, 1221016, 1221052, 1221053, 1221054, 1301006,
    1301007, 1301011, 1301012, 1301013, 1311011, 1311012, 1311015, 1321012,
    1321013, 1321014, 1321052, 1321053, 1321054, 2001002, 2001008, 2001009,
    2101001, 2101004, 2101005, 2111002, 2111003, 2111008, 2111010, 2111011,
    2121003, 2121005, 2121006, 2121007, 2121011, 2121052, 2121053, 2121054,
    2121055, 2201001, 2201005, 2201008, 2211002, 2211008, 2211010, 2211011,
    2211012, 2221005, 2221006, 2221007, 2221011, 2221012, 2221052, 2221053,
    2221054, 2301002, 2301003, 2301004, 2301005, 2311001, 2311002, 2311003,
    2311004, 2311009, 2311011, 2311012, 2321001, 2321003, 2321005, 2321006,
    2321007, 2321008, 2321052, 2321053, 2321054, 2321055, 3001004, 3001007,
    3101005, 3101008, 3111003, 3111005, 3111009, 3111011, 3111013, 3121002,
    3121014, 3121015, 3121020, 3121052, 3121053, 3121054, 3201005, 3201008,
    3211005, 3211008, 3211009, 3211011, 3211012, 3221002, 3221007, 3221014,
    3221017, 3221052, 3221053, 3221054, 4001003, 4001005, 4001014, 4001334,
    4001344, 4101008, 4101010, 4111003, 4111007, 4111010, 4111015, 4121013,
    4121014, 4121015, 4121016, 4121017, 4121052, 4121053, 4121054, 4201004,
    4201009, 4201011, 4201012, 4211002, 4211003, 4211006, 4211007, 4211011,
    4221006, 4221007, 4221010, 4221013, 4221014, 4221016, 4221052, 4221053,
    4221054, 4301003, 4301004, 4311002, 4311003, 4311005, 4321002, 4321004,
    4321006, 4331000, 4331006, 4331011, 4341002, 4341004, 4341007, 4341009,
    4341011, 4341052, 4341053, 4341054, 5001002, 5001003, 5001008, 5001009,
    5001010, 5011000, 5011001, 5011006, 5081002, 5081003, 5081010, 5081011,
    5081012, 5081020, 5081021, 5091001, 5091002, 5091003, 5091005, 5101004,
    5101011, 5101012, 5101014, 5111007, 5111009, 5111010, 5111012, 5121001,
    5121007, 5121009, 5121010, 5121013, 5121015, 5121052, 5121053, 5121054,
    5121055, 5201001, 5201012, 5201013, 5201014, 5211007, 5211008, 5211010,
    5211014, 5221004, 5221013, 5221015, 5221016, 5221017, 5221018, 5221021,
    5221022, 5221052, 5221053, 5221054, 5301000, 5301001, 5301003, 5311000,
    5311002, 5311004, 5311005, 5311010, 5321000, 5321001, 5321003, 5321004,
    5321010, 5321012, 5321052, 5321053, 5321054, 5701001, 5701010, 5701011,
    5701012, 5701013, 5711001, 5711020, 5711021, 5711022, 5711024, 5721001,
    5721004, 5721052, 5721053, 5721054, 5721055, 5721061, 5721062, 5721064,
    5721065, 5721066, 5801002, 5801003, 5801004, 5801005, 5801006, 5801007,
    5811002, 5811004, 5811005, 5811006, 5811007, 5821000, 5821001, 5821002,
    5821003, 5821004, 5821005, 5821007, 5821008, 5821009, 5821010, 5901001,
    5901002, 5901003, 5901004, 5901005, 5901006, 5911001, 5911002, 5911004,
    5911005, 5911006, 5911007, 5921000, 5921003, 5921004, 5921006, 5921007,
    5921008, 5921009, 5921010, 8001000, 8001001,
});
// is_forceatom_attack_skill
constexpr auto kForceAtomAttackSkills = std::to_array<int32_t>({
    2121055,  3100010,  3120017,  4100012,  4120019,  4210014,  12000026,
    12100028, 12110028, 12120010, 13100022, 13100027, 13110022, 13110027,
    13120003, 13120010, 13121054, 14000028, 14000029, 24100003, 24120002,
    25100010, 25120115, 31221014, 35101002, 35110017, 36001005, 36100010,
    36110004, 36110012, 36120015, 61101002, 61110211, 61120007, 61121217,
    65111007, 65120011, 80001588,
});
// is_soul_mp_summon_skill
constexpr auto kSoulMpSummonSkills = std::to_array<int32_t>({
    80001217, 80001219, 80001262, 80001266, 80001269, 80001270,
    80001322, 80001323, 80001341, 80001395, 80001396, 80001493,
    80001494, 80001495, 80001496, 80001497, 80001498, 80001499,
    80001500, 80001501, 80001502, 80011149, 80011178,
});
// is_soul_mp_skill 0xC70950, the soul skills the claw mastery gate lets through
constexpr auto kSoulClawSkills = std::to_array<int32_t>({
    80001210, 80001211, 80001212, 80001213, 80001214, 80001215, 80001216,
    80001217, 80001218, 80001219, 80001266, 80001267, 80001268, 80001269,
    80001270, 80001273, 80001274, 80001280, 80001281, 80001282, 80001321,
    80001322, 80001323, 80001339, 80001340, 80001341, 80001395, 80001396,
    80001493, 80001494, 80001495, 80001496, 80001497, 80001498, 80001499,
    80001500, 80001501, 80001502,
});

template <size_t kCount>
[[nodiscard]] bool Contains(const std::array<int32_t, kCount>& sorted,
                            const int32_t id) {
  return std::ranges::binary_search(sorted, id);
}

// The client's job predicates the CalcDamage functions call
[[nodiscard]] bool IsDavengerJob(const int32_t job) {
  return job == 3101 || job == 3120 || job == 3121 || job == 3122;
}
[[nodiscard]] bool IsMichaelJob(const int32_t job) {
  return job / 100 == 51 || job == 5000;
}
[[nodiscard]] bool IsSoulmasterJob(const int32_t job) {
  return job == 1100 || job == 1110 || job == 1111 || job == 1112;
}
// is_dslayer_job 0x5B14C0
[[nodiscard]] bool IsDSlayerJob(const int32_t job) {
  return job == 3100 || job == 3110 || job == 3111 || job == 3112 ||
         job == 3001;
}
[[nodiscard]] bool IsHeroJob(const int32_t job) {
  return job == 110 || job == 111 || job == 112;
}
[[nodiscard]] bool IsAranJob(const int32_t job) {
  return job / 100 == 21 || job == 2000;
}
[[nodiscard]] bool IsCygnusJob(const int32_t job) { return job / 1000 == 1; }
[[nodiscard]] bool IsWildHunterJob(const int32_t job) {
  return job / 100 == 33;
}
[[nodiscard]] bool IsNightWalkerJob(const int32_t job) {
  return job == 1400 || job == 1410 || job == 1411 || job == 1412;
}
[[nodiscard]] bool IsHiddenJob(const int32_t job) {
  return job / 100 == 25 || job == 2005;
}
[[nodiscard]] bool IsMechanicJob(const int32_t job) { return job / 100 == 35; }
[[nodiscard]] bool IsJettJob(const int32_t job) {
  return job / 10 == 57 || job == 508;
}
[[nodiscard]] bool IsPhantomJob(const int32_t job) {
  return job / 100 == 24 || job == 2003;
}
[[nodiscard]] bool IsCannonShooterJob(const int32_t job) {
  return job / 10 == 53 || job == 501;
}
[[nodiscard]] bool IsAngelicBursterJob(const int32_t job) {
  return job / 100 == 65 || job == 6001;
}
[[nodiscard]] bool IsResHybridJob(const int32_t job) {
  return job / 100 == 36 || job == 3002;
}
[[nodiscard]] bool IsResWarriorJob(const int32_t job) {
  return job / 100 == 41 || job == 4001;
}
[[nodiscard]] bool IsLuminousJob(const int32_t job) {
  return job / 100 == 27 || job == 2004;
}
[[nodiscard]] bool IsKannaJob(const int32_t job) {
  return job / 100 == 42 || job == 4002;
}
[[nodiscard]] bool IsKaiserJobForDamage(const int32_t job) {
  return job / 100 == 61 || job == 6000;
}
[[nodiscard]] bool IsZeroJobForDamage(const int32_t job) {
  return job == 10000 || job == 10100 || job == 10110 || job == 10111 ||
         job == 10112;
}
[[nodiscard]] bool IsMercedesJobForDamage(const int32_t job) {
  return job / 100 == 23 || job == 2002;
}
[[nodiscard]] bool IsDualJobForDamage(const int32_t job) {
  return job / 10 == 43;
}
[[nodiscard]] bool IsBeastTamerJobForDamage(const int32_t job) {
  return job / 100 == 112 || job == 11000;
}
// is_beginner_job, the race novices included
[[nodiscard]] bool IsBeginnerJobForDamage(const int32_t job) {
  switch (job) {
    case 2001:
    case 2002:
    case 2003:
    case 2004:
    case 2005:
    case 3001:
    case 3002:
    case 4001:
    case 4002:
    case 5000:
    case 6000:
    case 6001:
    case 8001:
      return true;
    default:
      return job % 1000 == 0;
  }
}
// get_job_category 0x5807A0
[[nodiscard]] int32_t GetJobCategory(const int32_t job) {
  if (job / 100 == 27) {
    return 2;
  }
  if (job / 100 == 36) {
    return 4;
  }
  return job % 1000 / 100;
}

void AppendImpr(PsdDamageParam& param, const std::span<const int32_t> impr) {
  for (const int32_t value : impr) {
    if (param.impr_count == param.impr_values.size()) {
      return;
    }
    param.impr_values[param.impr_count++] = value;
  }
}

void AddAdditionPsd(PsdDamageParam& param, const stat::AdditionPsd& addition,
                    const bool emc_dam_r) {
  AppendImpr(param, addition.impr());
  param.pdam_r += addition.pdam_r;
  param.mdam_r += addition.mdam_r;
  param.bdam_r += addition.bdam_r;
  param.bpdam_r += addition.bpdam_r;
  param.dip_r += addition.dip_r;
  param.cr += addition.cr;
  param.ar += addition.ar;
  param.cd_min += addition.cd_min;
  param.cd_max += addition.cd_max;
  if (emc_dam_r) {
    param.emc_dam_r += addition.emc_dam_r;
  }
}

}  // namespace

bool IsSoulMpSummonSkill(const int32_t skill_id) {
  return std::ranges::contains(kSoulMpSummonSkills, skill_id);
}

void PsdDamageParam::SetFromPsd(const stat::PassiveSkillData& psd) {
  pad_r = psd.pad_r;
  mad_r = psd.mad_r;
  pdam_r = psd.pdam_r;
  mdam_r = psd.mdam_r;
  final_attack_dam_r = psd.final_attack_dam_r;
  pdd_r = psd.pdd_r;
  mdd_r = psd.mdd_r;
  acc_r = psd.acc_r;
  cr = psd.cr;
  ar = psd.ar;
  bdam_r = psd.bdam_r;
  nbdam_r = psd.nbdam_r;
  bpdam_r = psd.bpdam_r;
  dip_r = psd.dip_r;
  cd_min = psd.cd_min;
  cd_max = psd.cd_max;
  pad_x = psd.pad_x;
  mad_x = psd.mad_x;
  pdd_x = psd.pdd_x;
  mdd_x = psd.mdd_x;
  acc_x = psd.acc_x;
  lv2pad = psd.lv2pad;
  lv2mad = psd.lv2mad;
  acc2dam = psd.acc2dam;
  pdd2dam = psd.pdd2dam;
  mdd2dam = psd.mdd2dam;
  lv2dam_x = psd.lv2dam_x;
  lv2pdam_x = psd.lv2pdam_x;
  lv2mdam_x = psd.lv2mdam_x;
  mhp2dam_x = psd.mhp2dam_x;
  mmp2dam_x = psd.mmp2dam_x;
  inc_max_dam = psd.psd_inc_max_dam;
  emc_dam_r = psd.emc_dam_r;
  dam_absorb_shield_r = psd.dam_absorb_shield_r;
  tower_dam_r = psd.tower_dam_r;
  minion_death_prop = psd.minion_death_prop;
  abnormal_dam_r = psd.abnormal_dam_r;
  sudden_death_r = psd.sudden_death_r;
  impr_count = 0;
  AppendImpr(*this, psd.impr());
}

void PsdDamageParam::SetFromApsd(const stat::PassiveSkillData& psd,
                                 const int32_t skill_id) {
  if (skill_id == 0) {
    return;
  }
  if (const stat::AdditionPsd* addition = psd.FindAdditionPsd(skill_id);
      addition != nullptr) {
    AddAdditionPsd(*this, *addition, true);
  }
}

void PsdDamageParam::SetFromWpsd(const stat::PassiveSkillData& psd,
                                 const int32_t weapon_type) {
  if (const stat::AdditionPsd* addition = psd.FindWeaponPsd(weapon_type);
      addition != nullptr) {
    AddAdditionPsd(*this, *addition, false);
  }
}

int32_t CalcHybridBaseDamage(const int32_t first, const int32_t second,
                             const int32_t third, const int32_t fourth,
                             const int32_t attack, const double k) {
  constexpr double kHybridStatRate = 3.5;
  const double stats = (static_cast<double>(first) * kHybridStatRate) +
                       (static_cast<double>(second) * kHybridStatRate) +
                       (kHybridStatRate * static_cast<double>(third)) +
                       static_cast<double>(fourth);
  return util::TruncateToInt32(
      (stats / 100.0 * (static_cast<double>(attack) * k)) + 0.5);
}

int32_t CalcDamageByWT(const int32_t weapon_type, const CalcDamageUser& user,
                       const int32_t total_pad, const int32_t total_mad,
                       const int32_t skill_id) {
  const double job_const = GetJobDamageConst(user.job);
  const int32_t str = user.str;
  const int32_t dex = user.dex;
  const int32_t int_ = user.int_;
  const int32_t luk = user.luk;
  if (IsBeginnerJobForDamage(user.job)) {
    return CalcBaseDamage(str, dex, 0, total_pad, job_const + 1.2);
  }
  if (GetJobCategory(user.job) == 2 && !IsLuminousJob(user.job) &&
      !IsBeastTamerJobForDamage(user.job) && !IsKannaJob(user.job)) {
    return CalcBaseDamage(int_, luk, 0, total_mad, job_const + 1.0);
  }
  switch (weapon_type) {
    case 21:
      return CalcBaseDamage(int_, luk, 0, total_mad, job_const + 1.2);
    case 22:
      return CalcBaseDamage(dex, str, 0, total_pad, job_const + 1.7);
    case 24:
      return CalcHybridBaseDamage(str, dex, luk, 0, total_pad, job_const + 1.5);
    case 25:
      return CalcBaseDamage(int_, luk, 0, total_mad, job_const + 1.34);
    case 30:
    case 31:
    case 32:
      return CalcBaseDamage(str, dex, 0, total_pad, job_const + 1.2);
    case 33:
      return CalcBaseDamage(luk, dex, str, total_pad, job_const + 1.3);
    case 36:
      return CalcBaseDamage(luk, dex, 0, total_pad,
                            Contains(kStealableSkills, skill_id)
                                ? job_const + 1.2
                                : job_const + 1.3);
    case 39:
      return CalcBaseDamage(str, dex, 0, 1, job_const + 1.43);
    case 40:
    case 41:
    case 42:
    case 57:
      return CalcBaseDamage(str, dex, 0, total_pad, job_const + 1.34);
    case 43:
    case 44:
    case 56:
      return CalcBaseDamage(str, dex, 0, total_pad, job_const + 1.49);
    case 45:
    case 52:
      return CalcBaseDamage(dex, str, 0, total_pad, job_const + 1.3);
    case 46:
      return CalcBaseDamage(dex, str, 0, total_pad, job_const + 1.35);
    case 47:
      return CalcBaseDamage(luk, dex, 0, total_pad, job_const + 1.75);
    case 48:
      return CalcBaseDamage(str, dex, 0, total_pad, job_const + 1.7);
    case 49:
      return CalcBaseDamage(dex, str, 0, total_pad, job_const + 1.5);
    case 53:
      return CalcBaseDamage(std::max(str, dex), std::min(str, dex), 0,
                            total_pad, job_const + 1.5);
    case 54:
      return CalcBaseDamage(str, dex, 0, total_pad, job_const + 1.25);
    case 55:
      return CalcBaseDamage(int_, luk, 0, total_mad, job_const + 1.35);
    default:
      return 0;
  }
}

MainStats GetMainStatsByWT(const int32_t weapon_type,
                           const stat::BasicStat& stat) {
  using item::WeaponType;
  // GetMainStatValueByWT 0xD05B80 keeps 27xx and 2004 on the weapon's stats
  constexpr int32_t kLuminousJob = 27;
  constexpr int32_t kLuminousJrJob = 2004;
  constexpr int32_t kMagicianCategory = 2;
  if (IsBeginnerJobForDamage(stat.job)) {
    return {.str = true};
  }
  if (GetJobCategory(stat.job) == kMagicianCategory &&
      stat.job / 100 != kLuminousJob && stat.job != kLuminousJrJob) {
    return {.int_ = true};
  }
  switch (static_cast<WeaponType>(weapon_type)) {
    case WeaponType::kRod:
      return {.int_ = true};
    case WeaponType::kSoulShooter:
    case WeaponType::kBow:
    case WeaponType::kCrossbow:
    case WeaponType::kGun:
    case WeaponType::kDualBow:
      return {.dex = true};
    case WeaponType::kChainSword:
      return {.str = true, .dex = true, .luk = true};
    case WeaponType::kOhSword:
    case WeaponType::kOhAxe:
    case WeaponType::kOhMace:
    case WeaponType::kBarehand:
    case WeaponType::kThSword:
    case WeaponType::kThAxe:
    case WeaponType::kThMace:
    case WeaponType::kSpear:
    case WeaponType::kPolearm:
    case WeaponType::kKnuckle:
    case WeaponType::kBigSword:
    case WeaponType::kLongSword:
      return {.str = true};
    case WeaponType::kDagger:
    case WeaponType::kCane:
    case WeaponType::kThrowingGlove:
      return {.luk = true};
    case WeaponType::kHandCannon:
      return stat.str >= stat.dex ? MainStats{.str = true}
                                  : MainStats{.dex = true};
    default:
      return {};
  }
}

int32_t CalcDamageByHP(const int32_t life_tidal_extra,
                       const CalcDamageUser& user, const int32_t total_pad) {
  const double k = GetJobDamageConst(user.job) + kByHpDamageRate;
  const int32_t stat = user.str + (life_tidal_extra / kByHpExtraDivisor);
  return util::TruncateToInt32((static_cast<double>(stat) / 100.0 *
                                (static_cast<double>(total_pad) * k)) +
                               0.5);
}

double GetElementDamage(const double damage, const int32_t attribute,
                        const double element_rate, const double element_add,
                        const int32_t cap, const double element_scale,
                        const double element_reset) {
  switch (attribute) {
    case 1: {
      const double reduce =
          std::max(element_rate - (element_reset / 100.0), 0.0);
      return std::min(damage, (1.0 - reduce - element_scale) * damage);
    }
    case 2: {
      const double reduce =
          (std::max(element_rate - (element_reset / 100.0), 0.0) * 0.5) +
          element_add;
      return std::min(damage, (1.0 - reduce - element_scale) * damage);
    }
    case 3: {
      const double raised =
          std::max(damage, ((element_rate * 0.5) + element_add + 1.0) * damage);
      return std::min(static_cast<double>(cap), raised);
    }
    default:
      return damage;
  }
}

double GetElemResetByInsight(const int32_t insight) {
  if (insight > kMaxTraitLevel || insight < 0) {
    return 0.0;
  }
  const int32_t steps = insight / 10;
  return static_cast<double>(steps) * 0.5;
}

bool IsStealableSkill(const int32_t skill_id) {
  return Contains(kStealableSkills, skill_id);
}

bool IsUserCloneSkill(const int32_t skill_id) {
  using skill::SkillId;
  constexpr std::array kSkills{
      SkillId::kNightWalkerLuckySeven1020,
      SkillId::kNightWalker2TripleThrow1020,
      SkillId::kNightWalker2TripleThrow1021,
      SkillId::kNightWalker3QuadStar1020,
      SkillId::kNightWalker3QuadStar1021,
      SkillId::kNightWalker3ShadowSpark1022,
      SkillId::kNightWalker3ShadowSpark1023,
      SkillId::kNightWalker4QuintupleStarCriticalChance,
      SkillId::kNightWalker4QuintupleStar1001,
      SkillId::kNightWalker4QuintupleStar1002,
  };
  return std::ranges::any_of(kSkills, [skill_id](const SkillId id) {
    return skill::SkillIdValue(id) == skill_id;
  });
}

bool IsForceAtomAttackSkill(const int32_t skill_id) {
  return Contains(kForceAtomAttackSkills, skill_id);
}

bool IsInflationSkill(const int32_t skill_id) {
  const int32_t novice = skill::GetNoviceSkillFromRace(skill_id);
  return novice == 1092 || novice == 1094 || novice == 1095;
}

namespace {

// get_mastery_from_skill 0xCDD8E0: writes x to out whether learned or not
[[nodiscard]] int32_t GetMasteryFromSkill(const CalcDamageSkillSource& skills,
                                          const int32_t skill_id,
                                          int32_t* out = nullptr) {
  const LearnedSkill skill = skills.GetSkill(skill_id);
  if (out != nullptr) {
    *out = skill.learned() ? skill.data().x() : 0;
  }
  return skill.learned() ? skill.data().mastery() : 0;
}

// The two-skill pattern: the 4th job mastery replaces the 2nd job one
[[nodiscard]] int32_t GetUpgradedMastery(const CalcDamageSkillSource& skills,
                                         const int32_t base_skill,
                                         const int32_t upgrade_skill,
                                         int32_t* base_out = nullptr,
                                         int32_t* upgrade_out = nullptr) {
  const int32_t base = GetMasteryFromSkill(skills, base_skill, base_out);
  const int32_t upgrade =
      GetMasteryFromSkill(skills, upgrade_skill, upgrade_out);
  return upgrade > 0 ? upgrade : base;
}

[[nodiscard]] bool IsAnyOf(const int32_t id,
                           const std::initializer_list<int32_t> ids) {
  return std::ranges::find(ids, id) != ids.end();
}

[[nodiscard]] int32_t GetSwordMastery(const CalcDamageSkillSource& skills,
                                      int32_t* acc) {
  if (const int32_t hero =
          GetUpgradedMastery(skills, 1100000, 1120003, acc, nullptr);
      hero != 0) {
    return hero;
  }
  return GetUpgradedMastery(skills, 1200000, 1220018, acc, nullptr);
}

[[nodiscard]] int32_t GetPhantomCaneMastery(const CalcDamageSkillSource& skills,
                                            const int32_t job, int32_t* acc,
                                            int32_t* pad) {
  if (!IsPhantomJob(job)) {
    return 0;
  }
  const int32_t base = GetMasteryFromSkill(skills, 24100004, acc);
  if (base == 0) {
    return 0;
  }
  const int32_t upgrade = GetMasteryFromSkill(skills, 24120006, pad);
  return upgrade != 0 ? upgrade : base;
}

[[nodiscard]] int32_t GetOneHandedMastery(const CalcDamageSkillSource& skills,
                                          const int32_t job,
                                          const int32_t weapon_type,
                                          int32_t* acc, int32_t* pad) {
  if (IsMichaelJob(job)) {
    if (const int32_t michael = GetMasteryFromSkill(skills, 51100001, acc);
        michael != 0) {
      if (job != 5112) {
        return michael;
      }
      const int32_t upgrade = GetMasteryFromSkill(skills, 51120001, acc);
      return upgrade != 0 ? upgrade : michael;
    }
    return GetSwordMastery(skills, acc);
  }
  if (IsKaiserJobForDamage(job)) {
    if (weapon_type != 40) {
      return 0;
    }
    if (acc != nullptr) {
      *acc = 0;
    }
    return GetUpgradedMastery(skills, 61100006, 61120012);
  }
  if (IsSoulmasterJob(job)) {
    return GetUpgradedMastery(skills, 11100025, 11120007, acc, pad);
  }
  return GetSwordMastery(skills, acc);
}

}  // namespace

int32_t GetWeaponMasteryForWT(const CalcDamageSkillSource& skills,
                              const int32_t job, const int32_t weapon_type,
                              const int32_t attack_type, const int32_t skill_id,
                              const bool dual_dagger,
                              WeaponMasteryBonus* const bonus) {
  const bool inflation = IsInflationSkill(skill_id);
  int32_t* const acc = bonus != nullptr ? &bonus->acc : nullptr;
  int32_t* const pad = bonus != nullptr ? &bonus->pad : nullptr;
  const auto mastery = [&](const int32_t id, int32_t* const out) {
    return GetMasteryFromSkill(skills, id, out);
  };
  const auto upgraded = [&](const int32_t base, const int32_t upgrade,
                            int32_t* const base_out,
                            int32_t* const upgrade_out) {
    return GetUpgradedMastery(skills, base, upgrade, base_out, upgrade_out);
  };
  switch (weapon_type) {
    case 22: {
      if (!IsAngelicBursterJob(job) || (!inflation && attack_type > 1)) {
        return 0;
      }
      const int32_t soul_shooter = mastery(65100003, acc);
      const int32_t common = mastery(60010217, nullptr);
      if (soul_shooter == 0) {
        return common;
      }
      const int32_t expert = mastery(65120005, pad);
      return common + (expert != 0 ? expert : soul_shooter);
    }
    case 23: {
      if (!IsDavengerJob(job)) {
        return 0;
      }
      const int32_t desperado = mastery(31200005, acc);
      if (desperado == 0) {
        return 0;
      }
      const int32_t expert = mastery(31220006, acc);
      return expert != 0 && job == 3122 ? expert : desperado;
    }
    case 24: {
      if (!IsResHybridJob(job)) {
        return 0;
      }
      const int32_t base = mastery(36100006, acc);
      if (base == 0) {
        return 0;
      }
      const int32_t upgrade = mastery(36120006, pad);
      return upgrade != 0 ? upgrade : base;
    }
    case 30:
    case 40: {
      if (!inflation && attack_type != 0 &&
          (!IsAnyOf(skill_id,
                    {51001004, 51111007, 51121008, 61001101, 61111215}) ||
           attack_type != 1)) {
        return 0;
      }
      return GetOneHandedMastery(skills, job, weapon_type, acc, pad);
    }
    case 31: {
      if (!inflation && attack_type != 0) {
        return 0;
      }
      const int32_t base = mastery(1100000, acc);
      if (IsDSlayerJob(job)) {
        const int32_t slayer = mastery(31100004, acc);
        if (slayer == 0) {
          return 0;
        }
        const int32_t expert = mastery(31120008, acc);
        return expert != 0 && job == 3112 ? expert : slayer;
      }
      if (IsHeroJob(job)) {
        const int32_t upgrade = mastery(1120003, nullptr);
        return upgrade > 0 ? upgrade : base;
      }
      return base;
    }
    case 32: {
      if (!inflation && attack_type != 0) {
        return 0;
      }
      if (IsDSlayerJob(job)) {
        if (const int32_t slayer = mastery(31100004, acc); slayer != 0) {
          const int32_t expert = mastery(31120008, acc);
          return expert != 0 && job == 3112 ? expert : slayer;
        }
      }
      return upgraded(1200000, 1220018, acc, nullptr);
    }
    case 33: {
      if (!inflation && attack_type != 0 && skill_id != 1078 &&
          (skill_id != 4321002 || attack_type != 1) &&
          (skill_id != 4341052 || attack_type != 3)) {
        return 0;
      }
      if (dual_dagger && IsDualJobForDamage(job)) {
        return upgraded(4300000, 4340013, acc, pad);
      }
      return upgraded(4200000, 4220012, acc, pad);
    }
    case 36:
      return GetPhantomCaneMastery(skills, job, acc, pad);
    case 41:
      if (!inflation && attack_type != 0) {
        return 0;
      }
      return upgraded(1100000, 1120003, acc, nullptr);
    case 42:
      if (!inflation && attack_type != 0) {
        return 0;
      }
      return upgraded(1200000, 1220018, acc, nullptr);
    case 43:
      if (!inflation && attack_type != 0) {
        return 0;
      }
      return upgraded(1300000, 1320018, acc, nullptr);
    case 44:
      if (!inflation && attack_type != 0 && attack_type != 3 &&
          (!IsAnyOf(skill_id, {21000004, 21100007, 21120006}) ||
           attack_type != 1)) {
        return 0;
      }
      if (IsAranJob(job)) {
        return upgraded(21100000, 21120001, acc, pad);
      }
      return upgraded(1300000, 1320018, acc, nullptr);
    case 45:
      if (!inflation && attack_type > 1) {
        return 0;
      }
      return IsCygnusJob(job) ? upgraded(13100025, 13120006, acc, pad)
                              : upgraded(3100000, 3120005, acc, pad);
    case 46:
      if (!inflation && attack_type > 1) {
        return 0;
      }
      return IsWildHunterJob(job) ? upgraded(33100000, 33120000, acc, pad)
                                  : upgraded(3200000, 3220004, acc, pad);
    case 47: {
      const bool claw_skill =
          IsAnyOf(skill_id, {4100012, 4111003, 4121017, 4120019}) ||
          Contains(kSoulMpSummonSkills, skill_id) ||
          Contains(kSoulClawSkills, skill_id) || skill_id == 0 ||
          skill_id / 10000 / 100 == 14;
      if (!inflation && attack_type != 1 && (!claw_skill || attack_type != 0)) {
        return 0;
      }
      return IsCygnusJob(job) ? upgraded(14100023, 14120005, acc, pad)
                              : upgraded(4100000, 4120012, acc, pad);
    }
    case 48: {
      if (IsHiddenJob(job)) {
        return upgraded(25100106, 25120113, acc, nullptr);
      }
      if (!inflation && attack_type != 0 && attack_type != 3 &&
          (!IsAnyOf(skill_id,
                    {5121016, 1079, 5121013, 5101012, 5121017, 5101014}) ||
           attack_type != 1)) {
        return 0;
      }
      return IsCygnusJob(job) ? upgraded(15100023, 15120006, acc, pad)
                              : upgraded(5100001, 5121015, acc, nullptr);
    }
    case 49: {
      if (IsMechanicJob(job)) {
        const int32_t vehicle = mastery(35120000, acc);
        return vehicle != 0 ? vehicle : mastery(35100000, acc);
      }
      if (!inflation && attack_type != 1 && !IsJettJob(job)) {
        return 0;
      }
      return IsJettJob(job) ? upgraded(5700000, 5720060, acc, nullptr)
                            : upgraded(5200000, 5220020, acc, nullptr);
    }
    case 52: {
      if (!IsMercedesJobForDamage(job) || (!inflation && attack_type > 1)) {
        return 0;
      }
      const int32_t base = mastery(23100005, acc);
      if (base == 0) {
        return GetPhantomCaneMastery(skills, job, acc, pad);
      }
      const int32_t upgrade = mastery(23120009, pad);
      return upgrade != 0 ? upgrade : base;
    }
    case 53:
      if (!IsCannonShooterJob(job) || (!inflation && attack_type > 1)) {
        return 0;
      }
      return upgraded(5300005, 5320009, acc, nullptr);
    case 54:
      if (!IsResWarriorJob(job) || (!inflation && attack_type != 0)) {
        return 0;
      }
      return mastery(40010000, acc);
    case 56:
      return IsZeroJobForDamage(job) ? mastery(101000103, acc) : 0;
    case 57:
      return IsZeroJobForDamage(job) ? mastery(101000203, acc) : 0;
    default:
      return 0;
  }
}

void GetCriticalSkillLevel(const CalcDamageSkillSource& skills,
                           const int32_t job, const int32_t weapon_type,
                           const int32_t attack_type, const int32_t skill_id,
                           const bool dual_dagger, int32_t& rate,
                           int32_t& damage) {
  rate = 0;
  damage = 0;
  int32_t critical_skill = 0;
  if (job / 1000 == 3) {
    critical_skill = 30000022;
  } else {
    const bool ranged = attack_type == 1 || IsForceAtomAttackSkill(skill_id);
    switch (weapon_type) {
      case 33:
        if (!dual_dagger) {
          return;
        }
        critical_skill = 4340010;
        break;
      case 45:
      case 46:
        if (!ranged || !skill::CheckSkillRoot(job, 3000001)) {
          return;
        }
        critical_skill = 3000001;
        break;
      case 47:
        if (IsNightWalkerJob(job)) {
          critical_skill = 14100024;
          break;
        }
        if (!ranged) {
          return;
        }
        critical_skill = 4100001;
        break;
      default:
        return;
    }
  }
  const LearnedSkill skill = skills.GetSkill(critical_skill);
  if (!skill.learned()) {
    return;
  }
  const wz::SkillLevelData data = skill.data();
  rate = data.prop();
  damage = data.critical_damage_min() != 0 ? data.critical_damage_min()
                                           : data.damage();
}

int32_t GetShieldMasteryPad(const CalcDamageSkillSource& skills,
                            const int32_t job, const bool shield_equipped,
                            const int32_t secondary_item_id) {
  const bool shadower = job == 420 || job == 421 || job == 422;
  const bool paladin = job == 120 || job == 121 || job == 122;
  const bool shadower_sub = shadower && secondary_item_id / 10 == 135228;
  const bool paladin_sub = paladin && secondary_item_id / 10 == 135221;
  if (!shield_equipped && !shadower_sub && !paladin_sub) {
    return 0;
  }
  int32_t mastery_skill = 0;
  if (shadower) {
    mastery_skill = 4200010;
  } else if (paladin) {
    mastery_skill = 1210001;
  } else {
    return 0;
  }
  const LearnedSkill skill = skills.GetSkill(mastery_skill);
  return skill.learned() ? skill.data().y() : 0;
}

int32_t GetBossCriticalRate(const CalcDamageSkillSource& skills) {
  const LearnedSkill skill = skills.GetSkill(5110011);
  return skill.learned() ? std::clamp(skill.data().prop(), 0, 100) : 0;
}

LearnedSkill CharacterDataSkillSource::GetSkill(const int32_t skill_id) const {
  const skill::SkillLevel level = skill::GetSkillLevel(*character_, skill_id);
  return LearnedSkill{.level = level.level, .entry = level.entry};
}

namespace {

// nAttackType as TryDoingMeleeAttack and TryDoingShootAttack pass it
constexpr int32_t kAttackTypeMelee = 0;
constexpr int32_t kAttackTypeShoot = 1;
// TryDoingBodyAttack 0x151C35D pushes nAttackType 3 to PDamageForPvM
constexpr int32_t kAttackTypeBody = 3;

// TryDoingMeleeAttack 0x14E577C: these never call P/MDamageForPvM
constexpr auto kCalcDamageFreeSkills =
    std::to_array<skill::SkillId>({skill::SkillId::kCommon2FireCannon,
                                   skill::SkillId::kCommon2MagicArrowShower});
// GetVoyageSkillDamage 0x14942F3: dbl_1AFB050 turns the power into a rate
constexpr double kVoyagePowerRate = 0.01;
// GetVoyageSkillDamage 0x149434A: 500 * (rand % 5 + 1)
constexpr int32_t kFireCannonRollStep = 500;
// GetVoyageSkillDamage 0x1494379: dbl_1BE9FD0 per level above 140
constexpr int32_t kFireCannonBaseLevel = 140;
constexpr double kFireCannonLevelRate = -0.1;
// GetVoyageSkillDamage 0x1494379 adds 1 after the level term
constexpr int32_t kFireCannonDamageBonus = 1;

// get_element_attribute 0xAF8890, the CMobTemplate::RegisterMob elemAttr parse
int32_t MobElementIndex(const char letter) {
  switch (letter) {
    case 'P':
    case 'p':
      return 0;
    case 'I':
    case 'i':
      return 1;
    case 'F':
    case 'f':
      return 2;
    case 'L':
    case 'l':
      return 3;
    case 'S':
    case 's':
      return 4;
    case 'H':
    case 'h':
      return 5;
    case 'D':
    case 'd':
      return 6;
    case 'U':
    case 'u':
      return 7;
    case 'G':
    case 'g':
      return 8;
    default:
      return -1;
  }
}

// is_mad_skill 0xC6F980 without is_normal_mage_skill and CItemInfo's exclusion
bool IsMadSkill(const int32_t job, const int32_t skill_id) {
  return skill_id != 0 &&
         (GetJobCategory(job) == 2 || job / 100 == 42 || job == 4002);
}

}  // namespace

int32_t GetCalcDamageAttackType(const AttackType type) {
  switch (type) {
    case AttackType::kShoot:
      return kAttackTypeShoot;
    case AttackType::kBody:
      return kAttackTypeBody;
    default:
      return kAttackTypeMelee;
  }
}

bool IsCalcDamageFreeSkill(const int32_t skill_id) {
  return std::ranges::contains(kCalcDamageFreeSkills,
                               static_cast<skill::SkillId>(skill_id));
}

VoyageSkillDamage GetVoyageSkillDamage(const VoyageSkillDamageInput& input,
                                       const bool boss) {
  int32_t pad = input.vessel_pad;
  // The rate is stored as a float before the multiply
  if (input.field_type == constants::kVoyageFieldType && input.power_up > 0) {
    const auto rate = static_cast<float>(static_cast<double>(input.power_up) *
                                         kVoyagePowerRate);
    pad += static_cast<int32_t>(static_cast<double>(input.vessel_pad) *
                                static_cast<double>(rate));
  }
  VoyageSkillDamage damage;
  const auto voyage_skill = static_cast<skill::SkillId>(input.skill_id);
  if (!boss && voyage_skill == skill::SkillId::kCommon2FireCannon) {
    const double level_rate =
        static_cast<double>(int32_t{input.character_level} -
                            kFireCannonBaseLevel) *
        kFireCannonLevelRate;
    for (size_t roll = 0; roll < kMaxVoyageSkillDamages; ++roll) {
      const auto spread = static_cast<double>(kFireCannonRollStep *
                                              static_cast<int32_t>(roll + 1));
      damage.values[damage.count++] =
          pad - static_cast<int32_t>(spread * level_rate) +
          kFireCannonDamageBonus;
    }
    return damage;
  }
  damage.values[damage.count++] =
      !boss && voyage_skill == skill::SkillId::kCommon2MagicArrowShower
          ? input.skill_damage + pad
          : pad;
  return damage;
}

bool IsMDamageAttack(const AttackType type, const int32_t job,
                     const int32_t skill_id) {
  return type == AttackType::kMagic || IsMadSkill(job, skill_id);
}

CalcDamageSkill MakeCalcDamageSkill(const wz::SkillEntry* entry,
                                    const int32_t level) {
  CalcDamageSkill skill;
  if (entry == nullptr) {
    skill.element_known = true;
    return skill;
  }
  const LearnedSkill learned{.level = level, .entry = entry};
  const wz::SkillLevelData data = learned.data();
  skill.skill_id = entry->skill_id();
  skill.level = level;
  skill.skill_type = entry->skill_type();
  skill.damage = data.damage();
  skill.fix_damage = data.fix_damage();
  skill.damage_to_boss = data.damage_to_boss();
  skill.mob_count = data.mob_count();
  skill.damage_over = entry->Has(wz::SkillField::kMDamageOver)
                          ? data.m_damage_over()
                          : kDefaultDamageOver;
  skill.data = data;
  skill.element = entry->element();
  skill.element_known = true;
  return skill;
}

CalcDamageMob MakeCalcDamageMob(const wz::MobTemplate& mob,
                                const int64_t max_hp,
                                const bool has_temporary_stat) {
  CalcDamageMob out;
  out.template_id = mob.template_id();
  out.level = mob.level();
  out.pdr = mob.pd_rate();
  out.mdr = mob.md_rate();
  out.eva = mob.eva();
  out.max_hp = static_cast<int32_t>(
      std::clamp<int64_t>(max_hp, 0, std::numeric_limits<int32_t>::max()));
  out.template_boss = mob::IsBossTemplate(mob);
  out.boss = out.template_boss;
  out.party_bonus_mob = mob.party_bonus_mob() != 0;
  out.minion = mob.minion() != 0;
  out.tower = mob.tower() != 0;
  // CalcDamage reads CMobTemplate +0x200, which Mob.wz basicDamage fills
  out.fixed_damage = mob.basic_damage();
  out.has_temporary_stat = has_temporary_stat;
  const std::string_view attributes = mob.elem_attr();
  for (size_t i = 0; i < attributes.size();) {
    const int32_t index = MobElementIndex(attributes[i]);
    ++i;
    int32_t value = 0;
    while (i < attributes.size() && attributes[i] >= '0' &&
           attributes[i] <= '9') {
      value = (value * 10) + (attributes[i] - '0');
      ++i;
    }
    if (index < 0) {
      break;
    }
    out.damaged_elem_attr[static_cast<size_t>(index)] = value;
  }
  out.has_element_attribute = std::ranges::any_of(
      out.damaged_elem_attr, [](const int32_t value) { return value != 0; });
  return out;
}

int32_t GetMobCategory(const wz::MobTemplate& mob) {
  // A boss that gives no party bonus (+780) keeps category 0
  if (mob::IsBossTemplate(mob) && mob.party_bonus_mob() == 0) {
    return 0;
  }
  return mob.category();
}

CalcDamageAdditional MakeCalcDamageAdditional(
    const stat::AdditionalItemEffect& additional) {
  return CalcDamageAdditional{
      .skills = additional.skills(),
      .mob_category_damage = additional.mob_category_damage,
      .elem_boost = additional.elem_boost,
      .critical_rate = additional.critical_prob,
      .critical_min = additional.critical_damage,
      .boss_rate = additional.boss_prob,
      .boss_damage = additional.boss_damage,
  };
}

namespace {

using stat::CharacterTemporaryStat;

// apply_ignore_mob_def clamps the mob defense at dbl_1ADAFD8
constexpr double kMaxMobDefense = 500.0;
constexpr double kPercent = 100.0;

// get_common_ignore_def 0xD2C7E0 and apply_ignore_mob_def push at most these
constexpr size_t kMaxIgnoreDefenseValues = 64;

int32_t TemporaryValue(const CalcDamageUser& user,
                       const CharacterTemporaryStat stat) {
  return user.temporary_stats != nullptr ? user.temporary_stats->GetValue(stat)
                                         : 0;
}

int32_t TemporaryReason(const CalcDamageUser& user,
                        const CharacterTemporaryStat stat) {
  return user.temporary_stats != nullptr ? user.temporary_stats->GetReason(stat)
                                         : 0;
}

int32_t TemporaryExtra(const CalcDamageUser& user,
                       const CharacterTemporaryStat stat, const size_t index) {
  return user.temporary_stats != nullptr
             ? user.temporary_stats->GetExtra(stat, index)
             : 0;
}

class IgnoreDefenseList {
 public:
  void Push(const int32_t value) {
    if (count_ < values_.size()) {
      values_[count_++] = value;
    }
  }
  void PushAll(const std::span<const int32_t> values) {
    for (const int32_t value : values) {
      Push(value);
    }
  }
  [[nodiscard]] std::span<const int32_t> values() const {
    return std::span(values_).first(count_);
  }

 private:
  std::array<int32_t, kMaxIgnoreDefenseValues> values_{};
  size_t count_ = 0;
};

}  // namespace

double ApplyIgnoreMobDef(const bool physical, const CalcDamageUser& user,
                         const CalcDamageSkill& skill, const CalcDamageMob& mob,
                         const double charisma_ignore,
                         const int32_t ignore_defense_a10,
                         const int32_t magic_ignore_defense,
                         const int32_t ignore_defense_a12) {
  const int32_t base = physical ? mob.pdr : mob.mdr;
  const int32_t base_rate = physical ? mob.pdr_rate : mob.mdr_rate;
  double defense = 0.0;
  if (base != 0) {
    defense =
        std::clamp(((static_cast<double>(base_rate) / kPercent) + 1.0) * base,
                   0.0, kMaxMobDefense);
  }
  defense =
      std::clamp(defense + (physical ? mob.add_buff_pdr : mob.add_buff_mdr),
                 0.0, kMaxMobDefense);
  const CalcDamageMobStatus* debuff =
      mob.FindStatus(mob::MobStatFlag::kBMageDebuff);
  const int32_t debuff_value = debuff != nullptr ? debuff->value : 0;
  defense *= 1.0 - (static_cast<double>(debuff_value) / kPercent);
  if (defense <= 0.0) {
    return 0.0;
  }
  defense = std::min(defense, kMaxMobDefense);

  IgnoreDefenseList list;
  list.PushAll(user.item_ignore_target_def);
  list.PushAll(user.psd.impr());
  if (const int32_t value =
          TemporaryValue(user, CharacterTemporaryStat::kIgnoreTargetDEF);
      value > 0) {
    list.Push(value);
  }
  const int32_t mobpdp =
      TemporaryExtra(user, CharacterTemporaryStat::kIgnoreMobpdpR, 0) *
      TemporaryValue(user, CharacterTemporaryStat::kIgnoreMobpdpR);
  if (mobpdp > 0) {
    list.Push(mobpdp);
  }
  if (const int32_t value =
          TemporaryExtra(user, CharacterTemporaryStat::kSharpEyes, 0);
      value > 0) {
    list.Push(value);
  }
  if (const int32_t value =
          TemporaryValue(user, CharacterTemporaryStat::kIndieIgnoreMobpdpR);
      value > 0) {
    list.Push(value);
  }
  if (ignore_defense_a10 > 0) {
    list.Push(ignore_defense_a10);
  }
  if (ignore_defense_a12 > 0) {
    list.Push(ignore_defense_a12);
  }
  if (physical) {
    const int32_t id = skill.skill_id;
    if (id == 65121101 || id == 65121007 || id == 65121008) {
      if (const int32_t value =
              TemporaryValue(user, CharacterTemporaryStat::kTrinity);
          value > 0) {
        list.Push(value);
      }
    }
    if (id == 4341052 &&
        TemporaryValue(user, CharacterTemporaryStat::kAsura) != 0) {
      list.Push(skill.data.x());
    }
  } else {
    list.Push(magic_ignore_defense);
  }

  for (const int32_t value : list.values()) {
    const double ignore = std::min(static_cast<double>(value), kPercent);
    defense -= ignore * defense / kPercent;
    if (defense <= 0.0) {
      return 0.0;
    }
  }
  if (charisma_ignore <= 0.0) {
    return defense;
  }
  return defense - (std::min(charisma_ignore, kPercent) * defense / kPercent);
}

double ScaleOwnedElementModifier(const int32_t character_id,
                                 const int32_t party_id,
                                 const CalcDamageOwnedElement& element) {
  if (element.value == 0) {
    return 0.0;
  }
  const double value = static_cast<double>(element.value) / kPercent;
  if (element.mode == 0) {
    if (element.owner_character_id != 0 &&
        element.owner_character_id != character_id) {
      return value * static_cast<double>(element.party_rate) / kPercent;
    }
    return value;
  }
  if (element.mode != 1) {
    return 0.0;
  }
  if (character_id == element.owner_character_id) {
    return value;
  }
  if (party_id != 0 && element.party_id != 0 && party_id == element.party_id) {
    return value * static_cast<double>(element.party_rate) / kPercent;
  }
  return 0.0;
}

bool IsSkillCastItemSkill(const int32_t skill_id) {
  return skill_id ==
             skill::SkillIdValue(skill::SkillId::kCommonHalloweenPumpkin) ||
         skill_id ==
             skill::SkillIdValue(skill::SkillId::kUnknownCommonSkill1128);
}

int32_t GetDamageParamForConsumeItemSkill(const int32_t level,
                                          const int32_t job) {
  // The four level bands _GetDamageParam_ForConsumeItemSkill splits at
  constexpr std::array<int32_t, 3> kBands = {30, 70, 120};
  // The nX of each band per get_job_category, the last row for the rest
  constexpr std::array<std::array<int32_t, 4>, 5> kParams = {{
      {170, 320, 470, 680},
      {180, 340, 500, 720},
      {170, 320, 480, 690},
      {150, 280, 420, 600},
      {160, 300, 450, 650},
  }};
  // get_job_category 2 is the first row
  constexpr int32_t kFirstCategory = 2;
  const int32_t category = GetJobCategory(job) - kFirstCategory;
  const size_t row = category >= 0 && category < 4
                         ? static_cast<size_t>(category)
                         : kParams.size() - 1;
  size_t band = 0;
  while (band < kBands.size() && level >= kBands[band]) {
    ++band;
  }
  return kParams[row][band];
}

namespace {

// get_boss_combo_damage_param 0xCDF470: boss damage of the orbs past the first
int32_t GetComboBossDamage(const CalcDamageUser& user, const int32_t orbs) {
  if (orbs < 1 || user.skills == nullptr) {
    return 0;
  }
  const LearnedSkill synergy = user.skills->GetSkill(
      skill::SkillIdValue(skill::SkillId::kCrusaderComboSynergy));
  const LearnedSkill advanced = user.skills->GetSkill(
      skill::SkillIdValue(skill::SkillId::kHeroAdvancedCombo));
  const LearnedSkill boss_rush = user.skills->GetSkill(
      skill::SkillIdValue(skill::SkillId::kHeroAdvancedComboAttackBossRush));
  if (synergy.level == 0) {
    return 0;
  }
  const int32_t per_orb = boss_rush.level > 0 ? boss_rush.data().w() : 0;
  const int32_t max_orbs =
      advanced.level != 0 ? advanced.data().x() : synergy.data().x();
  return util::MulWrapped(std::min(orbs, max_orbs), per_orb);
}

}  // namespace

int32_t GetBossDamageRate(const CalcDamageUser& user) {
  int32_t bless = 0;
  if (TemporaryValue(user, CharacterTemporaryStat::kAdvancedBless) != 0) {
    bless = TemporaryExtra(user, CharacterTemporaryStat::kAdvancedBless, 0);
  }
  int32_t rate = util::AddWrapped(
      util::MulWrapped(TemporaryExtra(user, CharacterTemporaryStat::kBdR, 0),
                       TemporaryValue(user, CharacterTemporaryStat::kBdR)),
      TemporaryValue(user, CharacterTemporaryStat::kIndieBDR));
  rate = util::AddWrapped(
      rate, TemporaryValue(user, CharacterTemporaryStat::kNextAttackEnhance));
  if (const int32_t level =
          TemporaryValue(user, CharacterTemporaryStat::kPreparation);
      level != 0) {
    const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(
        TemporaryReason(user, CharacterTemporaryStat::kPreparation));
    if (entry != nullptr) {
      rate = util::AddWrapped(rate,
                              DamageBranchContext::LevelData(entry, level).y());
    }
  }
  const int32_t orbs =
      TemporaryValue(user, CharacterTemporaryStat::kComboCounter) - 1;
  return util::AddWrapped(
      util::AddWrapped(util::AddWrapped(user.psd.bdam_r, user.boss_dam_r),
                       util::AddWrapped(bless, rate)),
      GetComboBossDamage(user, orbs));
}

bool HasUnsupportedTemporaryStat(const stat::TemporaryStats& temporary_stats) {
  return std::ranges::any_of(
      temporary_stats.entries(), [](const stat::TemporaryStatEntry& entry) {
        return !stat::IsSupportedTemporaryStat(entry.stat);
      });
}

namespace {

bool TakesUnportedStatToDamage(const CalcDamageUser& user) {
  return !user.stat_to_damage_known &&
         (user.psd.acc2dam != 0 || user.psd.pdd2dam != 0 ||
          user.psd.mdd2dam != 0);
}

}  // namespace

CalcDamageSupport GetCalcDamageSupport(const CalcDamageSkillSource& skills,
                                       const AttackType type,
                                       const CalcDamageUser& user,
                                       const CalcDamageSkill& skill,
                                       const CalcDamageMob& mob,
                                       const CalcDamageAttack& attack) {
  static_cast<void>(skills);
  static_cast<void>(type);
  if (TakesUnportedDamageBranch(user, skill, mob, attack)) {
    return CalcDamageSupport::kSkillBranch;
  }
  return GetCalcDamageInputSupport(user, skill, mob);
}

CalcDamageSupport GetCalcDamageInputSupport(const CalcDamageUser& user,
                                            const CalcDamageSkill& skill,
                                            const CalcDamageMob& mob) {
  if (user.unsupported_temporary_stat) {
    return CalcDamageSupport::kTemporaryStat;
  }
  if (mob.has_temporary_stat && mob.statuses.empty()) {
    return CalcDamageSupport::kMob;
  }
  if ((skill.skill_id != 0 && !skill.element_known) || user.skills == nullptr ||
      TakesUnportedStatToDamage(user)) {
    return CalcDamageSupport::kMissingInput;
  }
  return CalcDamageSupport::kExact;
}

}  // namespace lonems::game::combat

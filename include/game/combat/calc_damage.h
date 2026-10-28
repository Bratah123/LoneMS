#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"

namespace lonems::game::combat {

// CRand32
class Rand32 {
 public:
  Rand32() = default;
  Rand32(uint32_t seed1, uint32_t seed2, uint32_t seed3);

  // CRand32::Seed 0x719160
  void Seed(uint32_t seed1, uint32_t seed2, uint32_t seed3);
  // CRand32::Random 0x40CC10
  uint32_t Random();

  [[nodiscard]] std::array<uint32_t, 3> state() const {
    return {seed1_, seed2_, seed3_};
  }
  friend bool operator==(const Rand32&, const Rand32&) = default;

 private:
  uint32_t seed1_ = 0;
  uint32_t seed2_ = 0;
  uint32_t seed3_ = 0;
};

// P/MDamageForPvM draw this many randoms per target, whatever the attack does
inline constexpr size_t kCalcDamageRandomCount = 11;
using CalcDamageRandoms = std::array<uint32_t, kCalcDamageRandomCount>;

// get_rand 0xD05150
[[nodiscard]] double GetRand(uint32_t random, double a, double b);
// adjust_ramdom_damage 0xD05930
[[nodiscard]] double AdjustRandomDamage(double base, uint32_t random,
                                        double mastery_const, int32_t mastery);
// CalcDamage::GetMasteryConstByWT 0xD03570
[[nodiscard]] double GetMasteryConstByWT(int32_t weapon_type);
// get_job_damage_const 0xD023D0
[[nodiscard]] double GetJobDamageConst(int32_t job);
// GetStarForceDamageRate 0x880C70
[[nodiscard]] double GetStarForceDamageRate(int32_t star_force_class);
// sub_D035F0, the rate the BasicStat level minus the mob level gives
[[nodiscard]] double GetLevelDifferenceRate(int32_t level_difference);
// sub_D03490, the hit rate a 0-100 roll is checked against
[[nodiscard]] int32_t GetHitRate(int32_t acc, int32_t mob_eva, int32_t level,
                                 int32_t mob_level, int32_t psd_ar,
                                 int32_t temporary_ar);
// BasicStat::GetInsightAccBonus 0xD053C0
[[nodiscard]] int32_t GetInsightAccBonus(int32_t insight);
// sub_D052A0, the ignore defense percent charisma gives
[[nodiscard]] double GetCharismaIgnoreDefense(int32_t charisma);
// calc_base_damage 0xD03140 without the PvP branch
[[nodiscard]] int32_t CalcBaseDamage(int32_t main, int32_t second,
                                     int32_t third, int32_t attack, double k);
// is_shoot_action 0x560730
[[nodiscard]] bool IsShootAction(int32_t action);

// CalcDamage::PSD_DAMAGE_PARAM, built per attack by SetFromPSD / APSD / WPSD
inline constexpr size_t kMaxPsdDamageImpr =
    stat::kMaxPsdImpr + (2 * stat::kMaxAdditionPsdImpr);
struct PsdDamageParam {
  int32_t pad_r = 0;
  int32_t mad_r = 0;
  int32_t pdam_r = 0;
  int32_t mdam_r = 0;
  int32_t final_attack_dam_r = 0;
  int32_t pdd_r = 0;
  int32_t mdd_r = 0;
  int32_t acc_r = 0;
  int32_t cr = 0;
  int32_t ar = 0;
  int32_t bdam_r = 0;
  int32_t nbdam_r = 0;
  int32_t bpdam_r = 0;
  int32_t dip_r = 0;
  int32_t cd_min = 0;
  int32_t cd_max = 0;
  int32_t pad_x = 0;
  int32_t mad_x = 0;
  int32_t pdd_x = 0;
  int32_t mdd_x = 0;
  int32_t acc_x = 0;
  int32_t lv2pad = 0;
  int32_t lv2mad = 0;
  int32_t acc2dam = 0;
  int32_t pdd2dam = 0;
  int32_t mdd2dam = 0;
  int32_t lv2dam_x = 0;
  int32_t lv2pdam_x = 0;
  int32_t lv2mdam_x = 0;
  int32_t mhp2dam_x = 0;
  int32_t mmp2dam_x = 0;
  int32_t inc_max_dam = 0;
  int32_t emc_dam_r = 0;
  int32_t dam_absorb_shield_r = 0;
  // Read from PassiveSkillData itself, not the param
  int32_t tower_dam_r = 0;
  int32_t minion_death_prop = 0;
  int32_t abnormal_dam_r = 0;
  int32_t sudden_death_r = 0;
  std::array<int32_t, kMaxPsdDamageImpr> impr_values{};
  size_t impr_count = 0;

  // anIMPr: the global list, then the skill's, then the weapon type's
  [[nodiscard]] std::span<const int32_t> impr() const {
    return std::span(impr_values).first(impr_count);
  }
  // CalcDamage::PSD_DAMAGE_PARAM::SetFromPSD 0xD2A850
  void SetFromPsd(const stat::PassiveSkillData& psd);
  // CalcDamage::PSD_DAMAGE_PARAM::SetFromAPSD 0xD2AA00
  void SetFromApsd(const stat::PassiveSkillData& psd, int32_t skill_id);
  // CalcDamage::PSD_DAMAGE_PARAM::SetFromWPSD 0xD2AB70
  void SetFromWpsd(const stat::PassiveSkillData& psd, int32_t weapon_type);
};

// The attacker values the formula reads from CharacterData, BasicStat,
// SecondaryStat, TemporaryStats and CUserLocal::ApplyItemOption
struct CalcDamageUser {
  // CharacterData +30, the character's own level
  int32_t character_level = 1;
  int32_t job = 0;
  // GW_CharacterStat nMHP / nMMP (CharacterData +88 / +112)
  int32_t max_hp = 0;
  int32_t max_mp = 0;
  // BasicStat level, which carries the level bonus skills
  int32_t level = 1;
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
  // BasicStat trait levels
  int32_t charisma = 0;
  int32_t insight = 0;
  int32_t pad = 0;
  int32_t item_pad_r = 0;
  int32_t mad = 0;
  int32_t item_mad_r = 0;
  int32_t acc = 0;
  int32_t item_acc_r = 0;
  int32_t inc_max_damage = 0;
  int32_t inc_critical_damage_min = 0;
  int32_t inc_critical_damage_max = 0;
  // n of CTS PAD and ACC, the only temporary stats the port reads
  int32_t temporary_pad = 0;
  int32_t temporary_acc = 0;
  int32_t critical_prob = 0;
  int32_t critical_damage = 0;
  int32_t total_dam_r = 0;
  int32_t boss_dam_r = 0;
  std::span<const int32_t> item_ignore_target_def;
  PsdDamageParam psd;
  // HasUnsupportedTemporaryStat of the attacker's TemporaryStats
  bool unsupported_temporary_stat = false;
};

// The used skill at its level, skill id 0 for a basic attack
struct CalcDamageSkill {
  int32_t skill_id = 0;
  int32_t level = 0;
  // SKILLENTRY +20, the Skill.wz type
  int32_t skill_type = 0;
  int32_t damage = 0;
  int32_t fix_damage = 0;
  int32_t damage_to_boss = 0;
  int32_t mob_count = 0;
  // MDamageOver, kDefaultDamageOver when Skill.wz leaves it unset
  int32_t damage_over = 0;
};

// The MobStat and CMobTemplate values the formula reads
struct CalcDamageMob {
  int32_t template_id = 0;
  int32_t level = 1;
  int32_t pdr = 0;
  // MobStat +60, the percent apply_ignore_mob_def raises PDR by
  int32_t pdr_rate = 0;
  int32_t mdr = 0;
  // MobStat +136 plus +140
  int32_t eva = 0;
  // nMobMaxHP, the live mob's
  int32_t max_hp = 0;
  bool boss = false;
  // CMobTemplate +780
  bool party_bonus_mob = false;
  // CMobTemplate +676
  bool minion = false;
  // CMobTemplate +664, read by sub_A931D0
  bool tower = false;
  // CMobTemplate +512, which sends every line to its own branch
  int32_t fixed_damage = 0;
  // Any aDamagedElemAttr entry, which the element step sub_D03DE0 reads
  bool has_element_attribute = false;
  // Any MobStat temporary status, each of which has its own branch
  bool has_temporary_stat = false;
};

// One call: the weapon, the attack shape and the passive lookups already made
struct CalcDamageAttack {
  int32_t weapon_type = 0;
  int32_t action = 0;
  // nAttackType: melee 0, shoot 1, magic 0, body 3
  int32_t attack_type = 0;
  int32_t lines = 1;
  // nMobCount, the targets the attack names
  int32_t mob_count = 1;
  int32_t star_force_class = kMaxStarForceClass;
  // CItemInfo::GetBulletPAD 0x958100 of the fired bullet
  int32_t bullet_pad = 0;
  // y of 4200010 / 1210001 when sub_D0C610 applies the shield mastery
  int32_t shield_mastery_pad = 0;
  // get_weapon_mastery_for_wt 0xCDD970
  int32_t mastery = 0;
  // get_critical_skill_level 0xCDEFC0
  int32_t critical_rate = 0;
  int32_t critical_damage = 0;
  // 5110011 prop, which PDamageForPvM adds to the rate on a boss
  int32_t boss_critical_rate = 0;
  bool next_attack_critical = false;
  // Field type 96, whose soul argument the plain path does not port
  bool soul_dungeon = false;

  // GetStarForceDamageRate 0x880C70 is 1.0 at this class
  static constexpr int32_t kMaxStarForceClass = 5;
};

// The SKILLLEVELDATA MDamageOver default (LoadLevelDataByCommon 0xCA8D10)
inline constexpr int32_t kDefaultDamageOver = 50000000;

// One target's lines, the client's aDamage and abCritical
struct CalcDamageLines {
  std::array<int32_t, kMaxAttackHits> damage{};
  std::array<bool, kMaxAttackHits> critical{};
};

// Why an attack takes the provisional bound instead of the exact lines
enum class CalcDamageSupport : uint8_t {
  kExact,
  kJob,
  kWeapon,
  kTemporaryStat,
  kSkillBranch,
  kPassiveBranch,
  kMissingInput,
  kMob,
  kAttackType,
  kOutOfStep,
};
[[nodiscard]] std::string_view CalcDamageSupportName(CalcDamageSupport support);

// sub_D07290: the stat ACC PDamageForPvM passes GetTotalACC
[[nodiscard]] int32_t GetStatAcc(const CalcDamageUser& user);
// sub_D07310: the stat ACC MDamageForPvM passes GetTotalACC
[[nodiscard]] int32_t GetMagicStatAcc(const CalcDamageUser& user);
// CalcDamage::GetTotalACC 0xD0EEF0, CTS ACC the only temporary stat
[[nodiscard]] int32_t GetTotalAcc(const CalcDamageUser& user, int32_t stat_acc);
// sub_D0C610, CTS PAD the only temporary stat
[[nodiscard]] int32_t GetTotalPad(const CalcDamageUser& user,
                                  int32_t bullet_pad,
                                  int32_t shield_mastery_pad);
// apply_ignore_mob_def 0xD2EA50, physical, no mob status
[[nodiscard]] double GetMobDefenseRate(const CalcDamageUser& user,
                                       const CalcDamageMob& mob);
// CalcDamage::CalcDamageByWT 0xD05CD0 with no SetBaseDamage
[[nodiscard]] int32_t CalcDamageByWT(int32_t weapon_type,
                                     const CalcDamageUser& user,
                                     int32_t total_pad, int32_t skill_id);

// CalcDamage::PDamageForPvM 0xD2F180 on the path no branch takes
void PDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, CalcDamageLines& out);
// CalcDamage::MDamageForPvM 0xD34740, the skill fixdamage path only
void MDamageForPvM(const CalcDamageRandoms& randoms,
                   const CalcDamageUser& user, const CalcDamageSkill& skill,
                   const CalcDamageMob& mob, const CalcDamageAttack& attack,
                   CalcDamageLines& out);

// The client's CalcDamage +0 stream (CalcDamage::SetSeed 0xD080B0)
class CalcDamage {
 public:
  void SetSeed(uint32_t seed1, uint32_t seed2, uint32_t seed3);
  // The 11 draws one P/MDamageForPvM call makes
  void Draw(CalcDamageRandoms& randoms);
  void Skip(size_t targets);

  [[nodiscard]] const Rand32& rand() const { return rand_; }
  void set_rand(const Rand32& rand) { rand_ = rand; }
  // false until seeded, and after a CalcDamage call the server cannot replay
  [[nodiscard]] bool in_step() const { return in_step_; }
  void set_in_step(const bool in_step) { in_step_ = in_step; }

 private:
  Rand32 rand_;
  bool in_step_ = false;
};

// One learned skill as get_mastery_from_skill 0xCDD8E0 and
// get_critical_skill_level 0xCDEFC0 read it, level 0 when not learned
struct LearnedSkill {
  int32_t level = 0;
  int32_t mastery = 0;
  int32_t prop = 0;
  int32_t critical_damage_min = 0;
  int32_t damage = 0;
  int32_t y = 0;
};
// CSkillInfo::GetSkillLevel 0xCDA730 for the passives the formula looks up
class CalcDamageSkillSource {
 public:
  virtual ~CalcDamageSkillSource() = default;
  [[nodiscard]] virtual LearnedSkill GetSkill(int32_t skill_id) const = 0;
};

// get_weapon_mastery_for_wt 0xCDD970, Explorer jobs only
[[nodiscard]] int32_t GetWeaponMasteryForWT(const CalcDamageSkillSource& skills,
                                            int32_t job, int32_t weapon_type,
                                            int32_t attack_type,
                                            int32_t skill_id,
                                            bool dual_dagger);
// get_critical_skill_level 0xCDEFC0, Explorer jobs only
void GetCriticalSkillLevel(const CalcDamageSkillSource& skills, int32_t job,
                           int32_t weapon_type, int32_t attack_type,
                           bool dual_dagger, int32_t& rate, int32_t& damage);
// The y sub_D0C610 adds for 4200010 / 1210001, 0 when it does not apply
[[nodiscard]] int32_t GetShieldMasteryPad(const CalcDamageSkillSource& skills,
                                          int32_t job, bool shield_equipped,
                                          int32_t secondary_item_id);
// The 5110011 prop PDamageForPvM adds on a boss, clamped 0..100
[[nodiscard]] int32_t GetBossCriticalRate(const CalcDamageSkillSource& skills);

// The nAttackType each sender passes PDamageForPvM
[[nodiscard]] int32_t GetCalcDamageAttackType(AttackType type);
// The skills whose attack makes no CalcDamage call (sub_1494140)
[[nodiscard]] bool IsCalcDamageFreeSkill(int32_t skill_id);
// True when the sender calls MDamageForPvM instead of PDamageForPvM
[[nodiscard]] bool IsMDamageAttack(AttackType type, int32_t job,
                                   int32_t skill_id);
// What keeps one PDamageForPvM call from the exact replay
[[nodiscard]] CalcDamageSupport GetCalcDamageSupport(
    const CalcDamageSkillSource& skills, AttackType type,
    const CalcDamageUser& user, const CalcDamageSkill& skill,
    const CalcDamageMob& mob, const CalcDamageAttack& attack);

// GetCalcDamageSupport over a live character's skill records
class CharacterDataSkillSource final : public CalcDamageSkillSource {
 public:
  explicit CharacterDataSkillSource(const character::CharacterData& character)
      : character_(&character) {}
  [[nodiscard]] LearnedSkill GetSkill(int32_t skill_id) const override;

 private:
  const character::CharacterData* character_;
};
// The Skill.wz values of the used skill, nullptr for a basic attack
[[nodiscard]] CalcDamageSkill MakeCalcDamageSkill(const wz::SkillEntry* entry,
                                                  int32_t level);
// The Mob.wz values of a live mob
[[nodiscard]] CalcDamageMob MakeCalcDamageMob(const wz::MobTemplate& mob,
                                              int64_t max_hp,
                                              bool has_temporary_stat);
// True for any set temporary stat the plain path does not read
[[nodiscard]] bool HasUnsupportedTemporaryStat(
    const stat::TemporaryStats& temporary_stats);

// A per-skill CalcDamage path, replacing P/MDamageForPvM for its skill
using DamageBranchFunction = void (*)(const CalcDamageRandoms& randoms,
                                      const CalcDamageUser& user,
                                      const CalcDamageSkill& skill,
                                      const CalcDamageMob& mob,
                                      const CalcDamageAttack& attack,
                                      CalcDamageLines& out);
// Static init only, before FreezeDamageBranches
void RegisterDamageBranch(int32_t skill_id, DamageBranchFunction branch);
// Sorts the table. False on a duplicate or an id Skill.wz lacks
[[nodiscard]] bool FreezeDamageBranches();
// nullptr when the skill takes the generic path
[[nodiscard]] DamageBranchFunction FindDamageBranch(int32_t skill_id);

}  // namespace lonems::game::combat

#define LONEMS_DAMAGE_BRANCH_CONCAT_INNER(a, b) a##b
#define LONEMS_DAMAGE_BRANCH_CONCAT(a, b) LONEMS_DAMAGE_BRANCH_CONCAT_INNER(a, b)
#define LONEMS_DAMAGE_BRANCH_IMPL(skill_id, counter)                          \
  static void LONEMS_DAMAGE_BRANCH_CONCAT(LoneMSDamageBranch, counter)(       \
      const ::lonems::game::combat::CalcDamageRandoms& randoms,               \
      const ::lonems::game::combat::CalcDamageUser& user,                     \
      const ::lonems::game::combat::CalcDamageSkill& skill,                   \
      const ::lonems::game::combat::CalcDamageMob& mob,                       \
      const ::lonems::game::combat::CalcDamageAttack& attack,                 \
      ::lonems::game::combat::CalcDamageLines& out);                          \
  [[maybe_unused]] static const bool LONEMS_DAMAGE_BRANCH_CONCAT(             \
      kLoneMSDamageBranchRegistered, counter) = [] {                          \
    ::lonems::game::combat::RegisterDamageBranch(                             \
        ::lonems::game::skill::SkillIdValue(skill_id),                        \
        &LONEMS_DAMAGE_BRANCH_CONCAT(LoneMSDamageBranch, counter));           \
    return true;                                                              \
  }();                                                                        \
  static void LONEMS_DAMAGE_BRANCH_CONCAT(LoneMSDamageBranch, counter)(       \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageRandoms&       \
          randoms,                                                            \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageUser& user,    \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageSkill& skill,  \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageMob& mob,      \
      [[maybe_unused]] const ::lonems::game::combat::CalcDamageAttack&        \
          attack,                                                             \
      [[maybe_unused]] ::lonems::game::combat::CalcDamageLines& out)
#define LONEMS_DAMAGE_BRANCH(skill_id) \
  LONEMS_DAMAGE_BRANCH_IMPL(skill_id, __COUNTER__)

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_H_

#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"

namespace lonems::game::combat {

class CalcDamageSkillSource;
struct DamageBranchState;

// CRand32
class Rand32 {
 public:
  Rand32() = default;
  Rand32(uint32_t seed1, uint32_t seed2, uint32_t seed3);

  // CRand32::Seed 0x719160
  void Seed(uint32_t seed1, uint32_t seed2, uint32_t seed3);
  // CRand32::SetSeed 0xD06490 stores the seeds as given
  void SetSeed(uint32_t seed1, uint32_t seed2, uint32_t seed3);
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
// GetStarForceClassByParam 0x880C20, 5 when the field has no barrier
[[nodiscard]] int32_t GetStarForceClassByParam(int32_t total_chuc,
                                               int32_t barrier);
// _GetDamageCorrectionForLevelDiff 0xD035F0: rate of level minus mob level
[[nodiscard]] double GetLevelDifferenceRate(int32_t level_difference);
// calc_accr 0xD03490, the hit rate a 0-100 roll is checked against
[[nodiscard]] int32_t GetHitRate(int32_t acc, int32_t mob_eva, int32_t level,
                                 int32_t mob_level, int32_t psd_ar,
                                 int32_t temporary_ar);
// BasicStat::GetInsightAccBonus 0xD053C0
[[nodiscard]] int32_t GetInsightAccBonus(int32_t insight);
// BasicStat::GetIgnoreMobDefByCharisma 0xD052A0: ignore defense percent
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

// One CharacterData mMicroBuffEndTime entry
struct MicroBuffEndTime {
  int32_t skill_id = 0;
  int64_t end_time = 0;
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
  // BasicStat nMHP (+96) / nMMP, the max HP / MP with gear and passives
  int32_t basic_max_hp = 0;
  int32_t basic_max_mp = 0;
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
  // CSkillInfo::GetSkillLevel for every skill the formula looks up
  const CalcDamageSkillSource* skills = nullptr;
  // The attacker's CTS, nullptr when it has none
  const stat::TemporaryStats* temporary_stats = nullptr;
  int32_t temporary_mad = 0;
  // CSkillInfo::GetMultilateralBuff 0xCE1670 kDamage, Xenon only
  int32_t multilateral_damage_r = 0;
  // ZeroInfo bIsBeta (CharacterData +2963)
  bool zero_beta = false;
  int32_t party_id = 0;
  // CUserLocal nReincarnation, which GetReincarnationDamage reads
  int32_t reincarnation = 0;
  // SecondaryStat::IsMechanicVehicle, which skips the bow melee penalty
  bool mechanic_vehicle = false;
  // GetTotalAccuracyForStatToDamage 0xD0EFE0, GetBasicPDD and GetBasicMDD
  int32_t stat_to_damage_acc = 0;
  int32_t basic_pdd = 0;
  int32_t basic_mdd = 0;
  // False until the caller fills the three values above
  bool stat_to_damage_known = false;
  // SecondaryStat::GetACC 0xD0EEF0 with CalcBasePacc and the PSD ACCr / ACCx
  int32_t total_acc = 0;
  // SecondaryStat::GetPAD 0xD0C610 / GetMAD 0xD0D120 with the PSD values
  int32_t total_pad = 0;
  int32_t total_mad = 0;
  int32_t character_id = 0;
  // SecondaryStat::GetPDD with the PSD PDDr / PDDx
  int32_t total_pdd = 0;
  std::span<const MicroBuffEndTime> micro_buff_end_times;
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
  // The used level's SKILLLEVELDATA, invalid for a basic attack
  wz::SkillLevelData data;
  // SKILLENTRY +36, the aDamagedElemAttr index (0 physical)
  int32_t element = 0;
  // False when the caller could not read the skill's elemAttr
  bool element_known = false;
};

// One MobStat temporary status, n and r as MobStat::DecodeTemporary reads them
struct CalcDamageMobStatus {
  mob::MobStatFlag stat = mob::MobStatFlag::kPAD;
  int32_t value = 0;
  int32_t reason = 0;
  // AddDamParty +12 / +20 (MobStat +604 / +612), DeadlyCharge +728 / +732
  int32_t party_id = 0;
  int32_t owner_character_id = 0;
  // The value party members get: Fatality +656, Incizing +816
  int32_t party_value = 0;
  // Fatality +652, the cap a Fatality line may reach
  int32_t damage_over = 0;
};

// MobStat +764 .. +788, what ScaleOwnedElementModifier 0xD024B0 reads
struct CalcDamageOwnedElement {
  int32_t value = 0;
  int32_t owner_character_id = 0;
  int32_t party_id = 0;
  int32_t party_rate = 0;
  int32_t mode = 0;
};

// The MobStat and CMobTemplate values the formula reads
struct CalcDamageMob {
  int32_t template_id = 0;
  // dwMobID, the object id (CMob +0x248) the senders pass, never the template
  int32_t mob_id = 0;
  int32_t level = 1;
  int32_t pdr = 0;
  // MobStat +60, the PDR status n apply_ignore_mob_def raises PDR by
  int32_t pdr_rate = 0;
  int32_t mdr = 0;
  // MobStat +136 plus +140
  int32_t eva = 0;
  // nMobMaxHP, the live mob's
  int32_t max_hp = 0;
  // CMob::IsBossMob 0x4DB9C0, the boss argument the senders pass
  bool boss = false;
  // CMobTemplate +272, which only Fury of Mars reads itself
  bool template_boss = false;
  // MobStat +692 nTotalDotCount, the last Burned count the server sent
  int32_t total_dot_count = 0;
  // CMobTemplate +780
  bool party_bonus_mob = false;
  // CMobTemplate +676
  bool minion = false;
  // CMobTemplate +664, read by CMobTemplate::_ZtlSecureGet_bTower 0xA931D0
  bool tower = false;
  // CMobTemplate +512, Mob.wz basicDamage (not fixedDamage)
  int32_t fixed_damage = 0;
  // Any aDamagedElemAttr entry for get_damage_adjusted_by_elemAttr 0xD03DE0
  bool has_element_attribute = false;
  // Any MobStat temporary status, each of which has its own branch
  bool has_temporary_stat = false;
  // MobStat +100, the MDR status n apply_ignore_mob_def raises MDR by
  int32_t mdr_rate = 0;
  // MobStat +4 aDamagedElemAttr: 0 normal, 1 immune, 2 resist, 3 weak
  std::array<int32_t, 9> damaged_elem_attr{};
  // CMob +2468, the HP percent of the last MobHPIndicator (p49)
  int32_t hp_percent = 100;
  // BasicStat +204 set item mob damage keyed by CMobTemplate +184
  int32_t set_item_damage_r = 0;
  // AddBuffStat PDR / MDR (MobStat +1100 / +1104)
  int32_t add_buff_pdr = 0;
  int32_t add_buff_mdr = 0;
  // MobStat +696 Mob.wz PImmune: CalcDamage::CalcPImmune 0xD03CB0 needs no roll
  bool unknown_immune_696 = false;
  CalcDamageOwnedElement owned_element;
  // MobStat +908 percent taken off the damage while +912 is set
  int32_t damage_reduce_r = 0;
  bool damage_reduce = false;
  // CMobTemplate::ApplyDamageModification 0x580BC0 finds a rule for the job
  bool job_fixed_damage = false;
  int32_t job_fixed_damage_value = 0;
  std::span<const CalcDamageMobStatus> statuses;

  [[nodiscard]] const CalcDamageMobStatus* FindStatus(
      const mob::MobStatFlag stat) const {
    for (const CalcDamageMobStatus& status : statuses) {
      if (status.stat == stat) {
        return &status;
      }
    }
    return nullptr;
  }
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
  // SecondaryStat::GetPAD 0xD0C610: shield mastery y of 4200010 / 1210001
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
  // nAttackCount, the lines before the shadow partner copies
  int32_t attack_count = 0;
  bool shadow_partner = false;
  // tKeyDown, the milliseconds a keydown skill was held
  int32_t key_down = 0;
  bool add_attack = false;
  bool alone = false;
  bool invincible = false;
  // nAttackDistance, -1 when the attack has none
  int32_t attack_distance = -1;
  // pCalcDamageInfo +16, the skill the clone repeats
  int32_t clone_skill_id = 0;
  // GetAr01AreaPAD 0x4BBD80: 0 with no Healing Robot 35120002 area (LP 846)
  int32_t ar01_pad = 0;
  int32_t dragon_fury = 0;
  // nAdvancedChargeDamage, which PDamageForPvM never reads
  int32_t advanced_charge_damage = 0;
  // tAttackTime
  int64_t attack_time = 0;
  // CalcDamage +256 / +257, kept across calls, owned by the caller per user
  DamageBranchState* branch_state = nullptr;

  // GetStarForceDamageRate 0x880C70 is 1.0 at this class
  static constexpr int32_t kMaxStarForceClass = 5;
};

// The SKILLLEVELDATA MDamageOver default (LoadLevelDataByCommon 0xCA8D10)
inline constexpr int32_t kDefaultDamageOver = 50000000;

// One target's lines, the client's aDamage and abCritical
struct CalcDamageLines {
  std::array<int32_t, kMaxAttackHits> damage{};
  std::array<bool, kMaxAttackHits> critical{};
  // The bNextAttackCritical out pointer
  bool next_attack_critical = false;
};

// Why an attack takes the provisional bound instead of the exact lines
enum class CalcDamageSupport : uint8_t {
  kExact,
  kTemporaryStat,
  kSkillBranch,
  kMissingInput,
  kMob,
  // A distance skill whose packet lacks the user position
  kAttackDistance,
  // A worn item with an elemBoost block, whose element lookup is not traced
  kItemAddition,
  // The target's calc damage index is not the mob's: a status changed since
  kMobStatOutOfStep,
  // A summon whose CSummoned attack path the port does not reproduce
  kSummonedAttack,
  // Mana Burn's line on a mob whose MP the attacker's CMob holds is not known
  kManaBurnMobMp,
  // The hit count is none the sender gives for the server's state
  kLineCount,
};
[[nodiscard]] std::string_view CalcDamageSupportName(CalcDamageSupport support);

// apply_ignore_mob_def 0xD2EA50: the defense percent left after every ignore
[[nodiscard]] double ApplyIgnoreMobDef(
    bool physical, const CalcDamageUser& user, const CalcDamageSkill& skill,
    const CalcDamageMob& mob, double charisma_ignore,
    int32_t ignore_defense_a10, int32_t magic_ignore_defense,
    int32_t ignore_defense_a12);
// CalcDamage::CalcDamageByWT 0xD05CD0 without the PvP log and SetBaseDamage
[[nodiscard]] int32_t CalcDamageByWT(int32_t weapon_type,
                                     const CalcDamageUser& user,
                                     int32_t total_pad, int32_t total_mad,
                                     int32_t skill_id);
// The stats CalcDamage::GetMainStatValueByWT 0xD05B80 adds up
struct MainStats {
  bool str = false;
  bool dex = false;
  bool int_ = false;
  bool luk = false;
};
[[nodiscard]] MainStats GetMainStatsByWT(int32_t weapon_type,
                                         const stat::BasicStat& stat);
// CalcDamage::CalcDamageByHP 0xD06420 without the PvP log and SetBaseDamage
[[nodiscard]] int32_t CalcDamageByHP(int32_t life_tidal_extra,
                                     const CalcDamageUser& user,
                                     int32_t total_pad);
// calc_hybrid_base_damage 0xD03250 without the PvP branch
[[nodiscard]] int32_t CalcHybridBaseDamage(int32_t first, int32_t second,
                                           int32_t third, int32_t fourth,
                                           int32_t attack, double k);
// get_damage_adjusted_by_elemAttr_byAttr 0xD03D10: one aDamagedElemAttr value
[[nodiscard]] double GetElementDamage(double damage, int32_t attribute,
                                      double element_rate, double element_add,
                                      int32_t cap, double element_scale,
                                      double element_reset);
// BasicStat::GetElemResetByInsight 0xD05480
[[nodiscard]] double GetElemResetByInsight(int32_t insight);

// CalcDamage::ScaleOwnedElementModifier 0xD024B0
[[nodiscard]] double ScaleOwnedElementModifier(
    int32_t character_id, int32_t party_id,
    const CalcDamageOwnedElement& element);
// The two skills whose nX is _GetDamageParam_ForConsumeItemSkill 0xD05A40
[[nodiscard]] bool IsSkillCastItemSkill(int32_t skill_id);
// _GetDamageParam_ForConsumeItemSkill 0xD05A40
[[nodiscard]] int32_t GetDamageParamForConsumeItemSkill(int32_t level,
                                                        int32_t job);
// get_boss_damR 0xD0AF10: boss damage percent without a party bonus
[[nodiscard]] int32_t GetBossDamageRate(const CalcDamageUser& user);

// CalcDamage::PDamageForPvM 0xD2F180 with an empty MDamageInput
void PDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, CalcDamageLines& out);
using stat::AdditionalSkill;
using stat::kAdditionalTableSize;

// CharacterData +3367 .. +3455, the Additional block MDamageForPvM reads
struct CalcDamageAdditional {
  std::span<const AdditionalSkill> skills;
  // aMobCategoryDamage, indexed by CMobTemplate +4384
  std::array<int32_t, kAdditionalTableSize> mob_category_damage{};
  // aElemBoost, indexed by SKILLENTRY +36
  std::array<int32_t, kAdditionalTableSize> elem_boost{};
  int32_t critical_rate = 0;
  int32_t critical_min = 0;
  int32_t boss_rate = 0;
  int32_t boss_damage = 0;
};

// The MobStat and CMobTemplate members MDamageForPvM reads past CalcDamageMob
struct MDamageMob {
  // CMobTemplate +804 (Mob.wz mobJobCategory), the soul dungeon job category
  int32_t mob_job_category = -1;
  // CMobTemplate +4384 (Mob.wz category)
  int32_t category = 0;
  // CMobTemplate +640 (Mob.wz hpTagColor): nonzero zeroes 112110005's lines
  int32_t hp_tag_color = 0;
  // CMobTemplate::IsHaveMobZone 0xAF9210 / CMobZoneMan::IsHaveMobZoneInfo
  bool has_mob_zone = false;
  // CMobZoneMan::GetMobZoneInInfo / GetMobZoneOutInfo of the mob zone
  int32_t mob_zone_in_rate = 0;
  int32_t mob_zone_out_rate = 0;
  // MobStat +168, the ice count of the Speed status
  int32_t freeze_count = 0;
  // MobStat +948 nEmber, which 12121002's x bonus tests for nonzero
  bool ember = false;
  // MobStat +1052, the DarkLightning owner, read even while n is 0
  int32_t dark_lightning_owner_character_id = 0;
};

// MDamageInput::guided_bullet_before when the mark is the live one
inline constexpr int32_t kGuidedBulletAsLive = -1;

// What MDamageForPvM reads that the shared inputs do not carry
struct MDamageInput {
  // nWeaponItemID, for CItemInfo::GetEquipElemIncRate 0x985E60
  int32_t weapon_item_id = 0;
  // A Phantom skill CharacterData::GetStealSkillBySkill 0x6E8230 finds
  bool stolen_skill = false;
  // PassiveSkillData::GetTargetPlus 0x6C0270 of the used skill
  int32_t target_plus = 0;
  // The mob zone index the attack hit, 0 for none
  int32_t mob_zone = 0;
  // CTS MobZoneState's set (SecondaryStat +0x2604) holds the mob's object id
  bool in_mob_zone_state = false;
  // The GuidedBullet two-state stat and the mob it marks
  bool guided_bullet = false;
  int32_t guided_bullet_mob_id = 0;
  // A replay input: the object id the mark is tried on instead, 0 for none
  int32_t guided_bullet_before = kGuidedBulletAsLive;
  // The u8 flags the sender passes: 1 Larkness lines, 2 the mix rate
  int32_t larkness_flags = 0;
  CalcDamageAdditional additional;
  MDamageMob mob;
};

// CalcDamage::MDamageForPvM 0xD34740
void MDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, const MDamageInput& magic,
                   CalcDamageLines& out);
// MDamageForPvM with an empty MDamageInput
void MDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, CalcDamageLines& out);
// CalcDamage::PDamageForPvM 0xD2F180 with the inputs it shares with magic
void PDamageForPvM(const CalcDamageRandoms& randoms, const CalcDamageUser& user,
                   const CalcDamageSkill& skill, const CalcDamageMob& mob,
                   const CalcDamageAttack& attack, const MDamageInput& extra,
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

// CSkillInfo::GetSkillLevel 0xCDA730: the level (bonus included) and entry
struct LearnedSkill {
  int32_t level = 0;
  const wz::SkillEntry* entry = nullptr;

  [[nodiscard]] bool learned() const { return level > 0 && entry != nullptr; }
  // SKILLENTRY::GetLevelData 0xCBE7A0 reads level 1 past the data it holds
  [[nodiscard]] wz::SkillLevelData data() const {
    if (!learned()) {
      return {};
    }
    const wz::SkillLevelData level_data = entry->GetLevelData(level);
    return level_data.valid() ? level_data : entry->GetLevelData(1);
  }
};
// CSkillInfo::GetSkillLevel 0xCDA730 for the passives the formula looks up
class CalcDamageSkillSource {
 public:
  CalcDamageSkillSource() = default;
  CalcDamageSkillSource(const CalcDamageSkillSource&) = default;
  CalcDamageSkillSource(CalcDamageSkillSource&&) = default;
  CalcDamageSkillSource& operator=(const CalcDamageSkillSource&) = default;
  CalcDamageSkillSource& operator=(CalcDamageSkillSource&&) = default;
  virtual ~CalcDamageSkillSource() = default;
  [[nodiscard]] virtual LearnedSkill GetSkill(int32_t skill_id) const = 0;
};

// The x values get_weapon_mastery_for_wt 0xCDD970 writes to its out params
struct WeaponMasteryBonus {
  // a6, which SecondaryStat::SetFrom 0xD1F470 adds to ACC
  int32_t acc = 0;
  // a7, which SecondaryStat::SetFrom 0xD1F470 adds to PAD
  int32_t pad = 0;
};

// get_weapon_mastery_for_wt 0xCDD970
[[nodiscard]] int32_t GetWeaponMasteryForWT(
    const CalcDamageSkillSource& skills, int32_t job, int32_t weapon_type,
    int32_t attack_type, int32_t skill_id, bool dual_dagger,
    WeaponMasteryBonus* bonus = nullptr);
// CharacterData::IsEquipedDualDagger 0xC7E5F0: a dagger and a katara
[[nodiscard]] bool IsEquipedDualDagger(
    const character::CharacterData& character);
// get_critical_skill_level 0xCDEFC0 outside PvP
void GetCriticalSkillLevel(const CalcDamageSkillSource& skills, int32_t job,
                           int32_t weapon_type, int32_t attack_type,
                           int32_t skill_id, bool dual_dagger, int32_t& rate,
                           int32_t& damage);
// is_stealable_skill 0x6A0C90
[[nodiscard]] bool IsStealableSkill(int32_t skill_id);
// is_forceatom_attack_skill
[[nodiscard]] bool IsForceAtomAttackSkill(int32_t skill_id);
// is_userclone 0xD02AF0
[[nodiscard]] bool IsUserCloneSkill(int32_t skill_id);
// is_inflation_skill 0xC6EC00
[[nodiscard]] bool IsInflationSkill(int32_t skill_id);
// SecondaryStat::GetPAD 0xD0C610 y for 4200010 / 1210001, else 0
[[nodiscard]] int32_t GetShieldMasteryPad(const CalcDamageSkillSource& skills,
                                          int32_t job, bool shield_equipped,
                                          int32_t secondary_item_id);
// The 5110011 prop PDamageForPvM adds on a boss, clamped 0..100
[[nodiscard]] int32_t GetBossCriticalRate(const CalcDamageSkillSource& skills);

// The nAttackType each sender passes PDamageForPvM
[[nodiscard]] int32_t GetCalcDamageAttackType(AttackType type);
// CUserLocal::GetVoyageSkillDamage 0x1494140: attacks with no CalcDamage call
[[nodiscard]] bool IsCalcDamageFreeSkill(int32_t skill_id);

struct VoyageSkillDamageInput {
  int32_t skill_id = 0;
  int32_t field_type = 0;
  int32_t vessel_pad = 0;
  // CVoyageField +6456, a percentage of the vessel PAD
  int32_t power_up = 0;
  // SKILLLEVELDATA +360 at the vessel level in type 56, else at level 10
  int32_t skill_damage = 0;
  uint8_t character_level = 0;
};

// Fire Cannon's five CRand32::Random % 5 rolls off the global rand
inline constexpr size_t kMaxVoyageSkillDamages = 5;

struct VoyageSkillDamage {
  std::array<int32_t, kMaxVoyageSkillDamages> values{};
  size_t count = 0;

  [[nodiscard]] std::span<const int32_t> value_list() const {
    return std::span(values).first(count);
  }
};

// CUserLocal::GetVoyageSkillDamage 0x1494140
[[nodiscard]] VoyageSkillDamage GetVoyageSkillDamage(
    const VoyageSkillDamageInput& input, bool boss);
// True when the sender calls MDamageForPvM instead of PDamageForPvM
[[nodiscard]] bool IsMDamageAttack(AttackType type, int32_t job,
                                   int32_t skill_id);
// What keeps one P/MDamageForPvM call from computing the client's lines
[[nodiscard]] CalcDamageSupport GetCalcDamageSupport(
    const CalcDamageSkillSource& skills, AttackType type,
    const CalcDamageUser& user, const CalcDamageSkill& skill,
    const CalcDamageMob& mob, const CalcDamageAttack& attack);
// The inputs any CalcDamage call reads that the server may not hold
[[nodiscard]] CalcDamageSupport GetCalcDamageInputSupport(
    const CalcDamageUser& user, const CalcDamageSkill& skill,
    const CalcDamageMob& mob);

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
// CMobTemplate +4384 as CMobTemplate::RegisterMob 0xB07AA1 sets it
[[nodiscard]] int32_t GetMobCategory(const wz::MobTemplate& mob);
// The Additional block of the attacker's worn items
[[nodiscard]] CalcDamageAdditional MakeCalcDamageAdditional(
    const stat::AdditionalItemEffect& additional);
// True for any set temporary stat the plain path does not read
[[nodiscard]] bool HasUnsupportedTemporaryStat(
    const stat::TemporaryStats& temporary_stats);

// What CUIStat::Draw 0x12D2820 passes CalcDamage::GetMaxDamage
struct MaxDamageArgs {
  // CUserLocal +0x7C0 / +0x7C4, set by CAvatar::NotifyAvatarModified 0x577244
  int32_t weapon_item_id = 0;
  int32_t sub_weapon_item_id = 0;
  // PassiveSkillData nDIPr + nPDamr + nMDamr
  int32_t psd_damage_r = 0;
  // CUserLocal::ApplyItemOption 0x14DC9A0 nTotalDAMr
  int32_t item_damage_r = 0;
  int32_t field_id = 0;
  int32_t field_type = 0;
  // CWvsContext nDragonFury, the value the client applied
  int32_t dragon_fury = 0;
};
// The stat window's damage line
struct DamageRange {
  int32_t min = 0;
  int32_t max = 0;
};
[[nodiscard]] MaxDamageArgs MakeMaxDamageArgs(
    const character::CharacterData& character,
    const stat::PassiveSkillData& psd, const stat::SecondaryStat& secondary,
    int32_t field_id, int32_t field_type, int32_t dragon_fury);
// get_critical_prob 0xD2DCF0 as CUIStatDetail::GetCriticalProp passes it
[[nodiscard]] int32_t GetCriticalProb(
    const character::CharacterData& character,
    const stat::SecondaryStat& secondary, const stat::PassiveSkillData& psd,
    const stat::TemporaryStats& temporary,
    const stat::AdditionalItemEffect& additional);
// CalcDamage::GetMaxDamage 0xD2CA30 outside PvP
[[nodiscard]] DamageRange GetMaxDamage(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::SecondaryStat& secondary, const stat::PassiveSkillData& psd,
    const stat::TemporaryStats& temporary, const MaxDamageArgs& args);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_H_

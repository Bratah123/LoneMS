#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_MOB_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_MOB_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/combat/calc_damage/calc_damage.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::stat {
class TemporaryStats;
class SecondaryStat;
struct BasicStat;
struct PassiveSkillData;
}  // namespace lonems::game::stat

namespace lonems::wz {
class MobTemplate;
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::combat {

// CUserLocal::SetDamaged 0x150A9F0 draws value[0..7] from CalcDamage +0x40
inline constexpr size_t kMobHitRandomCount = 8;
using MobHitRandoms = std::array<uint32_t, kMobHitRandomCount>;

// CalcDamage +0x40 and +0x104, which CalcDamage::SetSeed 0xD080B0 seeds as +0
class MobHitRand {
 public:
  void SetSeed(uint32_t seed1, uint32_t seed2, uint32_t seed3);
  // value[0..7] of one SetDamaged call
  void Draw(MobHitRandoms& randoms);
  // Returns the randoms skipped to value[0] == sent, nullopt keeps the stream
  [[nodiscard]] std::optional<size_t> DrawMatching(uint32_t sent,
                                                   size_t max_steps,
                                                   MobHitRandoms& randoms);
  // The +0x104 random P/MDamageForMvP draw once the hit did not miss
  [[nodiscard]] uint32_t PeekMobDamage() const;
  void SkipMobDamage();

  [[nodiscard]] const Rand32& hit_rand() const { return hit_; }
  [[nodiscard]] const Rand32& mob_damage_rand() const { return mob_damage_; }
  void set_hit_rand(const Rand32& rand) { hit_ = rand; }
  void set_mob_damage_rand(const Rand32& rand) { mob_damage_ = rand; }
  // false until seeded, and after a hit the server could not replay
  [[nodiscard]] bool in_step() const { return in_step_; }
  void set_in_step(const bool in_step) { in_step_ = in_step; }

 private:
  Rand32 hit_;
  Rand32 mob_damage_;
  bool in_step_ = false;
};

// The CTS values a mob hit reads: n unless the name ends in reason or x<i>
struct MobHitBuffs {
  int32_t max_level_buff = 0;
  int32_t max_level_buff_reason = 0;
  int32_t blessing_armor = 0;
  int32_t holy_magic_shell = 0;
  int32_t lapidification = 0;
  int32_t vamp_death = 0;
  int32_t item_evade = 0;
  int32_t invincible = 0;
  int32_t howling_defence = 0;
  int32_t meso_guard = 0;
  int32_t larkness_reason = 0;
  // GetDeathMarkIncrease / GetPainMarkIncrease of the mark's reason and n
  int32_t death_mark = 0;
  int32_t death_mark_increase = 0;
  int32_t pain_mark = 0;
  int32_t pain_mark_increase = 0;
  int32_t cross_over_chain_x0 = 0;
  int32_t spirit_link = 0;
  // CTS 385 n, the index into mob skill 800's addDam list
  int32_t add_dam_stack = 0;
  // Mob skill 800 level 1 addDam[add_dam_stack], the percent DamageForMvP adds
  int32_t add_dam_rate = 0;
  // CTS 385 n past the addDam list, which the client reads out of bounds
  bool add_dam_out_of_range = false;
  // The two-state RideVehicle id (SecondaryStat +0x391C object +12)
  int32_t riding_vehicle_id = 0;
  // BlessOfDarkness n, ElementalCharge z (extra 3) and Barrier n
  int32_t bless_of_darkness = 0;
  int32_t elemental_charge_hit_cut = 0;
  int32_t barrier = 0;
};

// The MobStat members P/MDamageForMvP read (KMST MobStat names)
struct MobHitMob {
  int32_t level = 0;
  int32_t pad = 0;
  // n and r of the mob's PAD / MAD / ACC temporary stats
  int32_t pad_n = 0;
  int32_t pad_reason = 0;
  int32_t mad = 0;
  int32_t mad_n = 0;
  int32_t mad_reason = 0;
  int32_t acc = 0;
  int32_t acc_n = 0;
  int32_t power_up_n = 0;
  int32_t magic_up_n = 0;
  // MobStat +0x430, with no writer found yet
  int32_t unknown_1072 = 0;
  // MobStat +0x444 / +0x448: AddBuffStat extra 0 / 1, added to PAD / MAD
  int32_t add_buff_pad = 0;
  int32_t add_buff_mad = 0;
  // ForcedMobStat +16 / +20 replace the attack's PAD / MAD when set
  bool forced = false;
  int32_t forced_pad = 0;
  int32_t forced_mad = 0;
};

// The MobAttackInfo members a hit reads, absent for a touch (attack -1)
struct MobHitAttack {
  bool has_attack_info = false;
  int32_t fixed_body_attack_damage_r = 0;
  // +24 / +28: the template's PADamage / MADamage * attackRatio / 100
  int32_t pad = 0;
  int32_t mad = 0;
  // +268 ignoreEvasion and +324 attackSuccessProp
  int32_t ignore_evasion = 0;
  int32_t attack_success_prop = 0;
  // +32 magic: SetDamaged calls MDamageForMvP for it, else PDamageForMvP
  bool magic = false;
  // +160 deadlyAttack, +216 mpBurn and +320 notMissAttack, which SetDamaged
  // reads after the MvP call
  bool deadly_attack = false;
  int32_t mp_burn = 0;
  bool not_miss_attack = false;
  // +256 fixDamR, +260 fixDamRType and +264 fixDamage
  int32_t fix_dam_r = 0;
  int32_t fix_dam_r_type = 0;
  int32_t fix_damage = 0;
  // +296 damageSharingTime: ProcessAttack hits only users LP 794 put inside
  int32_t damage_sharing_time = 0;
};

// What P/MDamageForMvP read from the user once the stat getters ran
struct MobHitUser {
  const CalcDamageSkillSource* skills = nullptr;
  int32_t job = 0;
  int32_t level = 0;
  int64_t money = 0;
  // SecondaryStat::GetEVA 0xD0F180 on CalcBasePEVA / CalcBaseMEVA
  int32_t eva_physical = 0;
  int32_t eva_magic = 0;
  // BasicStat +0x60, which FixDamRForMvP takes fixDamR percent of
  int32_t max_hp = 0;
  // SecondaryStat::GetPDD and GetBasicMDD for a physical hit
  int32_t pdd = 0;
  // GetPDD with the reincarnation 0 that FixDamRForMvP 0xD10A00 passes
  int32_t fix_dam_r_pdd = 0;
  int32_t basic_mdd = 0;
  // SecondaryStat::GetMDD and GetBasicPDD for a magic hit
  int32_t mdd = 0;
  int32_t basic_pdd = 0;
  // PassiveSkillData nER, nPDr, nMDr, nMDD2PDx and nPDD2MDx
  int32_t psd_er = 0;
  int32_t psd_pd_r = 0;
  int32_t psd_md_r = 0;
  int32_t psd_mdd2pdx = 0;
  int32_t psd_pdd2mdx = 0;
  // CSkillInfo::GetMultilateralBuff 0xCE1670 type 2 (Xenon only)
  int32_t multilateral_evasion = 0;
  bool shield = false;
  // The equip at body part 10 (CharacterData +723)
  int32_t shield_slot_item_id = 0;
  // BasicStat +180, and CharacterData +402 nPvPModeType
  int32_t battle_pvp = 0;
  int32_t pvp_mode_type = 0;
  // CUserLocal::GetStarForceClass. Class 0 triples the damage, 5 keeps it
  int32_t star_force_class = CalcDamageAttack::kMaxStarForceClass;
  MobHitBuffs buffs;
};

// calc_evar 0xD034E0
[[nodiscard]] int32_t CalcEvar(int32_t eva, int32_t mob_acc, int32_t level,
                               int32_t mob_level, int32_t er);
// CalcDamage::CalcEvaByIgnoreEvasion 0xD036E0
[[nodiscard]] int32_t CalcEvaByIgnoreEvasion(int32_t evar,
                                             int32_t ignore_evasion);
// adjust_base_depense 0xD032E0
[[nodiscard]] double AdjustBaseDepense(double damage, int32_t defense,
                                       int32_t mob_level, int32_t level,
                                       int32_t damage_r, int32_t reduce,
                                       int32_t ignore, int32_t battle_pvp,
                                       bool pvp_mode);
// CalcDamage::GetMobBaseDamageRange 0xD05990
[[nodiscard]] double GetMobBaseDamageRange(int32_t damage, uint32_t random);
// get_modifed_level 0xD059C0
[[nodiscard]] int32_t GetModifedLevel(int32_t level, const MobHitBuffs& buffs);
// CalcDamage::GetDeathMarkIncrease 0xD06780: mob skill 175 x or y
[[nodiscard]] int32_t GetDeathMarkIncrease(int32_t reason, int32_t n);
// CalcDamage::GetPainMarkIncrease 0xD06800: n times mob skill 179 x
[[nodiscard]] int32_t GetPainMarkIncrease(int32_t reason, int32_t n);
// CalcDamage::GetMesoGuardReduce 0xD06580
[[nodiscard]] int32_t GetMesoGuardReduce(const CalcDamageSkillSource& skills,
                                         int64_t money, double damage);
// The mesos a reduce costs at GetMesoGuardReduce's price, which no packet sends
[[nodiscard]] int64_t GetMesoGuardCost(const CalcDamageSkillSource& skills,
                                       int32_t reduce);

// CalcDamage::CheckPDamageMiss 0xD11130 / CheckMDamageMiss 0xD112A0
[[nodiscard]] bool CheckDamageMiss(bool magic, uint32_t random,
                                   const MobHitUser& user, const MobHitMob& mob,
                                   int32_t er, int32_t ignore_evasion);

// The mob's damage once the hit landed, before SetDamaged's reductions
struct MobDamage {
  bool attack_success_failed = false;
  bool missed = false;
  // Whether the +0x104 random was drawn (a hit that did not miss)
  bool mob_random_drawn = false;
  int32_t damage = 0;
  // GetMesoGuardReduce while MesoGuard is set, else 0
  int32_t meso_guard_reduce = 0;
  // CTS 385 n outside mob skill 800's addDam list
  bool unsupported = false;
};

// CalcDamage::PDamageForMvP 0xD11550 / MDamageForMvP 0xD11E40
[[nodiscard]] MobDamage DamageForMvP(bool magic, uint32_t random0,
                                     Rand32& mob_damage_rand,
                                     const MobHitUser& user,
                                     const MobHitMob& mob,
                                     const MobHitAttack& attack);
// DamageForMvP past its attackSuccessProp and miss rolls on random0
[[nodiscard]] MobDamage LandedDamageForMvP(bool magic, Rand32& mob_damage_rand,
                                           const MobHitUser& user,
                                           const MobHitMob& mob,
                                           const MobHitAttack& attack);

// CalcDamage::FixDamRForMvP 0xD10A00 switch on MobAttackInfo +260 fixDamRType
enum class FixDamRType : int32_t {
  kMaxHpRate = 0,
  kMaxHpRateDefended = 1,
  kFixDamage = 2,
  kFixDamageDefendedPlusPad = 3,
};

// CMob::ProcessAttack sends these to CUserLocal::SetTrueDamaged 0x150E1A0
[[nodiscard]] bool IsFixDamRAttack(const MobHitAttack& attack);

[[nodiscard]] int32_t FixedBodyAttackDamage(const MobHitUser& user,
                                            const MobHitAttack& attack);

// CalcDamage::FixDamRForMvP 0xD10A00
[[nodiscard]] int32_t FixDamRForMvP(const MobHitUser& user,
                                    const MobHitMob& mob,
                                    const MobHitAttack& attack);

// What SetTrueDamaged reads around FixDamRForMvP
struct FixDamRHit {
  // CField +856 and the hitting mob's template id
  int32_t field_type = 0;
  int32_t template_id = 0;
  // Smokescreen y of a 4221006 area over the user, 0 for none
  int32_t smokescreen_y = 0;
  // CMobTemplate +844 userControll in field type 75 doubles a Zero's hit
  bool zero_double = false;
  // ProcessAttack 0xAEA430 a7, DamageSharingInfo +28 once +24 is set
  int32_t damage_share_count = 0;
};

// SetTrueDamaged's damage once its attackSuccessProp roll passed
[[nodiscard]] int32_t GetFixDamRHitDamage(const MobHitUser& user,
                                          const MobHitMob& mob,
                                          const MobHitAttack& attack,
                                          const FixDamRHit& hit);

// The CTS values a mob hit reads, from the user's temporary stats
[[nodiscard]] MobHitBuffs MakeMobHitBuffs(
    const stat::TemporaryStats& temporary);

// CMobTemplate::GetAttackData 0xAFA460 for one attack. attack_index -1 (a
// touch) or one the template lacks gives has_attack_info false
[[nodiscard]] MobHitAttack MakeMobHitAttack(const wz::MobTemplate& mob,
                                            int32_t attack_index);

// The arguments SetDamaged 0x150A9F0 passes P/MDamageForMvP, from the user's
// live stats. reincarnation is the CWvsContext +28760 rate GetPDD adds
[[nodiscard]] MobHitUser MakeMobHitUser(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::SecondaryStat& secondary, const stat::PassiveSkillData& psd,
    const stat::TemporaryStats& temporary, const CalcDamageSkillSource& skills,
    int32_t reincarnation, int32_t star_force_class);

// The counter type each GetCounterDamageForClient caller passes
enum class CounterAttackType : int32_t {
  kMelee = 0,
  kShoot = 1,
  kMagic = 2,
  // CUserLocal::TryDoingBodyAttack 0x151B580
  kBody = 3,
};

// The three flags the attack senders pass GetCounterDamageForClient
struct CounterIgnoreFlags {
  bool physical = false;
  bool magic = false;
  bool all = false;
};

// The MobStat members GetCounterDamage 0xD08860 reads (+432 to +468)
struct CounterMob {
  int32_t pcounter_n = 0;
  int32_t pcounter_reason = 0;
  int32_t pcounter_w = 0;
  // PCounter t has passed, which turns a 145 level 18 / 19 counter off
  bool pcounter_expired = false;
  int32_t mcounter_n = 0;
  int32_t mcounter_w = 0;
  int32_t counter_prob = 0;
  int32_t aggro_rank = 0;
};

// The attack values the senders pass for each target (TryDoingMeleeAttack)
struct CounterAttack {
  CounterAttackType type = CounterAttackType::kMelee;
  // get_update_time before the damage loop, which seeds the spread
  uint32_t update_time = 0;
  int32_t mob_count = 0;
  int32_t line_count = 0;
  int32_t skill_id = 0;
  int32_t action = 0;
  CounterIgnoreFlags ignore;
};

// CalcDamage::GetCounterDamageForClient 0xD0AEF0, nullopt for a rolled prob
[[nodiscard]] std::optional<int32_t> GetCounterDamage(
    const CounterMob& mob, const CounterAttack& attack);

// is_ignore_pcounter_skill 0xCE0B60
[[nodiscard]] bool IsIgnorePCounterSkill(int32_t skill_id,
                                         const CalcDamageSkillSource& skills);

// The ignore flags TryDoingMeleeAttack 0x14DE890 and its peers build
[[nodiscard]] CounterIgnoreFlags GetCounterIgnoreFlags(
    CounterAttackType type, int32_t skill_id, const wz::SkillEntry* entry,
    const stat::TemporaryStats& temporary, const CalcDamageSkillSource& skills,
    bool clone);

// The BlessOfDarkness cut the senders take off a counter above 0
[[nodiscard]] int32_t ReduceCounterByBlessOfDarkness(
    int32_t counter, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_MOB_H_

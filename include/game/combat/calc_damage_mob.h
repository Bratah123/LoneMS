#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_MOB_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_MOB_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/combat/calc_damage.h"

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
  int32_t bmage_death = 0;
  // The two-state RideVehicle id (SecondaryStat +0x391C object +12)
  int32_t riding_vehicle_id = 0;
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
  // MobStat +0x430, +0x444 and +0x448, with no writer found yet
  int32_t unknown_1072 = 0;
  int32_t unknown_1092 = 0;
  int32_t unknown_1096 = 0;
  // ForcedMobStat +16 / +20 replace the attack's PAD / MAD when set
  bool forced = false;
  int32_t forced_pad = 0;
  int32_t forced_mad = 0;
};

// The MobAttackInfo members a hit reads, absent for a touch (attack -1)
struct MobHitAttack {
  bool has_attack_info = false;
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
  // SecondaryStat::GetPDD and GetBasicMDD for a physical hit
  int32_t pdd = 0;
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
  // BMageDeath has a mob skill 800 table that is not traced
  bool unsupported = false;
};

// CalcDamage::PDamageForMvP 0xD11550 / MDamageForMvP 0xD11E40
[[nodiscard]] MobDamage DamageForMvP(bool magic, uint32_t random0,
                                     Rand32& mob_damage_rand,
                                     const MobHitUser& user,
                                     const MobHitMob& mob,
                                     const MobHitAttack& attack);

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

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_MOB_H_

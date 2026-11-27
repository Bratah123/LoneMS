#ifndef LONEMS_WZ_SKILL_INFO_H_
#define LONEMS_WZ_SKILL_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "util/flat_int_index.h"
#include "wz/wz_package.h"

namespace lonems::wz {

#define LONEMS_SKILL_FIELDS(F)                                             \
  F(kX, x, "x")                                                            \
  F(kY, y, "y")                                                            \
  F(kZ, z, "z")                                                            \
  F(kU, u, "u")                                                            \
  F(kV, v, "v")                                                            \
  F(kV2, v2, "v2")                                                         \
  F(kW, w, "w")                                                            \
  F(kS, s, "s")                                                            \
  F(kQ, q, "q")                                                            \
  F(kQ2, q2, "q2")                                                         \
  F(kMpCon, mp_con, "mpCon")                                               \
  F(kHpCon, hp_con, "hpCon")                                               \
  F(kHpRCon, hp_r_con, "hpRCon")                                           \
  F(kSoulMpCon, soul_mp_con, "soulmpCon")                                  \
  F(kEpCon, ep_con, "epCon")                                               \
  F(kForceCon, force_con, "forceCon")                                      \
  F(kIceGageCon, ice_gage_con, "iceGageCon")                               \
  F(kAranComboCon, aran_combo_con, "aranComboCon")                         \
  F(kItemCon, item_con, "itemCon")                                         \
  F(kItemConNo, item_con_no, "itemConNo")                                  \
  F(kMoneyCon, money_con, "moneyCon")                                      \
  F(kMpConReduce, mp_con_reduce, "mpConReduce")                            \
  F(kBulletCount, bullet_count, "bulletCount")                             \
  F(kBulletConsume, bullet_consume, "bulletConsume")                       \
  F(kDamage, damage, "damage")                                             \
  F(kFixDamage, fix_damage, "fixdamage")                                   \
  F(kAttackCount, attack_count, "attackCount")                             \
  F(kMobCount, mob_count, "mobCount")                                      \
  F(kTargetPlus, target_plus, "targetPlus")                                \
  F(kTime, time, "time")                                                   \
  F(kSubTime, sub_time, "subTime")                                         \
  F(kCooltime, cooltime, "cooltime")                                       \
  F(kCoolTimeR, cool_time_r, "coolTimeR")                                  \
  F(kProp, prop, "prop")                                                   \
  F(kSubProp, sub_prop, "subProp")                                         \
  F(kRange, range, "range")                                                \
  F(kMastery, mastery, "mastery")                                          \
  F(kDot, dot, "dot")                                                      \
  F(kDotTime, dot_time, "dotTime")                                         \
  F(kDotInterval, dot_interval, "dotInterval")                             \
  F(kPad, pad, "pad")                                                      \
  F(kMad, mad, "mad")                                                      \
  F(kPdd, pdd, "pdd")                                                      \
  F(kMdd, mdd, "mdd")                                                      \
  F(kAcc, acc, "acc")                                                      \
  F(kEva, eva, "eva")                                                      \
  F(kHp, hp, "hp")                                                         \
  F(kSpeed, speed, "speed")                                                \
  F(kSpeedMax, speed_max, "speedMax")                                      \
  F(kJump, jump, "jump")                                                   \
  F(kPadX, pad_x, "padX")                                                  \
  F(kMadX, mad_x, "madX")                                                  \
  F(kPddX, pdd_x, "pddX")                                                  \
  F(kMddX, mdd_x, "mddX")                                                  \
  F(kAccX, acc_x, "accX")                                                  \
  F(kEvaX, eva_x, "evaX")                                                  \
  F(kStrX, str_x, "strX")                                                  \
  F(kDexX, dex_x, "dexX")                                                  \
  F(kIntX, int_x, "intX")                                                  \
  F(kLukX, luk_x, "lukX")                                                  \
  F(kStrFx, str_fx, "strFX")                                               \
  F(kDexFx, dex_fx, "dexFX")                                               \
  F(kIntFx, int_fx, "intFX")                                               \
  F(kLukFx, luk_fx, "lukFX")                                               \
  F(kMhpX, mhp_x, "mhpX")                                                  \
  F(kMmpX, mmp_x, "mmpX")                                                  \
  F(kMhpR, mhp_r, "mhpR")                                                  \
  F(kMmpR, mmp_r, "mmpR")                                                  \
  F(kPddR, pdd_r, "pddR")                                                  \
  F(kMddR, mdd_r, "mddR")                                                  \
  F(kDamR, dam_r, "damR")                                                  \
  F(kBdR, bd_r, "bdR")                                                     \
  F(kCr, cr, "cr")                                                         \
  F(kCriticalDamageMin, critical_damage_min, "criticaldamageMin")          \
  F(kCriticalDamageMax, critical_damage_max, "criticaldamageMax")          \
  F(kIgnoreMobpdpR, ignore_mobpdp_r, "ignoreMobpdpR")                      \
  F(kIgnoreMobDamR, ignore_mob_dam_r, "ignoreMobDamR")                     \
  F(kAsrR, asr_r, "asrR")                                                  \
  F(kTerR, ter_r, "terR")                                                  \
  F(kEr, er, "er")                                                         \
  F(kAr, ar, "ar")                                                         \
  F(kExpR, exp_r, "expR")                                                  \
  F(kStanceProp, stance_prop, "stanceProp")                                \
  F(kSuddenDeathR, sudden_death_r, "suddenDeathR")                         \
  F(kIndiePad, indie_pad, "indiePad")                                      \
  F(kIndieMad, indie_mad, "indieMad")                                      \
  F(kIndiePdd, indie_pdd, "indiePdd")                                      \
  F(kIndieMdd, indie_mdd, "indieMdd")                                      \
  F(kIndieDamR, indie_dam_r, "indieDamR")                                  \
  F(kIndieBdr, indie_bdr, "indieBDR")                                      \
  F(kIndieCr, indie_cr, "indieCr")                                         \
  F(kIndieMhp, indie_mhp, "indieMhp")                                      \
  F(kIndieMmp, indie_mmp, "indieMmp")                                      \
  F(kIndieMhpR, indie_mhp_r, "indieMhpR")                                  \
  F(kIndieSpeed, indie_speed, "indieSpeed")                                \
  F(kIndieJump, indie_jump, "indieJump")                                   \
  F(kIndieBooster, indie_booster, "indieBooster")                          \
  F(kIndieStance, indie_stance, "indieStance")                             \
  F(kIndieMaxDamageOver, indie_max_damage_over, "indieMaxDamageOver")      \
  F(kMDamageOver, m_damage_over, "MDamageOver")                            \
  F(kMdf, mdf, "MDF")                                                      \
  F(kMorph, morph, "morph")                                                \
  F(kGauge, gauge, "gauge")                                                \
  F(kActionSpeed, action_speed, "actionSpeed")                             \
  F(kAttackDelay, attack_delay, "attackDelay")                             \
  F(kBallDelay, ball_delay, "ballDelay")                                   \
  F(kBallDelay1, ball_delay1, "ballDelay1")                                \
  F(kBallDelay2, ball_delay2, "ballDelay2")                                \
  F(kHcProp, hc_prop, "hcProp")                                            \
  F(kHcTime, hc_time, "hcTime")                                            \
  F(kHcCooltime, hc_cooltime, "hcCooltime")                                \
  F(kHcHp, hc_hp, "hcHp")                                                  \
  F(kHcSubTime, hc_sub_time, "hcSubTime")                                  \
  F(kEpad, epad, "epad")                                                   \
  F(kEpdd, epdd, "epdd")                                                   \
  F(kEmdd, emdd, "emdd")                                                   \
  F(kSelfDestruction, self_destruction, "selfDestruction")                 \
  F(kOnActive, on_active, "onActive")                                      \
  F(kBuffTimeR, buff_time_r, "bufftimeR")                                  \
  F(kSummonTimeR, summon_time_r, "summonTimeR")                            \
  F(kPsdSpeed, psd_speed, "psdSpeed")                                      \
  F(kPsdJump, psd_jump, "psdJump")                                         \
  F(kTMilli, t_milli, "t")                                                 \
  F(kLtX, lt_x, "lt.x")                                                    \
  F(kLtY, lt_y, "lt.y")                                                    \
  F(kRbX, rb_x, "rb.x")                                                    \
  F(kRbY, rb_y, "rb.y")                                                    \
  F(kLt2X, lt2_x, "lt2.x")                                                 \
  F(kLt2Y, lt2_y, "lt2.y")                                                 \
  F(kRb2X, rb2_x, "rb2.x")                                                 \
  F(kRb2Y, rb2_y, "rb2.y")                                                 \
  F(kOnActiveCapital, on_active_capital, "OnActive")                       \
  F(kPvpDamage, pvp_damage, "PVPdamage")                                   \
  F(kPvpDamageX, pvp_damage_x, "PVPdamageX")                               \
  F(kA, a, "a")                                                            \
  F(kAbnormalDamR, abnormal_dam_r, "abnormalDamR")                         \
  F(kAcc2dam, acc2dam, "acc2dam")                                          \
  F(kAcc2mp, acc2mp, "acc2mp")                                             \
  F(kAccR, acc_r, "accR")                                                  \
  F(kBallCount, ball_count, "ballCount")                                   \
  F(kBallDelay0, ball_delay0, "ballDelay0")                                \
  F(kBallDelay3, ball_delay3, "ballDelay3")                                \
  F(kBallDelay4, ball_delay4, "ballDelay4")                                \
  F(kBallDelay5, ball_delay5, "ballDelay5")                                \
  F(kBallDelay6, ball_delay6, "ballDelay6")                                \
  F(kBallDelay7, ball_delay7, "ballDelay7")                                \
  F(kBpdR, bpd_r, "bpdR")                                                  \
  F(kBulletSpeed, bullet_speed, "bulletSpeed")                             \
  F(kCostmpR, costmp_r, "costmpR")                                         \
  F(kCosthpR, costhp_r, "costhpR")                                         \
  F(kDamAbsorbShieldR, dam_absorb_shield_r, "damAbsorbShieldR")            \
  F(kDamageTw2, damage_tw2, "damageTW2")                                   \
  F(kDamageTw3, damage_tw3, "damageTW3")                                   \
  F(kDamageTw4, damage_tw4, "damageTW4")                                   \
  F(kDamageToBoss, damage_to_boss, "damageToBoss")                         \
  F(kDamagepc, damagepc, "damagepc")                                       \
  F(kDateExpire, date_expire, "dateExpire")                                \
  F(kDelay, delay, "delay")                                                \
  F(kDex, dex, "dex")                                                      \
  F(kDex2str, dex2str, "dex2str")                                          \
  F(kDexR, dex_r, "dexR")                                                  \
  F(kDisCountR, dis_count_r, "disCountR")                                  \
  F(kDotHealHpPerSecondR, dot_heal_hp_per_second_r, "dotHealHPPerSecondR") \
  F(kDotSuperpos, dot_superpos, "dotSuperpos")                             \
  F(kDropR, drop_r, "dropR")                                               \
  F(kEmad, emad, "emad")                                                   \
  F(kEmhp, emhp, "emhp")                                                   \
  F(kEmmp, emmp, "emmp")                                                   \
  F(kEva2hp, eva2hp, "eva2hp")                                             \
  F(kEvaR, eva_r, "evaR")                                                  \
  F(kExpLossReduceR, exp_loss_reduce_r, "expLossReduceR")                  \
  F(kExtendPrice, extend_price, "extendPrice")                             \
  F(kFinalAttackDamR, final_attack_dam_r, "finalAttackDamR")               \
  F(kGpCon, gp_con, "gpCon")                                               \
  F(kGuardProp, guard_prop, "guardProp")                                   \
  F(kHcReflect, hc_reflect, "hcReflect")                                   \
  F(kHcSubProp, hc_sub_prop, "hcSubProp")                                  \
  F(kHcSummonHp, hc_summon_hp, "hcSummonHp")                               \
  F(kIgpCon, igp_con, "igpCon")                                            \
  F(kIndieAcc, indie_acc, "indieAcc")                                      \
  F(kIndieAllStat, indie_all_stat, "indieAllStat")                         \
  F(kIndieAsrR, indie_asr_r, "indieAsrR")                                  \
  F(kIndieEva, indie_eva, "indieEva")                                      \
  F(kIndieExp, indie_exp, "indieExp")                                      \
  F(kIndieIgnoreMobpdpR, indie_ignore_mobpdp_r, "indieIgnoreMobpdpR")      \
  F(kIndieMdf, indie_mdf, "indieMDF")                                      \
  F(kIndieMadR, indie_mad_r, "indieMadR")                                  \
  F(kIndieMddR, indie_mdd_r, "indieMddR")                                  \
  F(kIndieMmpR, indie_mmp_r, "indieMmpR")                                  \
  F(kIndiePadR, indie_pad_r, "indiePadR")                                  \
  F(kIndiePddR, indie_pdd_r, "indiePddR")                                  \
  F(kIndieTerR, indie_ter_r, "indieTerR")                                  \
  F(kInt2luk, int2luk, "int2luk")                                          \
  F(kIntR, int_r, "intR")                                                  \
  F(kItemConsume, item_consume, "itemConsume")                             \
  F(kItemCursedProtectR, item_cursed_protect_r, "itemCursedProtectR")      \
  F(kItemTucProtectR, item_tuc_protect_r, "itemTUCProtectR")               \
  F(kItemUpgradeBonusR, item_upgrade_bonus_r, "itemUpgradeBonusR")         \
  F(kKillRecoveryR, kill_recovery_r, "killRecoveryR")                      \
  F(kKp, kp, "kp")                                                         \
  F(kLuk2dex, luk2dex, "luk2dex")                                          \
  F(kLukR, luk_r, "lukR")                                                  \
  F(kLv2damX, lv2dam_x, "lv2damX")                                         \
  F(kLv2dex, lv2dex, "lv2dex")                                             \
  F(kLv2int, lv2int, "lv2int")                                             \
  F(kLv2luk, lv2luk, "lv2luk")                                             \
  F(kLv2mad, lv2mad, "lv2mad")                                             \
  F(kLv2mdX, lv2md_x, "lv2mdX")                                            \
  F(kLv2mhp, lv2mhp, "lv2mhp")                                             \
  F(kLv2mmp, lv2mmp, "lv2mmp")                                             \
  F(kLv2pad, lv2pad, "lv2pad")                                             \
  F(kLv2pdX, lv2pd_x, "lv2pdX")                                            \
  F(kLv2str, lv2str, "lv2str")                                             \
  F(kMadR, mad_r, "madR")                                                  \
  F(kMdR, md_r, "mdR")                                                     \
  F(kMdd2dam, mdd2dam, "mdd2dam")                                          \
  F(kMdd2pdd, mdd2pdd, "mdd2pdd")                                          \
  F(kMdd2pdx, mdd2pdx, "mdd2pdx")                                          \
  F(kMdrLower, mdr_lower, "mdr")                                           \
  F(kMesoG, meso_g, "mesoG")                                               \
  F(kMesoR, meso_r, "mesoR")                                               \
  F(kMhp2damX, mhp2dam_x, "mhp2damX")                                      \
  F(kMileage, mileage, "mileage")                                          \
  F(kMinionDeathProp, minion_death_prop, "minionDeathProp")                \
  F(kMmp2damX, mmp2dam_x, "mmp2damX")                                      \
  F(kMobCountDamR, mob_count_dam_r, "mobCountDamR")                        \
  F(kMp, mp, "mp")                                                         \
  F(kMpConEff, mp_con_eff, "mpConEff")                                     \
  F(kNbdR, nbd_r, "nbdR")                                                  \
  F(kNocoolProp, nocool_prop, "nocoolProp")                                \
  F(kOnHitHpRecoveryR, on_hit_hp_recovery_r, "onHitHpRecoveryR")           \
  F(kOnHitMpRecoveryR, on_hit_mp_recovery_r, "onHitMpRecoveryR")           \
  F(kOrbCount, orb_count, "orbCount")                                      \
  F(kPadR, pad_r, "padR")                                                  \
  F(kPassivePlus, passive_plus, "passivePlus")                             \
  F(kPdR, pd_r, "pdR")                                                     \
  F(kPdd2dam, pdd2dam, "pdd2dam")                                          \
  F(kPdd2mdd, pdd2mdd, "pdd2mdd")                                          \
  F(kPdd2mdx, pdd2mdx, "pdd2mdx")                                          \
  F(kPdrLower, pdr_lower, "pdr")                                           \
  F(kPeriod, period, "period")                                             \
  F(kPowerCon, power_con, "powerCon")                                      \
  F(kPqPointR, pq_point_r, "pqPointR")                                     \
  F(kPrice, price, "price")                                                \
  F(kPriceUnit, price_unit, "priceUnit")                                   \
  F(kProb, prob, "prob")                                                   \
  F(kPsdIncMaxDam, psd_inc_max_dam, "psdIncMaxDam")                        \
  F(kReduceForceR, reduce_force_r, "reduceForceR")                         \
  F(kReqGuildLevel, req_guild_level, "reqGuildLevel")                      \
  F(kS2, s2, "s2")                                                         \
  F(kStr2dex, str2dex, "str2dex")                                          \
  F(kStrR, str_r, "strR")                                                  \
  F(kSummonCount, summon_count, "summonCount")                             \
  F(kTdR, td_r, "tdR")                                                     \
  F(kTimeRemainEffect, time_remain_effect, "timeRemainEffect")             \
  F(kLt3X, lt3_x, "lt3.x")                                                 \
  F(kLt3Y, lt3_y, "lt3.y")                                                 \
  F(kRb3X, rb3_x, "rb3.x")                                                 \
  F(kRb3Y, rb3_y, "rb3.y")                                                 \
  F(kLt4X, lt4_x, "lt4.x")                                                 \
  F(kLt4Y, lt4_y, "lt4.y")                                                 \
  F(kRb4X, rb4_x, "rb4.x")                                                 \
  F(kRb4Y, rb4_y, "rb4.y")

#define LONEMS_SKILL_FIELD_ENUM(name, accessor, key) name,
enum class SkillField : uint16_t {
  LONEMS_SKILL_FIELDS(LONEMS_SKILL_FIELD_ENUM) kCount
};
#undef LONEMS_SKILL_FIELD_ENUM

inline constexpr size_t kSkillFieldCount =
    std::to_underlying(SkillField::kCount);
inline constexpr uint8_t kNoSkillFieldSlot = 0xFF;

class SkillEntry;

class SkillLevelData {
 public:
  SkillLevelData() = default;
  SkillLevelData(const SkillEntry* entry, const int32_t* row)
      : entry_(entry), row_(row) {}

  [[nodiscard]] bool valid() const { return entry_ != nullptr; }
  [[nodiscard]] int32_t Get(SkillField field) const;

#define LONEMS_SKILL_FIELD_ACCESSOR(name, accessor, key) \
  [[nodiscard]] int32_t accessor() const { return Get(SkillField::name); }
  LONEMS_SKILL_FIELDS(LONEMS_SKILL_FIELD_ACCESSOR)
#undef LONEMS_SKILL_FIELD_ACCESSOR

  [[nodiscard]] double t() const { return t_milli() / 1000.0; }

 private:
  const SkillEntry* entry_ = nullptr;
  const int32_t* row_ = nullptr;
};

struct SkillRequirement {
  int32_t skill_id = 0;
  int32_t level = 0;
};

// SKILLENTRY::ReqUserLevel +0x28C, read by CSkillInfo::LoadReqSkill 0xC80490
struct ReqUserLevel {
  int32_t level = 0;
  float next_level = 0.0F;
  int32_t req_amount = 0;
  // +0x298, the guild SP IsGuildSkillRequirementSatisfaction 0x171A290 needs
  int32_t req_tier_point = 0;
};

// SKILLENTRY +0x274, one per finalAttack child, CSkillInfo::LoadFinalAttack
struct FinalAttack {
  int32_t skill_id = 0;
  // -1 makes SendFinalAttackRequestPacket send the attack's own delay
  int32_t delay = -1;
  bool only_on_attack = true;
  std::span<const int32_t> weapon_types;
};

// The AdditionPsd keys CSkillInfo::LoadSkill 0xCC9CE0 reads from a child
#define LONEMS_ADDITION_PSD_FIELDS(F) \
  F(cr, "cr")                         \
  F(cd_min, "criticaldamageMin")      \
  F(cd_max, "criticaldamageMax")      \
  F(ar, "ar")                         \
  F(dip_r, "damR")                    \
  F(pdam_r, "pdR")                    \
  F(mdam_r, "mdR")                    \
  F(bdam_r, "bdR")                    \
  F(bpdam_r, "bpdR")                  \
  F(ignore_mobpdp_r, "ignoreMobpdpR") \
  F(cool_time_r, "coolTimeR")         \
  F(target_plus, "targetPlus")        \
  F(reduce_force_r, "reduceForceR")   \
  F(cost_mp_r, "costmpR")             \
  F(cost_hp_r, "costhpR")             \
  F(emc_dam_r, "mobCountDamR")

// One psdSkill or psdWT child, SKILLENTRY mAdditionPsdOffset / WeaponPsd
struct AdditionPsdOffset {
  // The listed skill id, or the weapon type for psdWT
  int32_t key = 0;
#define LONEMS_ADDITION_PSD_MEMBER(name, wz_key) int32_t name = 0;
  LONEMS_ADDITION_PSD_FIELDS(LONEMS_ADDITION_PSD_MEMBER)
#undef LONEMS_ADDITION_PSD_MEMBER
};

[[nodiscard]] uint16_t ParseCancleTypeMask(WzProperty dir);

class SkillEntry {
 public:
  [[nodiscard]] int32_t skill_id() const { return skill_id_; }
  [[nodiscard]] int32_t max_level() const { return max_level_; }
  // Levels with data: max_level, plus 4 for combatOrders formula skills
  [[nodiscard]] int32_t level_count() const { return level_count_; }
  [[nodiscard]] bool combat_orders() const { return combat_orders_; }
  [[nodiscard]] int32_t master_level() const { return master_level_; }
  [[nodiscard]] bool invisible() const { return invisible_; }
  [[nodiscard]] bool has_effect() const { return has_effect_; }
  // The moveEffect node CUser::OnEffect 0x14659E0 type 64 draws on a mover
  [[nodiscard]] bool has_move_effect() const { return has_move_effect_; }
  [[nodiscard]] bool passive() const { return psd_ != 0; }
  // psd (KMST nPsdSkill): 2 keeps the listed skills' values global too
  [[nodiscard]] int32_t psd() const { return psd_; }
  // psdSkill: what this passive adds to each listed skill only
  [[nodiscard]] std::span<const AdditionPsdOffset> addition_psd() const {
    return addition_psd_;
  }
  // psdWT: what it adds while a listed weapon type is held
  [[nodiscard]] std::span<const AdditionPsdOffset> addition_weapon_psd() const {
    return addition_weapon_psd_;
  }
  [[nodiscard]] int32_t hyper() const { return hyper_; }
  [[nodiscard]] int32_t skill_type() const { return skill_type_; }
  [[nodiscard]] int32_t info_type() const { return info_type_; }
  // elemAttr (SKILLENTRY +36), the aDamagedElemAttr index, 0 physical
  [[nodiscard]] int32_t element() const { return element_; }
  // reqLev (SKILLENTRY +0x98), only hyper skills and two others set it
  [[nodiscard]] int32_t req_level() const { return req_level_; }
  // req/level, req/nextLevel and req/reqAmount
  [[nodiscard]] const ReqUserLevel& req_user_level() const {
    return req_user_level_;
  }
  [[nodiscard]] std::span<const SkillRequirement> requirements() const {
    return requirements_;
  }
  [[nodiscard]] std::span<const FinalAttack> final_attacks() const {
    return final_attacks_;
  }
  // addAttack/skill, ADDATTACKINFO +4 (CSkillInfo::LoadAddAttack 0xCC8F50)
  [[nodiscard]] int32_t add_attack_skill() const { return add_attack_skill_; }
  // addAttack/skill then addAttack/skillPlus/0..n, CAddAttackAfterSkill list
  [[nodiscard]] std::span<const int32_t> add_attack_skills() const {
    return add_attack_skills_;
  }
  // addAttack/type, ADDATTACKINFO +40 (DoActiveAddAttackAfterSkill 0x1557640)
  [[nodiscard]] int32_t add_attack_type() const { return add_attack_type_; }
  // addAttack/isAuto, ADDATTACKINFO +44: the client fires it, no key press
  [[nodiscard]] bool add_attack_is_auto() const { return add_attack_is_auto_; }
  // addAttack/permitTime: the ms the armed add attack may still be used
  [[nodiscard]] int32_t add_attack_permit_time() const {
    return add_attack_permit_time_;
  }
  // CSkillInfo::LoadSkill 0xCCBC8A ZERO_SKILL_INFO: 0 Alpha, 1 Beta column
  [[nodiscard]] int32_t zero_category_index() const {
    return zero_category_index_;
  }
  // disable: CUISkillPointEx::OnSkillLevelUp 0x120F4E0 refuses the skill
  [[nodiscard]] bool disable() const { return disable_; }
  // fixLevel: the same function refuses a skill whose level is fixed
  [[nodiscard]] int32_t fix_level() const { return fix_level_; }
  // growthInfo (SKILLENTRY +0x104): GetSkillLevelUpState refuses the skill
  [[nodiscard]] bool growth_info() const { return growth_info_; }
  // growthInfo/questRecordID_Level, the QuestRecord GetSkillLevel reads
  [[nodiscard]] uint16_t growth_level_quest() const {
    return growth_level_quest_;
  }
  // mobCode (SKILLENTRY +612, CSkillInfo::LoadSkill 0xCCF508)
  [[nodiscard]] int32_t mob_code() const { return mob_code_; }
  // vehicleID (SKILLENTRY +0x9C, CSkillInfo::LoadSkill 0xCCA9F3): the mount
  [[nodiscard]] int32_t vehicle_id() const { return vehicle_id_; }
  // quarterViewRiding: CField::IsUsableQuarterViewRiding 0x7826F0
  [[nodiscard]] bool quarter_view_riding() const {
    return quarter_view_riding_;
  }
  // quarterViewAction: the Star Planet action skills pass a noSkill field
  [[nodiscard]] bool quarter_view_action() const {
    return quarter_view_action_;
  }
  // skillTamingMob: the mount get_skill_id_from_vehicle_id maps back to it
  [[nodiscard]] int32_t taming_mob() const { return taming_mob_; }
  // TargetMob children (SKILLENTRY +0xBB8, a set), sorted
  [[nodiscard]] std::span<const int32_t> target_mobs() const {
    return target_mobs_;
  }
  // weapon, weapon2..weapon9 (CSkillInfo::LoadSkill 0xCCA072), empty for any
  [[nodiscard]] std::span<const int32_t> weapons() const { return weapons_; }
  // subWeapon (SKILLENTRY +60, LoadSkill 0xCCA22D), 0 for none
  [[nodiscard]] int32_t sub_weapon() const { return sub_weapon_; }
  // setItemReason (SKILLENTRY +132) and setItemPartsCount (+136): the set
  // and parts CWvsContext::IsDisabledSetItemSkill 0x16DBB80 asks for
  [[nodiscard]] int32_t set_item_reason() const { return set_item_reason_; }
  [[nodiscard]] int32_t set_item_parts_count() const {
    return set_item_parts_count_;
  }
  // petPassive (LoadSkill 0xCD3F1B): is_set_item_passive_skill_id 0xC78590
  [[nodiscard]] bool pet_passive() const { return pet_passive_; }
  // notRemoved (LoadSkill 0xCCA593 -> SKILLENTRY +120), a mob Dispel keeps it
  [[nodiscard]] bool not_removed_by_dispel() const {
    return not_removed_by_dispel_;
  }
  // info2/ignoreCounter (KMST bIgnoreCounter), is_ignore_counter_skill 0xC6CC50
  [[nodiscard]] bool ignore_counter() const { return ignore_counter_; }
  // info2/mesToBoss: the skill's mob status also lands on a boss
  [[nodiscard]] bool mes_to_boss() const { return mes_to_boss_; }
  // info/deadlyAttack (SKILLENTRY +0x154, LoadSkill 0xCCC9F8), no reader
  [[nodiscard]] bool deadly_attack() const { return deadly_attack_; }
  [[nodiscard]] bool is_forbidden() const { return is_forbidden_; }
  [[nodiscard]] uint16_t cancle_type_mask() const { return cancle_type_mask_; }
  // info/periodicAttackCount (LoadSkill 0xCCEE6E -> SKILLENTRY +0xFC)
  [[nodiscard]] int32_t periodic_attack_count() const {
    return periodic_attack_count_;
  }
  // normalGauge (SKILLENTRY +140, LoadSkill 0xCC9CE0), no client reader
  [[nodiscard]] int32_t normal_gauge() const { return normal_gauge_; }
  // commandGauge (SKILLENTRY +144): the Morph Gauge of a Dragon Link use
  [[nodiscard]] int32_t command_gauge() const { return command_gauge_; }
  [[nodiscard]] bool Has(SkillField field) const {
    return slots_[std::to_underlying(field)] != kNoSkillFieldSlot;
  }

  // Invalid (all fields 0) outside 1..level_count
  [[nodiscard]] SkillLevelData GetLevelData(int32_t level) const {
    if (level < 1 || level > level_count_) {
      return {};
    }
    return {this, values_ + (static_cast<size_t>(level - 1) * stride_)};
  }
  // SKILLENTRY::GetLevelData 0xCBE7A0 reads level 1 for a level out of range
  [[nodiscard]] SkillLevelData GetClientLevelData(const int32_t level) const {
    return GetLevelData(level >= 1 && level <= level_count_ ? level : 1);
  }

 private:
  friend class SkillLevelData;
  friend class SkillInfo;

  int32_t skill_id_ = 0;
  int32_t max_level_ = 0;
  int32_t level_count_ = 0;
  int32_t master_level_ = 0;
  int32_t hyper_ = 0;
  int32_t skill_type_ = 0;
  int32_t info_type_ = 0;
  int32_t element_ = 0;
  int32_t req_level_ = 0;
  ReqUserLevel req_user_level_;
  int32_t fix_level_ = 0;
  int32_t psd_ = 0;
  int32_t mob_code_ = 0;
  int32_t vehicle_id_ = 0;
  int32_t taming_mob_ = 0;
  int32_t set_item_reason_ = 0;
  int32_t set_item_parts_count_ = 0;
  int32_t sub_weapon_ = 0;
  int32_t add_attack_skill_ = 0;
  int32_t add_attack_type_ = 0;
  bool add_attack_is_auto_ = false;
  int32_t add_attack_permit_time_ = 0;
  int32_t zero_category_index_ = 0;
  int32_t normal_gauge_ = 0;
  int32_t command_gauge_ = 0;
  int32_t periodic_attack_count_ = 0;
  uint16_t growth_level_quest_ = 0;
  bool pet_passive_ = false;
  bool not_removed_by_dispel_ = false;
  bool ignore_counter_ = false;
  bool mes_to_boss_ = false;
  bool deadly_attack_ = false;
  bool is_forbidden_ = false;
  uint16_t cancle_type_mask_ = 0;
  bool invisible_ = false;
  bool has_effect_ = false;
  bool has_move_effect_ = false;
  bool combat_orders_ = false;
  bool disable_ = false;
  bool quarter_view_riding_ = false;
  bool quarter_view_action_ = false;
  bool growth_info_ = false;
  uint8_t stride_ = 0;
  std::array<uint8_t, kSkillFieldCount> slots_{};
  const int32_t* values_ = nullptr;
  std::span<const SkillRequirement> requirements_;
  std::span<const FinalAttack> final_attacks_;
  std::span<const AdditionPsdOffset> addition_psd_;
  std::span<const AdditionPsdOffset> addition_weapon_psd_;
  std::span<const int32_t> target_mobs_;
  std::span<const int32_t> weapons_;
  std::span<const int32_t> add_attack_skills_;
};

inline int32_t SkillLevelData::Get(SkillField field) const {
  if (entry_ == nullptr) {
    return 0;
  }
  const uint8_t slot = entry_->slots_[std::to_underlying(field)];
  return slot == kNoSkillFieldSlot ? 0 : row_[slot];
}

struct SkillInfoStats {
  size_t skills = 0;
  size_t levels = 0;
  size_t values = 0;
  size_t ignored_keys = 0;
  size_t formula_errors = 0;
  std::vector<std::string> formula_error_samples;
};

#define LONEMS_MOB_SKILL_LEVEL_INTS(F)  \
  F(hp, "hp")                           \
  F(mp_con, "mpCon")                    \
  F(time, "time")                       \
  F(interval, "interval")               \
  F(prop, "prop")                       \
  F(x, "x")                             \
  F(y, "y")                             \
  F(z, "z")                             \
  F(w, "w")                             \
  F(count, "count")                     \
  F(target_mob_type, "targetMobType")   \
  F(direction, "direction")             \
  F(exchange_attack, "exchangeAttack")  \
  F(summon_once, "summonOnce")          \
  F(revive_summon_lv, "reviveSummonLv") \
  F(rank, "rank")                       \
  F(skill_after, "skillAfter")          \
  F(casting_time, "castingTime")        \
  F(sub_time, "subTime")                \
  F(reduce_casting, "reduceCasting")    \
  F(casting_bar_hide, "castingBarHide") \
  F(summon_effect, "summonEffect")      \
  F(limit, "limit")                     \
  F(summon_count, "summonCount")        \
  F(fix_dam_r, "fixDamR")               \
  F(fix_dam_r_bt, "fixDamR_BT")         \
  F(ignore_resist, "ignoreResist")      \
  F(boss_heal, "bossHeal")              \
  F(link_hp, "linkHP")                  \
  F(after_effect, "afterEffect")        \
  F(force, "force")                     \
  F(target_type, "targetType")          \
  F(random_target, "randomTarget")      \
  F(call_skill, "callSkill")            \
  F(limit_move_skill, "limitMoveSkill") \
  F(interval_misspelled, "inteval")     \
  F(hp_upper_case, "HP")

#define LONEMS_MOB_SKILL_LEVEL_STRINGS(F) \
  F(elem_attr, "elemAttr")                \
  F(info, "info")

inline constexpr size_t kMaxMobSummonGroups = 4;
inline constexpr size_t kMaxMobSummonGroupMembers = 16;

// Skill.wz/MobSkill.img/<id>/level/<n>. `summons` are the numbered int
// children (mob ids). Rarer boss keys are read from `property`
struct MobSkillLevelData {
#define LONEMS_MOB_SKILL_DECLARE(accessor, key) int32_t accessor = 0;
  LONEMS_MOB_SKILL_LEVEL_INTS(LONEMS_MOB_SKILL_DECLARE)
#undef LONEMS_MOB_SKILL_DECLARE
#define LONEMS_MOB_SKILL_DECLARE(accessor, key) std::string_view accessor;
  LONEMS_MOB_SKILL_LEVEL_STRINGS(LONEMS_MOB_SKILL_DECLARE)
#undef LONEMS_MOB_SKILL_DECLARE
  WzVector lt;
  WzVector rb;
  WzVector bomb_lt;
  WzVector bomb_rb;
  int32_t bomb_time = 0;
  int32_t screen_duration_ms = 0;
  std::span<const int32_t> summons;
  std::array<std::span<const int32_t>, kMaxMobSummonGroups> summon_groups{};
  size_t summon_group_count = 0;
  // addDam/<n>: 800 level 1 is the percent DamageForMvP adds at CTS 385 n
  std::span<const int32_t> add_dam;
  WzProperty property;
  // The server's data file gave the values, MobSkill.img ships none
  bool supplied = false;

  // interval in seconds, else the misspelled inteval only skill 132 has
  [[nodiscard]] int32_t GetInterval() const {
    return interval != 0 ? interval : interval_misspelled;
  }
  // The HP percent at or below which the mob may cast, 0 for always
  [[nodiscard]] int32_t GetHpBelow() const {
    return hp != 0 ? hp : hp_upper_case;
  }
};

enum class MobSkillLevelSupply : uint8_t {
  kSupplied,
  kUnknownSkill,
  kNoLevelSlot,
  kPopulated,
  kSuppliedTwice,
};

class MobSkillEntry {
 public:
  [[nodiscard]] int32_t skill_id() const { return skill_id_; }
  // Levels start at 1. Returns nullptr past the last one
  [[nodiscard]] const MobSkillLevelData* GetLevelData(int32_t level) const;
  [[nodiscard]] std::span<const MobSkillLevelData> levels() const {
    return levels_;
  }

 private:
  friend class SkillInfo;

  int32_t skill_id_ = 0;
  std::span<const MobSkillLevelData> levels_;
};

// EXCEEDSINGLE, one exceedInfo/list entry of CSkillInfo::LoadExceedInfo
struct ExceedStep {
  int32_t parent = 0;
  int32_t skill = 0;
  int32_t time = 0;
  // The step the chain moves to after this one hit
  int32_t next = 0;
};

class SkillInfo {
 public:
  [[nodiscard]] static SkillInfo Load(const WzPackage& skill_wz);
  [[nodiscard]] static const SkillInfo& Get();

  SkillInfo(const SkillInfo&) = delete;
  SkillInfo& operator=(const SkillInfo&) = delete;
  SkillInfo(SkillInfo&&) noexcept = default;
  SkillInfo& operator=(SkillInfo&&) noexcept = default;
  ~SkillInfo() = default;

  [[nodiscard]] const SkillEntry* GetSkill(int32_t skill_id) const;
  [[nodiscard]] std::span<const SkillEntry> skills() const { return entries_; }
  // True for a skill some finalAttack list names, so only LP 672 grants it
  [[nodiscard]] bool IsFinalAttackSkill(int32_t skill_id) const;
  // CSkillInfo::GetExceedSkillParent 0xC7C550, 0 for no exceedInfo entry
  [[nodiscard]] int32_t GetExceedSkillParent(int32_t skill_id) const;
  // CSkillInfo::IsExceedSkill 0xC7C510: a parent or one of its list skills
  [[nodiscard]] bool IsExceedSkill(int32_t skill_id) const;
  // The parent's steps in list order, empty for a skill with no exceedInfo
  [[nodiscard]] std::span<const ExceedStep> GetExceedSteps(
      int32_t parent) const;
  [[nodiscard]] const SkillInfoStats& stats() const { return stats_; }

  [[nodiscard]] const MobSkillEntry* GetMobSkill(int32_t skill_id) const;
  [[nodiscard]] const MobSkillLevelData* GetMobSkillLevelData(
      int32_t skill_id, int32_t level) const;
  [[nodiscard]] std::span<const MobSkillEntry> mob_skills() const {
    return mob_skills_;
  }
  // Startup only. Fills a level MobSkill.img ships with no value but info
  [[nodiscard]] MobSkillLevelSupply SupplyMobSkillLevel(
      int32_t skill_id, int32_t level, const MobSkillLevelData& data);

 private:
  SkillInfo() = default;

  void LoadMobSkill(WzProperty mob_skill_img);

  std::vector<SkillEntry> entries_;
  util::FlatIntIndex skill_index_;
  std::vector<int32_t> values_;
  std::vector<SkillRequirement> requirements_;
  std::vector<FinalAttack> final_attacks_;
  std::vector<int32_t> final_attack_weapon_types_;
  std::vector<int32_t> final_attack_skills_;
  // exceedInfo/list/<i>/skill -> the skill that lists it, sorted
  std::vector<std::pair<int32_t, int32_t>> exceed_parents_;
  // Sorted by parent, each parent's steps in list order
  std::vector<ExceedStep> exceed_steps_;
  std::vector<AdditionPsdOffset> addition_psds_;
  std::vector<int32_t> target_mobs_;
  std::vector<int32_t> weapons_;
  std::vector<int32_t> add_attack_skills_;
  SkillInfoStats stats_;
  std::vector<MobSkillEntry> mob_skills_;
  std::vector<MobSkillLevelData> mob_skill_levels_;
  std::vector<int32_t> mob_skill_summons_;
  std::vector<int32_t> mob_skill_add_dams_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_SKILL_INFO_H_

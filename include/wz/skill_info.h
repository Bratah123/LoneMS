#ifndef LONEMS_WZ_SKILL_INFO_H_
#define LONEMS_WZ_SKILL_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

#define LONEMS_SKILL_FIELDS(F)                                        \
  F(kX, x, "x")                                                       \
  F(kY, y, "y")                                                       \
  F(kZ, z, "z")                                                       \
  F(kU, u, "u")                                                       \
  F(kV, v, "v")                                                       \
  F(kV2, v2, "v2")                                                    \
  F(kW, w, "w")                                                       \
  F(kS, s, "s")                                                       \
  F(kQ, q, "q")                                                       \
  F(kQ2, q2, "q2")                                                    \
  F(kMpCon, mp_con, "mpCon")                                          \
  F(kHpCon, hp_con, "hpCon")                                          \
  F(kHpRCon, hp_r_con, "hpRCon")                                      \
  F(kSoulMpCon, soul_mp_con, "soulmpCon")                             \
  F(kEpCon, ep_con, "epCon")                                          \
  F(kForceCon, force_con, "forceCon")                                 \
  F(kIceGageCon, ice_gage_con, "iceGageCon")                          \
  F(kAranComboCon, aran_combo_con, "aranComboCon")                    \
  F(kItemCon, item_con, "itemCon")                                    \
  F(kItemConNo, item_con_no, "itemConNo")                             \
  F(kMpConReduce, mp_con_reduce, "mpConReduce")                       \
  F(kBulletCount, bullet_count, "bulletCount")                        \
  F(kBulletConsume, bullet_consume, "bulletConsume")                  \
  F(kDamage, damage, "damage")                                        \
  F(kFixDamage, fix_damage, "fixdamage")                              \
  F(kAttackCount, attack_count, "attackCount")                        \
  F(kMobCount, mob_count, "mobCount")                                 \
  F(kTargetPlus, target_plus, "targetPlus")                           \
  F(kTime, time, "time")                                              \
  F(kSubTime, sub_time, "subTime")                                    \
  F(kCooltime, cooltime, "cooltime")                                  \
  F(kCoolTimeR, cool_time_r, "coolTimeR")                             \
  F(kProp, prop, "prop")                                              \
  F(kSubProp, sub_prop, "subProp")                                    \
  F(kRange, range, "range")                                           \
  F(kMastery, mastery, "mastery")                                     \
  F(kDot, dot, "dot")                                                 \
  F(kDotTime, dot_time, "dotTime")                                    \
  F(kDotInterval, dot_interval, "dotInterval")                        \
  F(kPad, pad, "pad")                                                 \
  F(kMad, mad, "mad")                                                 \
  F(kPdd, pdd, "pdd")                                                 \
  F(kMdd, mdd, "mdd")                                                 \
  F(kAcc, acc, "acc")                                                 \
  F(kEva, eva, "eva")                                                 \
  F(kHp, hp, "hp")                                                    \
  F(kSpeed, speed, "speed")                                           \
  F(kSpeedMax, speed_max, "speedMax")                                 \
  F(kJump, jump, "jump")                                              \
  F(kPadX, pad_x, "padX")                                             \
  F(kMadX, mad_x, "madX")                                             \
  F(kPddX, pdd_x, "pddX")                                             \
  F(kMddX, mdd_x, "mddX")                                             \
  F(kAccX, acc_x, "accX")                                             \
  F(kEvaX, eva_x, "evaX")                                             \
  F(kStrX, str_x, "strX")                                             \
  F(kDexX, dex_x, "dexX")                                             \
  F(kIntX, int_x, "intX")                                             \
  F(kLukX, luk_x, "lukX")                                             \
  F(kStrFx, str_fx, "strFX")                                          \
  F(kDexFx, dex_fx, "dexFX")                                          \
  F(kIntFx, int_fx, "intFX")                                          \
  F(kLukFx, luk_fx, "lukFX")                                          \
  F(kMhpX, mhp_x, "mhpX")                                             \
  F(kMmpX, mmp_x, "mmpX")                                             \
  F(kMhpR, mhp_r, "mhpR")                                             \
  F(kMmpR, mmp_r, "mmpR")                                             \
  F(kPddR, pdd_r, "pddR")                                             \
  F(kMddR, mdd_r, "mddR")                                             \
  F(kDamR, dam_r, "damR")                                             \
  F(kBdR, bd_r, "bdR")                                                \
  F(kCr, cr, "cr")                                                    \
  F(kCriticalDamageMin, critical_damage_min, "criticaldamageMin")     \
  F(kCriticalDamageMax, critical_damage_max, "criticaldamageMax")     \
  F(kIgnoreMobpdpR, ignore_mobpdp_r, "ignoreMobpdpR")                 \
  F(kIgnoreMobDamR, ignore_mob_dam_r, "ignoreMobDamR")                \
  F(kAsrR, asr_r, "asrR")                                             \
  F(kTerR, ter_r, "terR")                                             \
  F(kEr, er, "er")                                                    \
  F(kAr, ar, "ar")                                                    \
  F(kExpR, exp_r, "expR")                                             \
  F(kStanceProp, stance_prop, "stanceProp")                           \
  F(kSuddenDeathR, sudden_death_r, "suddenDeathR")                    \
  F(kIndiePad, indie_pad, "indiePad")                                 \
  F(kIndieMad, indie_mad, "indieMad")                                 \
  F(kIndiePdd, indie_pdd, "indiePdd")                                 \
  F(kIndieMdd, indie_mdd, "indieMdd")                                 \
  F(kIndieDamR, indie_dam_r, "indieDamR")                             \
  F(kIndieBdr, indie_bdr, "indieBDR")                                 \
  F(kIndieCr, indie_cr, "indieCr")                                    \
  F(kIndieMhp, indie_mhp, "indieMhp")                                 \
  F(kIndieMmp, indie_mmp, "indieMmp")                                 \
  F(kIndieMhpR, indie_mhp_r, "indieMhpR")                             \
  F(kIndieSpeed, indie_speed, "indieSpeed")                           \
  F(kIndieJump, indie_jump, "indieJump")                              \
  F(kIndieBooster, indie_booster, "indieBooster")                     \
  F(kIndieStance, indie_stance, "indieStance")                        \
  F(kIndieMaxDamageOver, indie_max_damage_over, "indieMaxDamageOver") \
  F(kMDamageOver, m_damage_over, "MDamageOver")                       \
  F(kMdf, mdf, "MDF")                                                 \
  F(kMorph, morph, "morph")                                           \
  F(kGauge, gauge, "gauge")                                           \
  F(kActionSpeed, action_speed, "actionSpeed")                        \
  F(kAttackDelay, attack_delay, "attackDelay")                        \
  F(kBallDelay, ball_delay, "ballDelay")                              \
  F(kBallDelay1, ball_delay1, "ballDelay1")                           \
  F(kBallDelay2, ball_delay2, "ballDelay2")                           \
  F(kHcProp, hc_prop, "hcProp")                                       \
  F(kHcTime, hc_time, "hcTime")                                       \
  F(kHcCooltime, hc_cooltime, "hcCooltime")                           \
  F(kHcHp, hc_hp, "hcHp")                                             \
  F(kHcSubTime, hc_sub_time, "hcSubTime")                             \
  F(kEpad, epad, "epad")                                              \
  F(kEpdd, epdd, "epdd")                                              \
  F(kEmdd, emdd, "emdd")                                              \
  F(kSelfDestruction, self_destruction, "selfDestruction")            \
  F(kOnActive, on_active, "onActive")                                 \
  F(kBuffTimeR, buff_time_r, "bufftimeR")                             \
  F(kSummonTimeR, summon_time_r, "summonTimeR")                       \
  F(kPsdSpeed, psd_speed, "psdSpeed")                                 \
  F(kPsdJump, psd_jump, "psdJump")                                    \
  F(kTMilli, t_milli, "t")                                            \
  F(kLtX, lt_x, "lt.x")                                               \
  F(kLtY, lt_y, "lt.y")                                               \
  F(kRbX, rb_x, "rb.x")                                               \
  F(kRbY, rb_y, "rb.y")                                               \
  F(kLt2X, lt2_x, "lt2.x")                                            \
  F(kLt2Y, lt2_y, "lt2.y")                                            \
  F(kRb2X, rb2_x, "rb2.x")                                            \
  F(kRb2Y, rb2_y, "rb2.y")

#define LONEMS_SKILL_FIELD_ENUM(name, accessor, key) name,
enum class SkillField : uint8_t {
  LONEMS_SKILL_FIELDS(LONEMS_SKILL_FIELD_ENUM) kCount
};
#undef LONEMS_SKILL_FIELD_ENUM

inline constexpr size_t kSkillFieldCount =
    static_cast<size_t>(SkillField::kCount);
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

class SkillEntry {
 public:
  [[nodiscard]] int32_t skill_id() const { return skill_id_; }
  [[nodiscard]] int32_t max_level() const { return max_level_; }
  [[nodiscard]] int32_t master_level() const { return master_level_; }
  [[nodiscard]] bool invisible() const { return invisible_; }
  [[nodiscard]] bool passive() const { return passive_; }
  [[nodiscard]] int32_t hyper() const { return hyper_; }
  [[nodiscard]] int32_t skill_type() const { return skill_type_; }
  [[nodiscard]] std::span<const SkillRequirement> requirements() const {
    return requirements_;
  }
  [[nodiscard]] bool Has(SkillField field) const {
    return slots_[static_cast<size_t>(field)] != kNoSkillFieldSlot;
  }

  // Invalid (all fields 0) outside 1..max_level.
  [[nodiscard]] SkillLevelData GetLevelData(int32_t level) const {
    if (level < 1 || level > max_level_) {
      return {};
    }
    return {this, values_ + (static_cast<size_t>(level - 1) * stride_)};
  }

 private:
  friend class SkillLevelData;
  friend class SkillInfo;

  int32_t skill_id_ = 0;
  int32_t max_level_ = 0;
  int32_t master_level_ = 0;
  int32_t hyper_ = 0;
  int32_t skill_type_ = 0;
  bool invisible_ = false;
  bool passive_ = false;
  uint8_t stride_ = 0;
  std::array<uint8_t, kSkillFieldCount> slots_{};
  const int32_t* values_ = nullptr;
  std::span<const SkillRequirement> requirements_;
};

inline int32_t SkillLevelData::Get(SkillField field) const {
  if (entry_ == nullptr) {
    return 0;
  }
  const uint8_t slot = entry_->slots_[static_cast<size_t>(field)];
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
  [[nodiscard]] const SkillInfoStats& stats() const { return stats_; }

 private:
  SkillInfo() = default;

  std::vector<SkillEntry> entries_;
  std::vector<int32_t> values_;
  std::vector<SkillRequirement> requirements_;
  SkillInfoStats stats_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_SKILL_INFO_H_

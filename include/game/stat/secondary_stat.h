#ifndef LONEMS_GAME_STAT_SECONDARY_STAT_H_
#define LONEMS_GAME_STAT_SECONDARY_STAT_H_

#include <cstdint>
#include <optional>

#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"

namespace lonems::game::item {
struct CashItemOption;
}  // namespace lonems::game::item
namespace lonems::wz {
class FieldTemplate;
}  // namespace lonems::wz

namespace lonems::game::stat {

class SecondaryStat {
 public:
  // SecondaryStat::DecodeForRemote 0x439350
  void EncodeForRemote(net::OutPacket& packet) const;
  // The same, with the remote visible temporary stats set
  void EncodeForRemote(net::OutPacket& packet,
                       const TemporaryStats& temporary) const;
  // SecondaryStat::DecodeForLocal 0x446BB0 for the temporary stats in flag
  void EncodeForLocal(net::OutPacket& packet, const TemporaryStats& temporary,
                      const CharacterTemporaryStatFlag& flag,
                      TemporaryStatClock::time_point now) const;

  // SecondaryStat::SetFrom 0xD1F470: the base values, no temporary stat
  void SetFrom(const character::CharacterData& character,
               const BasicStat& basic, const EquippedItems& equipped,
               const EquippedSetItems& sets, const ForcedStat& forced,
               const ItemOptionContext& options);

  // SecondaryStat::GetPAD 0xD0C610: the base PAD with every buff on top
  [[nodiscard]] int32_t GetPad(
      const character::CharacterData& character,
      const TemporaryStats& temporary, int32_t bullet_item_id,
      int32_t psd_pad_x, int32_t psd_pad_r, int32_t psd_lv2pad, int32_t inc_pad,
      bool shield,
      std::optional<int32_t> add_attack_count = std::nullopt) const;
  // SecondaryStat::GetMAD 0xD0D120
  [[nodiscard]] int32_t GetMad(const character::CharacterData& character,
                               const TemporaryStats& temporary,
                               int32_t psd_mad_x, int32_t psd_mad_r,
                               int32_t psd_lv2mad, int32_t dragon_fury) const;
  // SecondaryStat::GetPDD 0xD0D7C0
  [[nodiscard]] int32_t GetPdd(int32_t base_pdd,
                               const character::CharacterData& character,
                               const TemporaryStats& temporary,
                               int32_t psd_pdd_r, int32_t psd_pdd_x,
                               bool shield, int32_t reincarnation,
                               int32_t mdd_to_pdd) const;
  // SecondaryStat::GetBasicPDD 0xD0E0F0: no buff rate, what pdd2mdd reads
  [[nodiscard]] int32_t GetBasicPdd(int32_t base_pdd,
                                    const character::CharacterData& character,
                                    const TemporaryStats& temporary,
                                    int32_t psd_pdd_r, int32_t psd_pdd_x) const;
  // SecondaryStat::GetMDD 0xD0E360
  [[nodiscard]] int32_t GetMdd(int32_t base_mdd,
                               const character::CharacterData& character,
                               const TemporaryStats& temporary,
                               int32_t psd_mdd_r, int32_t psd_mdd_x,
                               bool shield, int32_t pdd_to_mdd) const;
  // SecondaryStat::GetBasicMDD 0xD0EC80
  [[nodiscard]] int32_t GetBasicMdd(int32_t base_mdd,
                                    const character::CharacterData& character,
                                    const TemporaryStats& temporary,
                                    int32_t psd_mdd_r, int32_t psd_mdd_x) const;
  // SecondaryStat::GetACC 0xD0EEF0
  [[nodiscard]] int32_t GetAcc(const character::CharacterData& character,
                               const TemporaryStats& temporary,
                               int32_t psd_acc_r, int32_t psd_acc_x,
                               int32_t base_acc) const;
  // SecondaryStat::GetEVA 0xD0F180
  [[nodiscard]] int32_t GetEva(const character::CharacterData& character,
                               const TemporaryStats& temporary,
                               int32_t psd_eva_r, int32_t psd_eva_x,
                               int32_t base_eva) const;
  // SecondaryStat::GetSpeed 0xD0F300, before the physics clamp
  [[nodiscard]] int32_t GetSpeed(const character::CharacterData& character,
                                 const TemporaryStats& temporary,
                                 int32_t psd_speed) const;
  // SecondaryStat::GetJump 0x160FAB0, before the physics clamp
  [[nodiscard]] int32_t GetJump(const TemporaryStats& temporary,
                                int32_t psd_jump) const;
  // SecondaryStat::GetIncSpeed 0xD04D40: CTS Speed with the viper charge
  [[nodiscard]] static int32_t GetIncSpeed(
      const character::CharacterData& character,
      const TemporaryStats& temporary);
  // SecondaryStat::GetIncACC 0xD044A0: CTS ACC with the viper charge
  [[nodiscard]] static int32_t GetIncAcc(
      const character::CharacterData& character,
      const TemporaryStats& temporary);
  // SecondaryStat::GetIncEVA 0xD04610: CTS EVA with the viper charge
  [[nodiscard]] static int32_t GetIncEva(
      const character::CharacterData& character,
      const TemporaryStats& temporary);
  // SecondaryStat::GetDecreasedSpeed 0xD07E70: slows after the clamp
  [[nodiscard]] static int32_t GetDecreasedSpeed(
      const TemporaryStats& temporary, int32_t speed);

  [[nodiscard]] int32_t inc_max_damage() const { return inc_max_damage_; }
  [[nodiscard]] int32_t pad() const { return pad_; }
  [[nodiscard]] int32_t item_pad_r() const { return item_pad_r_; }
  [[nodiscard]] int32_t pdd() const { return pdd_; }
  [[nodiscard]] int32_t item_pdd_r() const { return item_pdd_r_; }
  [[nodiscard]] int32_t mad() const { return mad_; }
  [[nodiscard]] int32_t item_mad_r() const { return item_mad_r_; }
  [[nodiscard]] int32_t mdd() const { return mdd_; }
  [[nodiscard]] int32_t item_mdd_r() const { return item_mdd_r_; }
  [[nodiscard]] int32_t acc() const { return acc_; }
  [[nodiscard]] int32_t item_acc_r() const { return item_acc_r_; }
  [[nodiscard]] int32_t eva() const { return eva_; }
  [[nodiscard]] int32_t item_eva_r() const { return item_eva_r_; }
  [[nodiscard]] int32_t speed() const { return speed_; }
  [[nodiscard]] int32_t jump() const { return jump_; }
  [[nodiscard]] int32_t inc_pq_exp_r() const { return inc_pq_exp_r_; }
  [[nodiscard]] int32_t inc_pad_lv() const { return inc_pad_lv_; }
  [[nodiscard]] int32_t inc_mad_lv() const { return inc_mad_lv_; }
  [[nodiscard]] int32_t inc_exp_r() const { return inc_exp_r_; }
  [[nodiscard]] int32_t inc_critical_dam_min() const {
    return inc_critical_dam_min_;
  }
  [[nodiscard]] int32_t inc_critical_dam_max() const {
    return inc_critical_dam_max_;
  }
  [[nodiscard]] int32_t inc_ter_r() const { return inc_ter_r_; }
  [[nodiscard]] int32_t inc_asr_r() const { return inc_asr_r_; }
  [[nodiscard]] int32_t reduce_cool_time() const { return reduce_cool_time_; }
  [[nodiscard]] int32_t mp_con_reduce() const { return mp_con_reduce_; }
  [[nodiscard]] int32_t dam_reflect() const { return dam_reflect_; }
  [[nodiscard]] int32_t meso_up_by_item() const { return meso_up_by_item_; }
  [[nodiscard]] int32_t item_up_by_item() const { return item_up_by_item_; }
  // The item totals of an attack, rebuilt with the rest of SetFrom
  [[nodiscard]] const AttackItemOption& attack_item_option() const {
    return attack_item_option_;
  }
  // The same with the nebulites, which most attack senders add (0x14DCF60)
  [[nodiscard]] const AttackItemOption& attack_socket_item_option() const {
    return attack_socket_item_option_;
  }

 private:
  // SecondaryStatRateOption, what ApplyItemOptionR 0xD0A820 adds rates to
  struct SecondaryStatRateOption {
    int32_t pad_r = 0;
    int32_t pdd_r = 0;
    int32_t mad_r = 0;
    int32_t mdd_r = 0;
    int32_t acc_r = 0;
    int32_t eva_r = 0;
  };

  // SecondaryStat::ApplyItemOption 0xD0A3E0 and ApplyItemOptionR 0xD0A820
  void ApplyItemOption(const wz::ItemOptionLevelData* data,
                       SecondaryStatRateOption& rate);
  // SecondaryStat::ApplyNebuliteOption 0xD1EB40 and ApplyNebuliteOptionR
  void ApplySocketOption(const wz::ItemOptionLevelData* data,
                         SecondaryStatRateOption& rate);
  // SecondaryStat::ApplyCashItemOption 0xD09670: the cash item's stat options
  void ApplyCashItemOption(const item::CashItemOption& cash, int64_t now);

  int32_t inc_max_damage_ = 0;
  int32_t pad_ = 0;
  int32_t item_pad_r_ = 0;
  int32_t pdd_ = 0;
  int32_t item_pdd_r_ = 0;
  int32_t mad_ = 0;
  int32_t item_mad_r_ = 0;
  int32_t mdd_ = 0;
  int32_t item_mdd_r_ = 0;
  int32_t acc_ = 0;
  int32_t item_acc_r_ = 0;
  int32_t eva_ = 0;
  int32_t item_eva_r_ = 0;
  int32_t speed_ = 0;
  int32_t jump_ = 0;
  int32_t inc_pq_exp_r_ = 0;
  int32_t inc_pad_lv_ = 0;
  int32_t inc_mad_lv_ = 0;
  // KMST nIncExpR (+9000)
  int32_t inc_exp_r_ = 0;
  // KMST nIncCriticalDamMin (+7176) and nIncCriticalDamMax (+7224)
  int32_t inc_critical_dam_min_ = 0;
  int32_t inc_critical_dam_max_ = 0;
  // KMST nIncTerR (+7272) and nIncAsrR (+7320)
  int32_t inc_ter_r_ = 0;
  int32_t inc_asr_r_ = 0;
  // KMST nReduceCoolTime (+7584), nMPConReduce (+7596), nDAMreflect (+7608)
  int32_t reduce_cool_time_ = 0;
  int32_t mp_con_reduce_ = 0;
  int32_t dam_reflect_ = 0;
  // KMST nMesoUpByItem (+3140) and nItemUpByItem (+3188)
  int32_t meso_up_by_item_ = 0;
  int32_t item_up_by_item_ = 0;
  AttackItemOption attack_item_option_;
  AttackItemOption attack_socket_item_option_;

  CharacterTemporaryStatFlag remote_flags_;
  uint8_t defense_state_ = 0;
  uint8_t pvp_damage_ = 0;
};

// get_viper_charge_skill 0xCE2180: the last learned charge skill, 0 for none
[[nodiscard]] int32_t GetViperChargeSkill(
    const character::CharacterData& character);

// is_vehicle 0x471CB0: a 190xxxx, 193xxxx or 199xxxx mount or a 1983xxx one
[[nodiscard]] bool IsVehicle(int32_t vehicle_id);
// SecondaryStat::IsRidingSkillVehicle 0x6EE740: a 193xxxx or 199xxxx mount
[[nodiscard]] bool IsRidingSkillVehicle(const TemporaryStats& temporary);
// IsMechanicVehicle 0xC75290: RideVehicle n of the Mechanic's mech
inline constexpr int32_t kMechanicVehicle = 1932016;
// SecondaryStat::IsMechanicVehicle 0xC75250: the Mechanic's Prototype
[[nodiscard]] bool IsMechanicVehicle(const TemporaryStats& temporary);
// SecondaryStat::IsWildhunterJaguarVehicle 0x6EE7B0
[[nodiscard]] bool IsWildhunterJaguarVehicle(const TemporaryStats& temporary);
// SecondaryStat::IsSSFShootingVehicle 0xD07490
[[nodiscard]] bool IsSsfShootingVehicle(const TemporaryStats& temporary);

// SecondaryStat::GetBlessIncACC 0xD05090: GetBlessSkill 0xD04EB0's v
[[nodiscard]] int32_t GetBlessAcc(const TemporaryStats& temporary);
// SecondaryStat::GetBlessIncEVA 0xD050D0: GetBlessSkill 0xD04EB0's w
[[nodiscard]] int32_t GetBlessEva(const TemporaryStats& temporary);
// SecondaryStat::GetBlessMPConReduce 0xD05110: the bless skill's mpConReduce
[[nodiscard]] int32_t GetBlessMpConReduce(const TemporaryStats& temporary);

// BasicStat::GetAccUpByInsight 0xD053C0
[[nodiscard]] int32_t GetAccUpByInsight(const BasicStat& basic);
// BasicStat::GetEvaUpByInsight 0xD05420
[[nodiscard]] int32_t GetEvaUpByInsight(const BasicStat& basic);
// BasicStat::GetDefUpByWill 0xD055B0
[[nodiscard]] int32_t GetDefUpByWill(const BasicStat& basic);
// BasicStat::CalcBasePDD 0xD07190
[[nodiscard]] int32_t CalcBasePdd(const BasicStat& basic);
// BasicStat::CalcBaseMDD 0xD07210
[[nodiscard]] int32_t CalcBaseMdd(const BasicStat& basic);
// BasicStat::CalcBasePACC 0xD07290: the physical ACC base
[[nodiscard]] int32_t CalcBasePacc(const BasicStat& basic);
// BasicStat::CalcBaseMACC 0xD07310: the magic ACC base
[[nodiscard]] int32_t CalcBaseMacc(const BasicStat& basic);
// CalcDamage::GetTotalAccuracyForStatToDamage 0xD0EFE0, which acc2dam reads
[[nodiscard]] int32_t GetTotalAccuracyForStatToDamage(
    const SecondaryStat& secondary, const character::CharacterData& character,
    const TemporaryStats& temporary, int32_t acc_r, int32_t acc_x,
    int32_t base_pacc, int32_t base_macc);
// BasicStat::CalcBasePEVA 0xD07390
[[nodiscard]] int32_t CalcBasePeva(const BasicStat& basic);
// BasicStat::CalcBaseMEVA 0xD07410
[[nodiscard]] int32_t CalcBaseMeva(const BasicStat& basic);

// CAvatar::IsShiedEquiped 0xD43A10: the visible shield part is a shield
[[nodiscard]] bool IsShieldEquipped(const character::CharacterData& character);
// CAvatar m_nWeaponAttackSpeed: the weapon's Item.wz attackSpeed
[[nodiscard]] int32_t GetWeaponAttackSpeed(
    const character::CharacterData& character);

// get_attack_speed_degree 0xCDEBB0 never returns a slower degree than this
inline constexpr int32_t kSlowestAttackSpeed = 10;
// get_attack_speed_degree 0xCDEBB0: 2 (fastest) to 10, 0 to 10 with indie
[[nodiscard]] int32_t GetAttackSpeedDegree(
    const character::CharacterData& character, int32_t psd_action_speed,
    int32_t weapon_attack_speed, int32_t skill_id, int32_t booster,
    int32_t party_booster, int32_t aura_booster, int32_t frozen,
    int32_t indie_booster);
// CUserLocal::GetAttackActionSpeed 0x1530F50
[[nodiscard]] int32_t GetAttackActionSpeed(
    const character::CharacterData& character, const TemporaryStats& temporary,
    int32_t psd_action_speed, int32_t weapon_attack_speed, int32_t skill_id,
    int32_t field_type);

// CVecCtrlUser::CalcPhysicsElements 0x1610FB0 on foot or riding, no morph
struct PhysicsStat {
  // The client's physics speed, 20 above the window's percent
  int32_t speed = 0;
  int32_t jump = 0;
};
[[nodiscard]] PhysicsStat CalcPhysicsElements(
    const character::CharacterData& character, const SecondaryStat& secondary,
    const TemporaryStats& temporary, const PassiveSkillData& psd,
    const ForcedStat& forced, int32_t field_id);

// CUIStatDetail::Draw 0x12CE3C0: the stat window, with every buff applied
struct StatWindow {
  int32_t pad = 0;
  int32_t mad = 0;
  int32_t pdd = 0;
  int32_t mdd = 0;
  int32_t acc = 0;
  int32_t magic_acc = 0;
  int32_t eva = 0;
  int32_t magic_eva = 0;
  // Percent, as the window shows it
  int32_t speed = 0;
  int32_t jump = 0;
  // get_attack_speed_degree of a plain attack, as CUserLocal reads it
  int32_t attack_speed = 0;
  // CalcDamage::GetMaxDamage, drawn only when the weapon type is not 0
  bool damage_shown = false;
  int32_t damage_min = 0;
  int32_t damage_max = 0;
};
// field is the user's field, nullptr with none. dragon_fury is the
// CWvsContext nDragonFury the client applied (CheckDragonFury 0x16D5BB0)
[[nodiscard]] StatWindow MakeStatWindow(
    const character::CharacterData& character, const BasicStat& basic,
    const SecondaryStat& secondary, const PassiveSkillData& psd,
    const ForcedStat& forced, const TemporaryStats& temporary,
    int32_t dragon_fury, const wz::FieldTemplate* field);

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_SECONDARY_STAT_H_

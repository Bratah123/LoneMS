#ifndef LONEMS_GAME_STAT_SECONDARY_STAT_H_
#define LONEMS_GAME_STAT_SECONDARY_STAT_H_

#include <cstdint>
#include <vector>

#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"

namespace lonems::game::item {
struct CashItemOption;
}  // namespace lonems::game::item

namespace lonems::game::stat {

// SecondaryStat::StopForceAtom::Decode 0xD2E730
struct StopForceAtom {
  int32_t idx = 0;
  int32_t count = 0;
  int32_t weapon_id = 0;
  std::vector<int32_t> angle_info;

  void Encode(net::OutPacket& packet) const;
};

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
  // sub_D1EB40 0xD1EB40 and sub_D1F270 0xD1F270: one nebulite of an equip
  void ApplySocketOption(const wz::ItemOptionLevelData* data,
                         SecondaryStatRateOption& rate);
  // sub_D09670: a cash item's attack, defense, ACC, EVA, jump, speed options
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

  CharacterTemporaryStatFlag remote_flags_;
  uint8_t defense_att_ = 0;
  uint8_t defense_state_ = 0;
  uint8_t pvp_damage_ = 0;
  StopForceAtom stop_force_atom_;
  int32_t viper_energy_charge_ = 0;
};

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_SECONDARY_STAT_H_

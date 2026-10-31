#ifndef LONEMS_WZ_ITEM_OPTION_INFO_H_
#define LONEMS_WZ_ITEM_OPTION_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

// ItemOption.img/<id>/info, read by CItemOptionInfo::LoadItemOption 0x96D580
#define LONEMS_ITEM_OPTION_INFO_INTS(F) \
  F(req_level, "reqLevel")              \
  F(option_type, "optionType")          \
  F(weight, "weight")                   \
  F(option_block, "optionBlock")

#define LONEMS_ITEM_OPTION_INFO_STRINGS(F) F(string, "string")

// ItemOption.img/<id>/level/<n>, in LoadLevelData 0x94BA10 order
#define LONEMS_ITEM_OPTION_LEVEL_INTS(F)                                   \
  F(kProp, prop, "prop")                                                   \
  F(kTime, time, "time")                                                   \
  F(kIncStr, inc_str, "incSTR")                                            \
  F(kIncDex, inc_dex, "incDEX")                                            \
  F(kIncInt, inc_int, "incINT")                                            \
  F(kIncLuk, inc_luk, "incLUK")                                            \
  F(kHp, hp, "HP")                                                         \
  F(kMp, mp, "MP")                                                         \
  F(kIncMhp, inc_mhp, "incMHP")                                            \
  F(kIncMmp, inc_mmp, "incMMP")                                            \
  F(kIncAcc, inc_acc, "incACC")                                            \
  F(kIncEva, inc_eva, "incEVA")                                            \
  F(kIncSpeed, inc_speed, "incSpeed")                                      \
  F(kIncJump, inc_jump, "incJump")                                         \
  F(kIncMaxDamage, inc_max_damage, "incMaxDamage")                         \
  F(kIncPad, inc_pad, "incPAD")                                            \
  F(kIncMad, inc_mad, "incMAD")                                            \
  F(kIncPdd, inc_pdd, "incPDD")                                            \
  F(kIncMdd, inc_mdd, "incMDD")                                            \
  F(kIncStrR, inc_str_r, "incSTRr")                                        \
  F(kIncDexR, inc_dex_r, "incDEXr")                                        \
  F(kIncIntR, inc_int_r, "incINTr")                                        \
  F(kIncLukR, inc_luk_r, "incLUKr")                                        \
  F(kIncMhpR, inc_mhp_r, "incMHPr")                                        \
  F(kIncMmpR, inc_mmp_r, "incMMPr")                                        \
  F(kIncAccR, inc_acc_r, "incACCr")                                        \
  F(kIncEvaR, inc_eva_r, "incEVAr")                                        \
  F(kIncPadR, inc_pad_r, "incPADr")                                        \
  F(kIncMadR, inc_mad_r, "incMADr")                                        \
  F(kIncPddR, inc_pdd_r, "incPDDr")                                        \
  F(kIncMddR, inc_mdd_r, "incMDDr")                                        \
  F(kIncCr, inc_cr, "incCr")                                               \
  F(kIncCdR, inc_cd_r, "incCDr")                                           \
  F(kIncMamR, inc_mam_r, "incMAMr")                                        \
  F(kIncSkill, inc_skill, "incSkill")                                      \
  F(kIncAllskill, inc_allskill, "incAllskill")                             \
  F(kRecoveryHp, recovery_hp, "RecoveryHP")                                \
  F(kRecoveryMp, recovery_mp, "RecoveryMP")                                \
  F(kRecoveryUp, recovery_up, "RecoveryUP")                                \
  F(kMpconReduce, mpcon_reduce, "mpconReduce")                             \
  F(kMpRestore, mp_restore, "mpRestore")                                   \
  F(kIgnoreTargetDef, ignore_target_def, "ignoreTargetDEF")                \
  F(kIgnoreDam, ignore_dam, "ignoreDAM")                                   \
  F(kIgnoreDamR, ignore_dam_r, "ignoreDAMr")                               \
  F(kIncDamR, inc_dam_r, "incDAMr")                                        \
  F(kDamReflect, dam_reflect, "DAMreflect")                                \
  F(kAttackType, attack_type, "attackType")                                \
  F(kIncMesoProp, inc_meso_prop, "incMesoProp")                            \
  F(kIncRewardProp, inc_reward_prop, "incRewardProp")                      \
  F(kLevel, level, "level")                                                \
  F(kBoss, boss, "boss")                                                   \
  F(kIncCriticaldamageMin, inc_criticaldamage_min, "incCriticaldamageMin") \
  F(kIncCriticaldamageMax, inc_criticaldamage_max, "incCriticaldamageMax") \
  F(kIncTerR, inc_ter_r, "incTerR")                                        \
  F(kIncAsrR, inc_asr_r, "incAsrR")                                        \
  F(kReduceCooltime, reduce_cooltime, "reduceCooltime")                    \
  F(kIncExpR, inc_exp_r, "incEXPr")                                        \
  F(kIncPqExpR, inc_pq_exp_r, "incPQEXPr")                                 \
  F(kIncStrLv, inc_str_lv, "incSTRlv")                                     \
  F(kIncDexLv, inc_dex_lv, "incDEXlv")                                     \
  F(kIncIntLv, inc_int_lv, "incINTlv")                                     \
  F(kIncLukLv, inc_luk_lv, "incLUKlv")                                     \
  F(kIncPadLv, inc_pad_lv, "incPADlv")                                     \
  F(kIncMadLv, inc_mad_lv, "incMADlv")

#define LONEMS_ITEM_OPTION_ENUM(name, accessor, key) name,
enum class ItemOptionLevelInt : uint8_t {
  LONEMS_ITEM_OPTION_LEVEL_INTS(LONEMS_ITEM_OPTION_ENUM)
};
#undef LONEMS_ITEM_OPTION_ENUM

using ItemOptionValue = ItemValue<ItemOptionLevelInt, int32_t>;
using ItemOptionValues = ItemValues<ItemOptionLevelInt, int32_t>;

// One level node. Only the keys it sets are stored, sorted by field
class ItemOptionLevelData {
 public:
  [[nodiscard]] const ItemOptionValues& values() const { return values_; }

#define LONEMS_ITEM_OPTION_GETTER(name, accessor, key) \
  [[nodiscard]] int32_t accessor() const {             \
    return values_.Get(ItemOptionLevelInt::name);      \
  }
  LONEMS_ITEM_OPTION_LEVEL_INTS(LONEMS_ITEM_OPTION_GETTER)
#undef LONEMS_ITEM_OPTION_GETTER

  // The emotion the option plays on hit (bEmotion_angry, ...)
  [[nodiscard]] std::string_view face() const { return face_; }

 private:
  friend class ItemOptionInfo;

  ItemOptionValues values_;
  WzInternedString face_;
};

// The client's ItemOptionInfo, renamed to keep it apart from CItemOptionInfo
class ItemOptionEntry {
 public:
  [[nodiscard]] int32_t option_id() const { return option_id_; }

#define LONEMS_ITEM_OPTION_GETTER(accessor, key) \
  [[nodiscard]] int32_t accessor() const { return accessor##_; }
  LONEMS_ITEM_OPTION_INFO_INTS(LONEMS_ITEM_OPTION_GETTER)
#undef LONEMS_ITEM_OPTION_GETTER
#define LONEMS_ITEM_OPTION_GETTER(accessor, key) \
  [[nodiscard]] std::string_view accessor() const { return accessor##_; }
  LONEMS_ITEM_OPTION_INFO_STRINGS(LONEMS_ITEM_OPTION_GETTER)
#undef LONEMS_ITEM_OPTION_GETTER

  // aLevelData: index 0 is WZ level "1"
  [[nodiscard]] std::span<const ItemOptionLevelData> levels() const noexcept {
    return levels_;
  }
  // The client indexes aLevelData unchecked, the server returns nullptr
  [[nodiscard]] const ItemOptionLevelData* GetLevelData(
      int32_t level) const noexcept {
    if (level < 0 || static_cast<size_t>(level) >= levels_.size()) {
      return nullptr;
    }
    return &levels_[static_cast<size_t>(level)];
  }

 private:
  friend class ItemOptionInfo;

  int32_t option_id_ = 0;
#define LONEMS_ITEM_OPTION_MEMBER(accessor, key) int32_t accessor##_ = 0;
  LONEMS_ITEM_OPTION_INFO_INTS(LONEMS_ITEM_OPTION_MEMBER)
#undef LONEMS_ITEM_OPTION_MEMBER
#define LONEMS_ITEM_OPTION_MEMBER(accessor, key) WzInternedString accessor##_;
  LONEMS_ITEM_OPTION_INFO_STRINGS(LONEMS_ITEM_OPTION_MEMBER)
#undef LONEMS_ITEM_OPTION_MEMBER
  std::span<const ItemOptionLevelData> levels_;
};

static_assert(sizeof(ItemOptionEntry) == 48);

// Install/0306.img/<id>/socket/option, read by sub_96A760 0x96A760
// Each optionString is an ItemOption level key and its level is the value
struct SocketOption {
  int32_t item_id = 0;
  ItemOptionLevelData data;
};

// SkillOption.img/skill/<id>, the ItemSkillOptionInfo of a soul's option id
struct ItemSkillOption {
  int32_t option_id = 0;
  int32_t skill_id = 0;
};

struct ItemOptionInfoStats {
  size_t options = 0;
  size_t levels = 0;
  size_t values = 0;
  size_t ignored_keys = 0;
  size_t socket_options = 0;
  size_t skill_options = 0;
};

// Item.wz/ItemOption.img and the fixed options of the Character.wz equips
class ItemOptionInfo {
 public:
  [[nodiscard]] static ItemOptionInfo Load(const WzPackage& item_wz,
                                           const ItemInfo& items);
  [[nodiscard]] static const ItemOptionInfo& Get();

  ItemOptionInfo(const ItemOptionInfo&) = delete;
  ItemOptionInfo& operator=(const ItemOptionInfo&) = delete;
  ItemOptionInfo(ItemOptionInfo&&) noexcept = default;
  ItemOptionInfo& operator=(ItemOptionInfo&&) noexcept = default;
  ~ItemOptionInfo() = default;

  // CItemOptionInfo::GetItemOption
  [[nodiscard]] const ItemOptionEntry* GetItemOption(
      int32_t option_id) const noexcept {
    if (option_hash_mask_ == 0) [[unlikely]] {
      return nullptr;
    }
    size_t slot =
        (static_cast<uint32_t>(option_id) * 0x9E3779B1U) >> option_hash_shift_;
    for (;;) {
      const uint16_t entry = option_hash_[slot];
      if (entry == 0) {
        return nullptr;
      }
      const ItemOptionEntry& option = options_[entry - 1U];
      if (option.option_id_ == option_id) {
        return &option;
      }
      slot = (slot + 1U) & option_hash_mask_;
    }
  }
  // nullptr for an unknown option or a level past its aLevelData
  [[nodiscard]] const ItemOptionLevelData* GetItemOptionLevelData(
      int32_t option_id, int32_t level) const noexcept {
    const ItemOptionEntry* option = GetItemOption(option_id);
    return option != nullptr ? option->GetLevelData(level) : nullptr;
  }
  [[nodiscard]] std::span<const ItemOptionEntry> options() const noexcept {
    return options_;
  }
  [[nodiscard]] const EquipFixedOptions* GetEquipFixedOptions(
      int32_t item_id) const noexcept {
    if (fixed_option_hash_mask_ == 0) [[unlikely]] {
      return nullptr;
    }
    size_t slot = (static_cast<uint32_t>(item_id) * 0x9E3779B1U) >>
                  fixed_option_hash_shift_;
    for (;;) {
      const uint16_t entry = fixed_option_hash_[slot];
      if (entry == 0) [[likely]] {
        return nullptr;
      }
      const EquipFixedOptions& fixed = equip_fixed_options_[entry - 1U];
      if (fixed.item_id == item_id) {
        return &fixed;
      }
      slot = (slot + 1U) & fixed_option_hash_mask_;
    }
  }
  [[nodiscard]] std::span<const EquipFixedOptions> equip_fixed_options()
      const noexcept {
    return equip_fixed_options_;
  }
  // The nebulite of an equip socket value, nullptr for an unknown one
  [[nodiscard]] const ItemOptionLevelData* GetSocketOption(
      int32_t socket) const;
  [[nodiscard]] std::span<const SocketOption> socket_options() const noexcept {
    return socket_options_;
  }
  // CItemOptionInfo::GetItemSkillOption 0x937A20, nullptr outside 1..500
  [[nodiscard]] const ItemSkillOption* GetItemSkillOption(
      int32_t option_id) const;
  [[nodiscard]] std::span<const ItemSkillOption> skill_options() const noexcept {
    return skill_options_;
  }
  [[nodiscard]] const ItemOptionInfoStats& stats() const noexcept {
    return stats_;
  }

 private:
  ItemOptionInfo() = default;

  void LoadEquipFixedOptions(const ItemInfo& items);
  void LoadSocketOptions(const WzPackage& item_wz, const ItemInfo& items);
  void LoadSkillOptions(const WzPackage& item_wz);

  std::vector<ItemOptionEntry> options_;
  std::vector<uint16_t> option_hash_;
  size_t option_hash_mask_ = 0;
  uint8_t option_hash_shift_ = 0;
  std::vector<ItemOptionLevelData> levels_;
  std::vector<ItemOptionValue> values_;
  std::vector<EquipFixedOptions> equip_fixed_options_;
  std::vector<uint16_t> fixed_option_hash_;
  size_t fixed_option_hash_mask_ = 0;
  uint8_t fixed_option_hash_shift_ = 0;
  std::vector<ItemFixedOption> fixed_options_;
  std::vector<SocketOption> socket_options_;
  std::vector<ItemOptionValue> socket_values_;
  std::vector<ItemSkillOption> skill_options_;
  ItemOptionInfoStats stats_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_ITEM_OPTION_INFO_H_

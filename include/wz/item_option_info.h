#ifndef LONEMS_WZ_ITEM_OPTION_INFO_H_
#define LONEMS_WZ_ITEM_OPTION_INFO_H_

#include <array>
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
  std::string_view face_;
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
  [[nodiscard]] std::span<const ItemOptionLevelData> levels() const {
    return levels_;
  }
  // The client indexes aLevelData unchecked, the server returns nullptr
  [[nodiscard]] const ItemOptionLevelData* GetLevelData(int32_t level) const;

  [[nodiscard]] WzProperty property() const { return property_; }
  [[nodiscard]] WzProperty info() const { return property_["info"]; }

 private:
  friend class ItemOptionInfo;

  int32_t option_id_ = 0;
#define LONEMS_ITEM_OPTION_MEMBER(accessor, key) int32_t accessor##_ = 0;
  LONEMS_ITEM_OPTION_INFO_INTS(LONEMS_ITEM_OPTION_MEMBER)
#undef LONEMS_ITEM_OPTION_MEMBER
#define LONEMS_ITEM_OPTION_MEMBER(accessor, key) std::string_view accessor##_;
  LONEMS_ITEM_OPTION_INFO_STRINGS(LONEMS_ITEM_OPTION_MEMBER)
#undef LONEMS_ITEM_OPTION_MEMBER
  std::span<const ItemOptionLevelData> levels_;
  WzProperty property_;
};

// CItemInfo::EQUIPITEM fixedOption: info/option/<i> of an equip
struct ItemFixedOption {
  int32_t option = 0;
  int32_t level = 0;
};

// EQUIPITEM fields GetItemPotentialOptionLevel 0x9877E0 reads, if any is set
struct EquipFixedOptions {
  int32_t item_id = 0;
  // nFixedOptionLevel, info/fixedOptionLevel
  int32_t fixed_option_level = 0;
  std::span<const ItemFixedOption> fixed_options;
};

// CItemInfo::LoadNebuliteSocketInfo 0x96A760: Install/0306.img/<id>/socket
struct SocketOption {
  int32_t item_id = 0;
  // socket/optionType: +4 is_nebulite_suitable_for_equip 0x98A4D0 reads, or 0
  int32_t option_type = 0;
  // socket/string, the tooltip line
  std::string_view string;
  ItemOptionLevelData data;
};

// get_nebulite_grade 0x6DA9A0: nebulite id / 1000 - 3060, D (0) to S (4)
inline constexpr int32_t kNebuliteGradeCount = 5;

// SkillOption.img/skill/<id>/tempOption/<i>: an ItemOption.img id and weight
struct ItemSkillTempOption {
  int32_t option_id = 0;
  int32_t prob = 0;
};

// SkillOption.img/skill/<id>, the ItemSkillOptionInfo of a soul's option id
struct ItemSkillOption {
  int32_t option_id = 0;
  int32_t req_level = 0;
  int32_t skill_id = 0;
  int32_t inc_table_id = 0;
  std::span<const ItemSkillTempOption> temp_options;
};

// SkillOption.img/inc/<table> holds one value per 100 gauge, 10 in all
inline constexpr size_t kSkillIncTableSize = 10;

// SkillOption.img/socket/<id>, the ItemSkillSocketInfo of a socket id
struct ItemSkillSocket {
  int32_t socket_id = 0;
  int32_t req_level_min = 0;
  int32_t req_level_max = 0;
  int32_t soul_max = 0;
};

// The equip class a potential line is rolled for, by its item id
enum class OptionPart : uint8_t {
  kWeapon,
  kSecondary,
  kEmblem,
  kCap,
  kClothes,
  kLongcoat,
  kPants,
  kShoes,
  kGloves,
  kCape,
  kBelt,
  kShoulder,
  kAccessory,
  kOther,
};
inline constexpr size_t kOptionPartCount = 14;

// ItemOption.img id / 10000 bands a potential line can roll from, 0 to 4
inline constexpr int32_t kPotentialOptionBandCount = 5;

// Whether an ItemOption.img optionType may roll on that equip class
[[nodiscard]] bool IsOptionTypeForPart(int32_t option_type, OptionPart part);

inline constexpr uint32_t kDefaultPotentialOptionWeight = 1;

// One option a potential line can roll, in a span sorted by req_level
struct PotentialOptionCandidate {
  uint16_t option_id = 0;
  uint16_t weight = 0;
  int32_t req_level = 0;
  uint32_t cumulative_weight = 0;
};

struct ItemOptionInfoStats {
  size_t options = 0;
  size_t levels = 0;
  size_t values = 0;
  size_t ignored_keys = 0;
  size_t socket_options = 0;
  size_t skill_options = 0;
  size_t skill_sockets = 0;
  size_t skill_inc_tables = 0;
  size_t potential_candidates = 0;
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
  [[nodiscard]] const ItemOptionEntry* GetItemOption(int32_t option_id) const;
  // nullptr for an unknown option or a level past its aLevelData
  [[nodiscard]] const ItemOptionLevelData* GetItemOptionLevelData(
      int32_t option_id, int32_t level) const;
  [[nodiscard]] std::span<const ItemOptionEntry> options() const {
    return options_;
  }
  [[nodiscard]] const EquipFixedOptions* GetEquipFixedOptions(
      int32_t item_id) const;
  [[nodiscard]] std::span<const EquipFixedOptions> equip_fixed_options() const {
    return equip_fixed_options_;
  }
  // The nebulite of an equip socket value, nullptr for an unknown one
  [[nodiscard]] const ItemOptionLevelData* GetSocketOption(
      int32_t socket) const;
  [[nodiscard]] std::span<const SocketOption> socket_options() const {
    return socket_options_;
  }
  // The socket record of a nebulite item id, nullptr when it has none
  [[nodiscard]] const SocketOption* GetNebulite(int32_t item_id) const;
  // The nebulite ids of one grade, sorted, empty outside 0 to 4
  [[nodiscard]] std::span<const int32_t> GetNebulites(int32_t grade) const;
  // CItemOptionInfo::GetItemSkillOption 0x937A20, nullptr outside 1..500
  [[nodiscard]] const ItemSkillOption* GetItemSkillOption(
      int32_t option_id) const;
  [[nodiscard]] std::span<const ItemSkillOption> skill_options() const {
    return skill_options_;
  }
  // Every skillId of SkillOption.img/skill, sorted and unique
  [[nodiscard]] std::span<const int32_t> soul_skill_ids() const {
    return soul_skill_ids_;
  }
  // CItemOptionInfo::GetItemSkillSocket 0x937930, nullptr outside 1..99
  [[nodiscard]] const ItemSkillSocket* GetItemSkillSocket(
      int32_t socket_id) const;
  // CItemOptionInfo::GetItemIncValue 0x93B9E0: the soul's gauge ATT
  [[nodiscard]] int32_t GetItemIncValue(int32_t option_id,
                                        int32_t soul_mp) const;
  // The main (or bonus) options of a band for an equip class, by req_level
  [[nodiscard]] std::span<const PotentialOptionCandidate> GetPotentialOptions(
      int32_t band, bool additional, OptionPart part) const;
  [[nodiscard]] const ItemOptionInfoStats& stats() const { return stats_; }

 private:
  struct CandidateRange {
    uint32_t offset = 0;
    uint32_t count = 0;
  };
  static constexpr size_t kPotentialBucketCount =
      static_cast<size_t>(kPotentialOptionBandCount) * 2 * kOptionPartCount;

  ItemOptionInfo() = default;

  void LoadEquipFixedOptions(const ItemInfo& items);
  void LoadSocketOptions(const ItemInfo& items);
  void LoadSkillOptions(const WzPackage& item_wz);
  void LoadPotentialOptions();

  std::vector<ItemOptionEntry> options_;
  std::vector<int32_t> option_ids_;
  std::vector<ItemOptionLevelData> levels_;
  std::vector<ItemOptionValue> values_;
  std::vector<EquipFixedOptions> equip_fixed_options_;
  std::vector<ItemFixedOption> fixed_options_;
  std::vector<SocketOption> socket_options_;
  std::vector<ItemOptionValue> socket_values_;
  std::vector<int32_t> nebulite_ids_;
  std::array<CandidateRange, kNebuliteGradeCount> nebulite_grades_{};
  std::vector<ItemSkillOption> skill_options_;
  std::vector<ItemSkillTempOption> skill_temp_options_;
  std::vector<int32_t> soul_skill_ids_;
  std::vector<ItemSkillSocket> skill_sockets_;
  std::vector<std::array<int32_t, kSkillIncTableSize>> skill_inc_tables_;
  std::vector<PotentialOptionCandidate> potential_candidates_;
  std::array<CandidateRange, kPotentialBucketCount> potential_buckets_{};
  ItemOptionInfoStats stats_;
};

// An option id of 0 is an empty line, which has no level data
[[nodiscard]] inline const ItemOptionLevelData* FindItemOptionLevel(
    const int32_t option, const int32_t level) {
  if (option == 0) {
    return nullptr;
  }
  return ItemOptionInfo::Get().GetItemOptionLevelData(option, level);
}

}  // namespace lonems::wz

#endif  // LONEMS_WZ_ITEM_OPTION_INFO_H_

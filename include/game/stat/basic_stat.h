#ifndef LONEMS_GAME_STAT_BASIC_STAT_H_
#define LONEMS_GAME_STAT_BASIC_STAT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/item/item_slot.h"

namespace lonems::game::character {
class CharacterData;
}
namespace lonems::game::skill {
class SkillValues;
}
namespace lonems::wz {
class ItemOptionLevelData;
class ItemTemplate;
class SkillEntry;
class SkillLevelData;
struct SetItemInfo;
}  // namespace lonems::wz

namespace lonems::game::stat {

class SecondaryStat;
class TemporaryStats;

// Normal and cash body parts 1 to 65, the range BasicStat::SetFrom walks
inline constexpr int16_t kMaxStatBodyPart = 65;
inline constexpr size_t kMaxEquippedItems =
    size_t{2} * static_cast<size_t>(kMaxStatBodyPart);
// Distinct sets a full equip can wear at once
inline constexpr size_t kMaxEquippedSetItems = kMaxEquippedItems;
// get_real_equip drops the pendant slot and the machine heart at most
inline constexpr size_t kMaxLeftOutEquips = 2;

// The ItemOption.img nodes of an equip's lines and soul, nullptr for none
struct EquippedItemOptions {
  std::array<const wz::ItemOptionLevelData*, item::kPotentialOptionCount>
      lines{};
  const wz::ItemOptionLevelData* soul = nullptr;
  // The nebulites of the filled sockets (sub_6DAC00 0x6DAC00 bits 0x10 << i)
  std::array<const wz::ItemOptionLevelData*, item::kEquipSocketCount> sockets{};
  // GetPotentialOptionLines of the equip
  uint8_t first_line = 0;
  uint8_t last_line = 0;
};

struct EquippedItem {
  const item::ItemSlotEquip* equip = nullptr;
  // nullptr for an item Item.wz does not have
  const wz::ItemTemplate* item = nullptr;
  int16_t part = 0;
  bool cash = false;
  // A Zero in beta form ignores its cash parts but the pet wear ones
  bool zero_beta_hidden = false;
  // Looked up once, every stat pass reads them
  EquippedItemOptions options;
};

struct EquippedItems {
  // The normal parts in part order, then the cash parts in part order
  std::array<EquippedItem, kMaxEquippedItems> items{};
  size_t count = 0;
  // Worn normal parts get_real_equip drops, which the attack scan still reads
  std::array<EquippedItem, kMaxLeftOutEquips> left_out_items{};
  size_t left_out_count = 0;

  [[nodiscard]] std::span<const EquippedItem> view() const {
    return std::span(items).first(count);
  }
  [[nodiscard]] std::span<const EquippedItem> left_out() const {
    return std::span(left_out_items).first(left_out_count);
  }
  [[nodiscard]] const EquippedItem* Find(int16_t part, bool cash) const;
};

// get_real_equip 0xD25840, parts 1 to 65 (65 needs the pendant slot)
[[nodiscard]] EquippedItems GetRealEquip(
    const character::CharacterData& character, int64_t now);

struct EquippedSetItem {
  const wz::SetItemInfo* info = nullptr;
  int32_t count = 0;
};

struct EquippedSetItems {
  std::array<EquippedSetItem, kMaxEquippedSetItems> sets{};
  size_t count = 0;

  [[nodiscard]] std::span<const EquippedSetItem> view() const {
    return std::span(sets).first(count);
  }
};

// CWvsContext::CheckEquippedSetItem 0x1691E90: each part of a set counts once
[[nodiscard]] EquippedSetItems CheckEquippedSetItem(
    const EquippedItems& equipped);

// CSkillInfo::GetSkillLevel 0xCDA730 sets the entry for an unlearned skill too
struct LearnedSkill {
  int32_t level = 0;
  const wz::SkillEntry* entry = nullptr;

  [[nodiscard]] bool learned() const { return level > 0 && entry != nullptr; }
  // SKILLENTRY::GetLevelData 0xCBE7A0 reads level 1 past the data it holds
  [[nodiscard]] wz::SkillLevelData data() const;
};
[[nodiscard]] LearnedSkill GetLearnedSkill(
    const character::CharacterData& character, int32_t skill_id);

// is_dslayer_job_born 0x4A8470
[[nodiscard]] bool IsDSlayerJobBorn(int32_t job);

// CUserLocal::GetTotalCHUC 0x149E280 walks equip positions 0 to -65
inline constexpr int16_t kUserLocalLastChucPosition = -65;
// The stars of the raw equips at 0 to last_position, an overall twice
[[nodiscard]] int32_t GetTotalChuc(const character::CharacterData& character,
                                   int16_t last_position);

// CSkillInfo::GetMultilateralBuff 0xCE1670 a3: the level value it sums
enum class MultilateralBuff : uint8_t {
  // y, while base STR reaches each skill's x
  kStance = 0,
  // z, while base DEX reaches it
  kResistance = 1,
  // u, while base LUK reaches it
  kEvasion = 2,
  // w, while STR, DEX and LUK all reach it
  kDamage = 3,
  // s, while STR, DEX and LUK all reach it (BasicStat max HP and MP)
  kMaxHpMp = 4,
};

// CSkillInfo::GetMultilateralBuff 0xCE1670, 0 for a job that is not Xenon
[[nodiscard]] int32_t GetMultilateralBuff(
    const character::CharacterData& character, MultilateralBuff buff);

// anIMPr entries kept per list, the client's vectors have no cap
inline constexpr size_t kMaxPsdImpr = 32;
inline constexpr size_t kMaxAdditionPsdImpr = 4;

// AdditionPsd (KMST layout, v162 has no nNBDamr and no stored nCostHPR)
struct AdditionPsd {
  int32_t cr = 0;
  int32_t cd_min = 0;
  int32_t cd_max = 0;
  int32_t ar = 0;
  int32_t dip_r = 0;
  int32_t pdam_r = 0;
  int32_t mdam_r = 0;
  int32_t bdam_r = 0;
  int32_t bpdam_r = 0;
  std::array<int32_t, kMaxAdditionPsdImpr> impr_values{};
  size_t impr_count = 0;
  int32_t cool_time_r = 0;
  int32_t target_plus = 0;
  int32_t reduce_force_r = 0;
  int32_t cost_mp_r = 0;
  // nEMCDamr, which v162 loads from mobCountDamR
  int32_t emc_dam_r = 0;

  // aIMPr, ignoreMobpdpR in the order the passives added it
  [[nodiscard]] std::span<const int32_t> impr() const {
    return std::span(impr_values).first(impr_count);
  }
};

// One mAdditionPsd (skill id key) or mWeaponPsd (weapon type key) entry
struct KeyedAdditionPsd {
  int32_t key = 0;
  AdditionPsd psd;
};

// Distinct listed skills one character's passives reach, 34 at most in v162
inline constexpr size_t kMaxAdditionPsds = 48;
// Distinct psdWT weapon types, 4 in v162
inline constexpr size_t kMaxWeaponPsds = 8;

// A skill and the level UpdatePassiveSkillData applies it at
struct ApplySkill {
  int32_t skill_id = 0;
  int32_t level = 0;
};

// What UpdatePassiveSkillData 0x152C360 reads besides the CharacterData
struct PassiveSkillContext {
  // GetGuildSkillArray at GetGuildSkillLevel, empty with no guild
  std::span<const ApplySkill> guild_skills;
  // Unix millis CUserLocal last built its farm list (SetFarmPassiveSkill)
  int64_t farm_potential_time = 0;
  // Per-skill session values the passive skill gates read, nullptr for none
  const skill::SkillValues* skill_values = nullptr;
};

// PassiveSkillData (KMST layout): every passive skill's level data summed
struct PassiveSkillData {
  int32_t mhp_r = 0;
  int32_t mmp_r = 0;
  int32_t mhp_x = 0;
  int32_t mmp_x = 0;
  int32_t cr = 0;
  int32_t cd_min = 0;
  int32_t cd_max = 0;
  int32_t acc_r = 0;
  int32_t eva_r = 0;
  int32_t ar = 0;
  int32_t er = 0;
  int32_t pdd_r = 0;
  int32_t mdd_r = 0;
  int32_t pd_r = 0;
  int32_t md_r = 0;
  int32_t dip_r = 0;
  int32_t pdam_r = 0;
  int32_t mdam_r = 0;
  int32_t bdam_r = 0;
  int32_t pad_r = 0;
  int32_t mad_r = 0;
  int32_t asr_r = 0;
  int32_t ter_r = 0;
  int32_t meso_r = 0;
  int32_t exp_r = 0;
  int32_t pad_x = 0;
  int32_t mad_x = 0;
  int32_t imd_r = 0;
  int32_t psd_jump = 0;
  int32_t psd_speed = 0;
  int32_t psd_speed_max = 0;
  int32_t pdd_x = 0;
  int32_t mdd_x = 0;
  int32_t acc_x = 0;
  int32_t eva_x = 0;
  int32_t str_x = 0;
  int32_t dex_x = 0;
  int32_t int_x = 0;
  int32_t luk_x = 0;
  int32_t action_speed = 0;
  int32_t str_fx = 0;
  int32_t dex_fx = 0;
  int32_t int_fx = 0;
  int32_t luk_fx = 0;
  int32_t pdd2mdd = 0;
  int32_t mdd2pdd = 0;
  int32_t acc2mp = 0;
  int32_t eva2hp = 0;
  int32_t str2dex = 0;
  int32_t dex2str = 0;
  int32_t int2luk = 0;
  int32_t luk2dex = 0;
  int32_t lv2pad = 0;
  int32_t lv2mad = 0;
  int32_t str_r = 0;
  int32_t dex_r = 0;
  int32_t luk_r = 0;
  int32_t int_r = 0;
  int32_t mdf = 0;
  int32_t lv2str = 0;
  int32_t lv2dex = 0;
  int32_t lv2int = 0;
  int32_t lv2luk = 0;
  int32_t stance_prop = 0;
  int32_t lv2mmp = 0;
  int32_t lv2mhp = 0;
  int32_t bpdam_r = 0;
  int32_t nbdam_r = 0;
  int32_t tower_dam_r = 0;
  int32_t minion_death_prop = 0;
  int32_t abnormal_dam_r = 0;
  int32_t acc2dam = 0;
  int32_t pdd2dam = 0;
  int32_t mdd2dam = 0;
  int32_t pdd2mdx = 0;
  int32_t mdd2pdx = 0;
  int32_t lv2pdam_x = 0;
  int32_t lv2mdam_x = 0;
  int32_t lv2dam_x = 0;
  int32_t sudden_death_r = 0;
  int32_t mhp2dam_x = 0;
  int32_t mmp2dam_x = 0;
  int32_t final_attack_dam_r = 0;
  // nEMCDamr, which v162 loads from mobCountDamR
  int32_t emc_dam_r = 0;
  int32_t dam_absorb_shield_r = 0;
  // +0x13C, the global part of GetTargetPlus 0x6C0270
  int32_t target_plus = 0;
  int32_t psd_inc_max_dam = 0;
  std::array<int32_t, kMaxPsdImpr> impr_values{};
  size_t impr_count = 0;
  std::array<KeyedAdditionPsd, kMaxAdditionPsds> addition_psds{};
  size_t addition_psd_count = 0;
  std::array<KeyedAdditionPsd, kMaxWeaponPsds> weapon_psds{};
  size_t weapon_psd_count = 0;

  // anIMPr, ignoreMobpdpR of the passives that apply to every skill
  [[nodiscard]] std::span<const int32_t> impr() const {
    return std::span(impr_values).first(impr_count);
  }
  // mAdditionPsd of one skill, nullptr when no passive lists it
  [[nodiscard]] const AdditionPsd* FindAdditionPsd(int32_t skill_id) const;
  // mWeaponPsd of one weapon type, nullptr when no passive lists it
  [[nodiscard]] const AdditionPsd* FindWeaponPsd(int32_t weapon_type) const;

  // CUserLocal::UpdatePassiveSkillData 0x152C360 for the form the user is in
  void Update(const character::CharacterData& character,
              const TemporaryStats& temporary,
              const PassiveSkillContext& context);
  // PassiveSkillData::RevisePassiveSkillData 0x6AE190
  void RevisePassiveSkillData();
};

// ForcedStat (CWvsContext::OnForcedStatSet 0x16CC730). 0 means not forced
struct ForcedStat {
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
  int32_t pad = 0;
  int32_t pdd = 0;
  int32_t mad = 0;
  int32_t mdd = 0;
  int32_t acc = 0;
  int32_t eva = 0;
  int32_t speed = 0;
  int32_t jump = 0;
  int32_t speed_max = 0;

  // ForcedStat::IsForced 0xD040F0
  [[nodiscard]] bool IsForced() const;
};

// KMST FIELDTYPE_PVP: item options count for nothing in this field type
inline constexpr int32_t kFieldTypePvp = 36;

// What item options depend on besides the items themselves
struct ItemOptionContext {
  // Unix millis, for the cash item option expiry
  int64_t now = 0;
  // The user's field type, 0 with no field
  int32_t field_type = 0;
  // n of CTS DispelItemOption (SecondaryStat +5820)
  int32_t dispel_item_option = 0;
  // n of CTS DispelItemOptionByField (SecondaryStat +5856)
  int32_t dispel_item_option_by_field = 0;
};

// EQUIPITEM nNoPotentialFieldtype, -1 unset: the item does nothing there
[[nodiscard]] bool IsNoPotentialFieldtype(const wz::ItemTemplate* item,
                                          int32_t field_type);

// The potential lines an equip applies, [first, last)
struct PotentialOptionLines {
  size_t first = 0;
  size_t last = 0;
};

// Lines 0-2 if IsReleased, 3-5 if IsAdditionalReleased, empty if all are 0
[[nodiscard]] PotentialOptionLines GetPotentialOptionLines(
    const item::ItemSlotEquip& equip);

// anItemIgnoreTargetDEF entries kept, the client's vector has no cap
inline constexpr size_t kMaxItemIgnoreTargetDef = 128;

// CUserLocal::ApplyItemOption 0x14DC9A0: the item totals PDamageForPvM takes
struct AttackItemOption {
  // nCriticalProb, incCr summed
  int32_t critical_prob = 0;
  // nCriticalDamage, the last positive incCDr (the client assigns, not adds)
  int32_t critical_damage = 0;
  // nTotalDAMr, equip nDamR and non-boss incDAMr
  int32_t total_dam_r = 0;
  // nBossDAMr, equip nBDR and boss incDAMr
  int32_t boss_dam_r = 0;
  std::array<int32_t, kMaxItemIgnoreTargetDef> item_ignore_target_def{};
  size_t item_ignore_target_def_count = 0;

  // anItemIgnoreTargetDEF, equip nIMDR and ignoreTargetDEF, in client order
  [[nodiscard]] std::span<const int32_t> ignore_target_def() const {
    return std::span(item_ignore_target_def)
        .first(item_ignore_target_def_count);
  }
  void SetFrom(const EquippedItems& equipped, const EquippedSetItems& sets,
               const ItemOptionContext& options);
};

// BasicStat (KMST layout): the stat window's totals
struct BasicStat {
  uint8_t gender = 0;
  int32_t level = 0;
  int32_t job = 0;
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
  int32_t pop = 0;
  int32_t mhp = 0;
  int32_t mmp = 0;
  int32_t pvp_damage = 0;
  int32_t charisma = 0;
  int32_t insight = 0;
  int32_t will = 0;
  int32_t craft = 0;
  int32_t sense = 0;
  int32_t charm = 0;
  int32_t attack_count_inc_by_equip = 0;
  // A worn item with an Additional or STAT_INC block, which is not applied
  bool item_addition = false;
  // BasicStat +204, a worn set's OptionToMob bonus, which is not applied
  bool set_item_mob_damage = false;

  // BasicStat::SetFrom 0xD22540. previous is the last SecondaryStat pass
  void SetFrom(const character::CharacterData& character,
               const EquippedItems& equipped, const EquippedSetItems& sets,
               const ForcedStat& forced, const TemporaryStats& temporary,
               const PassiveSkillData& psd, const SecondaryStat& previous,
               const ItemOptionContext& options);
  // BasicStat::GetHpUpByWill 0xD05550
  [[nodiscard]] int32_t GetHpUpByWill() const;
  // BasicStat::GetMpUpBySense 0xD05730
  [[nodiscard]] int32_t GetMpUpBySense() const;
  // BasicStat::GetTotalCHUC 0xD0F570: the stars of equip positions 0 to -64
  [[nodiscard]] static int32_t GetTotalChuc(
      const character::CharacterData& character);
  // BasicStat::GetHpUpByStarForce 0xD1EA90, Demon Avenger only
  [[nodiscard]] int32_t GetHpUpByStarForce(
      const character::CharacterData& character) const;
};

// Which derived layers a change invalidates. Each layer feeds the next
enum class StatLayer : uint8_t {
  kPassiveSkill = 0,
  kBasic = 1,
  kSecondary = 2,
};

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_BASIC_STAT_H_

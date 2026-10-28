#include "game/stat/basic_stat.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/character/job.h"
#include "game/character/level.h"
#include "game/character/non_combat_stat.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/skill_info.h"

namespace lonems::game::stat {

namespace {

using character::CharacterData;
using character::CharacterStat;
using item::BodyPart;
using skill::SkillId;

// BasicStat::SetFrom 0xD22540 adds these skills' x to the max HP and MP rate
constexpr auto kMhpMmpRateSkills = std::to_array<SkillId>({
    SkillId::kNoblesseEmpressShout,
    SkillId::kMichael0EmpressShout,
});
// BasicStat::SetFrom 0xD22540 adds these skills' x to BasicStat+12 (level)
constexpr auto kLevelBonusSkills = std::to_array<SkillId>({
    SkillId::kNoviceEmpressMight74,
    SkillId::kNoviceEmpressMight80,
});
// BasicStat::SetFrom 0xD22540 caps max HP and max MP here
constexpr int32_t kMaxBasicHpMp = 500'000;
// BasicStat::GetHpUpByWill 0xD05550 tables: 100 per 5 trait levels to 100
constexpr int32_t kTraitHpMpLevelStep = 5;
constexpr int32_t kTraitHpMpPerStep = 100;
constexpr int32_t kTraitHpMpMaxLevel = 100;
// BasicStat::SetFrom 0xD22540: a demon slayer's 1099xxx shield keeps its MP
constexpr int32_t kDemonShieldPrefix = 1099;
constexpr int32_t kItemIdThousands = 1000;
// PassiveSkillData::RevisePassiveSkillData 0x6AE190 caps PSD+116 (mesoR)
constexpr int32_t kMaxPsdMesoR = 100;
// is_dslayer_job_born 0x4A8470
constexpr int32_t kDemonBranch = 31;
constexpr int32_t kDemonBeginnerJob = 3001;
constexpr int32_t kJobBranchDivisor = 100;

using CTS = CharacterTemporaryStat;

// BasicStat::SetFrom 0xD22540: nPvPModeType 3 lifts the max HP cap
constexpr uint8_t kHighMaxHpPvpModeType = 3;
constexpr int32_t kMaxBasicHpHighPvpMode = 10'000'000;
// BasicStat::SetFrom 0xD22540: SpiritLink n bit 0x4 adds its skill's x rate
constexpr int32_t kSpiritLinkMaxHpMpFlag = 0x4;
// BasicStat::SetFrom 0xD22540 never takes SpiritLink's rate from this reason
constexpr SkillId kSpiritLinkExcludedReason = SkillId::kMercedes2SpiritSurge;
// sub_6DAC00 0x6DAC00: socket_state bit 0x10 << i marks socket i filled
constexpr int32_t kFilledSocketFlag = 0x10;
// UpdatePassiveSkillData 0x152C360 reads mCharacterPotentialSkill keys 1 to 3
constexpr uint8_t kFirstInnerAbilityPos = 1;
constexpr uint8_t kLastInnerAbilityPos = 3;

// BasicStat::GetHpUpByStarForce 0xD1EA90 jobs
constexpr auto kStarForceHpJobs = std::to_array<character::Job>({
    character::Job::kDAvenger,
    character::Job::kDAvenger2,
    character::Job::kDAvenger3,
    character::Job::kDAvenger4,
});
// GetHpUpByStarForce needs this skill learned
constexpr SkillId kStarForceHpSkill = SkillId::kDSlayerJrStarForceConversion;
// GetHpUpByStarForce: stars in (t[i], t[i + 1]] give rate[i] HP per star
constexpr auto kStarForceChucThresholds =
    std::to_array<int32_t>({0, 30, 70, 120, 180, 900});
constexpr auto kStarForceHpPerChuc =
    std::to_array<int32_t>({60, 85, 110, 135, 160});
// BasicStat::GetTotalCHUC 0xD0F570 walks equip positions 0 to -64
constexpr int16_t kLastChucPosition = -64;
constexpr int32_t kEquipCategoryDivisor = 10'000;

// CSkillInfo::GetMultilateralBuff 0xCE1670 skills, in its order
constexpr auto kMultilateralSkills = std::to_array<SkillId>({
    SkillId::kResHybridJrMultilateralI,
    SkillId::kResHybridMultilateralIi,
    SkillId::kResHybrid2MultilateralIii,
    SkillId::kResHybrid3MultilateralIv,
    SkillId::kResHybrid4MultilateralV,
    SkillId::kResHybrid4MultilateralVi,
});
// GetMultilateralBuff: the stat an unlearned step asks for
constexpr int32_t kMultilateralUnlearnedThreshold = 4999;

// psd 2 keeps a psdSkill passive's values on every skill as well
constexpr int32_t kPsdEverySkill = 2;

void PushImpr(std::span<int32_t> values, size_t& count, const int32_t value) {
  if (count < values.size()) {
    values[count++] = value;
  }
}

// The entry for key, added when missing, nullptr when the list is full
AdditionPsd* FindOrAddPsd(std::span<KeyedAdditionPsd> entries, size_t& count,
                          const int32_t key) {
  for (KeyedAdditionPsd& entry : entries.first(count)) {
    if (entry.key == key) {
      return &entry.psd;
    }
  }
  if (count == entries.size()) {
    return nullptr;
  }
  entries[count] = KeyedAdditionPsd{.key = key, .psd = {}};
  return &entries[count++].psd;
}

// SetPassiveSkillData adds level value plus offset, never below 0
void AddAtLeastZero(int32_t& total, const int32_t value) {
  total += std::max(0, value);
}

// SetPassiveSkillData 0x151D500, the mAdditionPsd loop: per listed skill
void AddAdditionPsd(PassiveSkillData& psd, const wz::SkillEntry& entry,
                    const wz::SkillLevelData& data) {
  for (const wz::AdditionPsdOffset& offset : entry.addition_psd()) {
    AdditionPsd* target =
        FindOrAddPsd(psd.addition_psds, psd.addition_psd_count, offset.key);
    if (target == nullptr) {
      continue;
    }
    AddAtLeastZero(target->cr, data.cr() + offset.cr);
    AddAtLeastZero(target->cd_min, data.critical_damage_min() + offset.cd_min);
    AddAtLeastZero(target->cd_max, data.critical_damage_max() + offset.cd_max);
    AddAtLeastZero(target->ar, data.ar() + offset.ar);
    AddAtLeastZero(target->dip_r, data.dam_r() + offset.dip_r);
    AddAtLeastZero(target->pdam_r, data.pd_r() + offset.pdam_r);
    AddAtLeastZero(target->mdam_r, data.md_r() + offset.mdam_r);
    AddAtLeastZero(target->bdam_r, data.bd_r() + offset.bdam_r);
    AddAtLeastZero(target->bpdam_r, data.bpd_r() + offset.bpdam_r);
    if (data.ignore_mobpdp_r() > 0 || offset.ignore_mobpdp_r > 0) {
      PushImpr(target->impr_values, target->impr_count,
               data.ignore_mobpdp_r() + offset.ignore_mobpdp_r);
    }
    AddAtLeastZero(target->cool_time_r,
                   data.cool_time_r() + offset.cool_time_r);
    AddAtLeastZero(target->target_plus,
                   data.target_plus() + offset.target_plus);
    AddAtLeastZero(target->reduce_force_r,
                   data.reduce_force_r() + offset.reduce_force_r);
    AddAtLeastZero(target->cost_mp_r, data.costmp_r() + offset.cost_mp_r);
    AddAtLeastZero(target->emc_dam_r,
                   data.mob_count_dam_r() + offset.emc_dam_r);
  }
}

// The same function's psdWT loop: only the offsets, no level value
void AddWeaponPsd(PassiveSkillData& psd, const wz::SkillEntry& entry) {
  for (const wz::AdditionPsdOffset& offset : entry.addition_weapon_psd()) {
    AdditionPsd* target =
        FindOrAddPsd(psd.weapon_psds, psd.weapon_psd_count, offset.key);
    if (target == nullptr) {
      continue;
    }
    AddAtLeastZero(target->cr, offset.cr);
    AddAtLeastZero(target->cd_min, offset.cd_min);
    AddAtLeastZero(target->cd_max, offset.cd_max);
    AddAtLeastZero(target->ar, offset.ar);
    AddAtLeastZero(target->dip_r, offset.dip_r);
    AddAtLeastZero(target->pdam_r, offset.pdam_r);
    AddAtLeastZero(target->mdam_r, offset.mdam_r);
    AddAtLeastZero(target->bdam_r, offset.bdam_r);
    AddAtLeastZero(target->bpdam_r, offset.bpdam_r);
    if (offset.ignore_mobpdp_r > 0) {
      PushImpr(target->impr_values, target->impr_count, offset.ignore_mobpdp_r);
    }
  }
}

void AddPassive(PassiveSkillData& psd, const wz::SkillEntry& entry,
                const wz::SkillLevelData& data) {
  // With a psdSkill list these reach only the listed skills, unless psd is 2
  if (entry.addition_psd().empty() || entry.psd() == kPsdEverySkill) {
    psd.cr += data.cr();
    psd.cd_min += data.critical_damage_min();
    psd.cd_max += data.critical_damage_max();
    psd.ar += data.ar();
    psd.dip_r += data.dam_r();
    psd.pdam_r += data.pd_r();
    psd.mdam_r += data.md_r();
    psd.bdam_r += data.bd_r();
    psd.bpdam_r += data.bpd_r();
    if (data.ignore_mobpdp_r() > 0) {
      PushImpr(psd.impr_values, psd.impr_count, data.ignore_mobpdp_r());
    }
    psd.emc_dam_r += data.mob_count_dam_r();
    psd.dam_absorb_shield_r += data.dam_absorb_shield_r();
  }
  psd.nbdam_r += data.nbd_r();
  psd.tower_dam_r += data.td_r();
  psd.minion_death_prop += data.minion_death_prop();
  psd.abnormal_dam_r += data.abnormal_dam_r();
  psd.acc2dam += data.acc2dam();
  psd.pdd2dam += data.pdd2dam();
  psd.mdd2dam += data.mdd2dam();
  psd.lv2pdam_x += data.lv2pd_x();
  psd.lv2mdam_x += data.lv2md_x();
  psd.lv2dam_x += data.lv2dam_x();
  psd.sudden_death_r += data.sudden_death_r();
  psd.mhp2dam_x += data.mhp2dam_x();
  psd.mmp2dam_x += data.mmp2dam_x();
  psd.final_attack_dam_r += data.final_attack_dam_r();
  psd.psd_inc_max_dam += data.psd_inc_max_dam();
  psd.mhp_r += data.mhp_r();
  psd.mmp_r += data.mmp_r();
  psd.mhp_x += data.mhp_x();
  psd.mmp_x += data.mmp_x();
  psd.acc_r += data.acc_r();
  psd.eva_r += data.eva_r();
  psd.er += data.er();
  psd.pdd_r += data.pdd_r();
  psd.mdd_r += data.mdd_r();
  psd.pd_r += data.pdr_lower();
  psd.pad_r += data.pad_r();
  psd.mad_r += data.mad_r();
  psd.asr_r += data.asr_r();
  psd.ter_r += data.ter_r();
  psd.meso_r += data.meso_r();
  psd.exp_r += data.exp_r();
  psd.pad_x += data.pad_x();
  psd.mad_x += data.mad_x();
  psd.imd_r += data.ignore_mob_dam_r();
  psd.psd_jump += data.psd_jump();
  psd.psd_speed += data.psd_speed();
  psd.psd_speed_max += data.speed_max();
  psd.pdd_x += data.pdd_x();
  psd.mdd_x += data.mdd_x();
  psd.acc_x += data.acc_x();
  psd.eva_x += data.eva_x();
  psd.str_x += data.str_x();
  psd.dex_x += data.dex_x();
  psd.int_x += data.int_x();
  psd.luk_x += data.luk_x();
  psd.str_fx += data.str_fx();
  psd.dex_fx += data.dex_fx();
  psd.int_fx += data.int_fx();
  psd.luk_fx += data.luk_fx();
  psd.acc2mp += data.acc2mp();
  psd.eva2hp += data.eva2hp();
  psd.str2dex += data.str2dex();
  psd.dex2str += data.dex2str();
  psd.int2luk += data.int2luk();
  psd.luk2dex += data.luk2dex();
  psd.lv2pad += data.lv2pad();
  psd.lv2mad += data.lv2mad();
  psd.str_r += data.str_r();
  psd.dex_r += data.dex_r();
  psd.luk_r += data.luk_r();
  psd.int_r += data.int_r();
  psd.mdf += data.mdf();
  psd.lv2str += data.lv2str();
  psd.lv2dex += data.lv2dex();
  psd.lv2int += data.lv2int();
  psd.lv2luk += data.lv2luk();
  psd.stance_prop += data.stance_prop();
  psd.lv2mmp += data.lv2mmp();
  psd.lv2mhp += data.lv2mhp();
}

// The client's int arithmetic: a * b / 100, truncated toward zero
int32_t Percent(const int32_t value, const int32_t rate) {
  return static_cast<int32_t>(static_cast<int64_t>(value) * rate / 100);
}

int32_t TraitHpMp(const int32_t trait_level) {
  if (trait_level > kTraitHpMpMaxLevel) {
    return 0;
  }
  return trait_level / kTraitHpMpLevelStep * kTraitHpMpPerStep;
}

wz::SkillLevelData LearnedLevelData(const CharacterData& character,
                                    const SkillId skill_id) {
  const wz::SkillEntry* entry = nullptr;
  const int32_t level =
      GetSkillLevel(character, skill::SkillIdValue(skill_id), &entry);
  if (entry == nullptr || level <= 0) {
    return {};
  }
  return entry->GetLevelData(level);
}

// 0x5B15E0, named is_kinesis_job in the IDB, tests for Kanna in v162.4
bool IsKannaJob(const int32_t job) {
  return character::IsJobBranch(job, character::Job::kKanna) ||
         job == character::JobId(character::Job::kKannaJr);
}

// CSkillInfo::GetSkillLevel 0xCDA730: maxLevel, plus nCombatOrders if flagged
int32_t CapSkillLevel(const CharacterData& character,
                      const wz::SkillEntry& skill, const int32_t level) {
  int32_t max_level = skill.max_level();
  if (skill.combat_orders()) {
    max_level += character.ex().combat_orders;
  }
  max_level = std::min(max_level, skill.level_count());
  return std::max(std::min(level + character.ex().skill_level_bonus, max_level),
                  0);
}

bool IsPetWearPart(const int16_t part) {
  return part == static_cast<int16_t>(BodyPart::kPetWear) ||
         part == static_cast<int16_t>(BodyPart::kPetWear2) ||
         part == static_cast<int16_t>(BodyPart::kPetWear3);
}

// BasicStatRateOption, what ApplyItemOptionR 0xD09F70 adds the rates to
struct BasicStatRateOption {
  int32_t str_r = 0;
  int32_t dex_r = 0;
  int32_t int_r = 0;
  int32_t luk_r = 0;
  int32_t mhp_r = 0;
  int32_t mmp_r = 0;
};

// BasicStat::ApplyItemOption 0xD09C60: level * incSTRlv / 10, truncated
constexpr int32_t kLevelsPerStatPoint = 10;

const wz::ItemOptionLevelData* FindItemOptionLevel(const int32_t option,
                                                   const int32_t level) {
  if (option == 0) {
    return nullptr;
  }
  return wz::ItemOptionInfo::Get().GetItemOptionLevelData(option, level);
}

// BasicStat::ApplyItemOption 0xD09C60 and ApplyItemOptionR 0xD09F70
void ApplyItemOption(BasicStat& basic, BasicStatRateOption& rate,
                     const wz::ItemOptionLevelData* data, const bool no_mana,
                     const bool kanna) {
  if (data == nullptr) {
    return;
  }
  using wz::ItemOptionLevelInt;
  for (const wz::ItemOptionValue& entry : data->values().all()) {
    const int32_t value = entry.value;
    switch (entry.field) {
      case ItemOptionLevelInt::kIncStr:
        basic.str += value;
        break;
      case ItemOptionLevelInt::kIncDex:
        basic.dex += value;
        break;
      case ItemOptionLevelInt::kIncInt:
        basic.int_ += value;
        break;
      case ItemOptionLevelInt::kIncLuk:
        basic.luk += value;
        break;
      case ItemOptionLevelInt::kIncMhp:
        basic.mhp += value;
        break;
      case ItemOptionLevelInt::kIncMmp:
        if (!no_mana) {
          basic.mmp += value;
        }
        if (kanna) {
          basic.mhp += value;
        }
        break;
      case ItemOptionLevelInt::kIncStrLv:
        basic.str += basic.level * value / kLevelsPerStatPoint;
        break;
      case ItemOptionLevelInt::kIncDexLv:
        basic.dex += basic.level * value / kLevelsPerStatPoint;
        break;
      case ItemOptionLevelInt::kIncIntLv:
        basic.int_ += basic.level * value / kLevelsPerStatPoint;
        break;
      case ItemOptionLevelInt::kIncLukLv:
        basic.luk += basic.level * value / kLevelsPerStatPoint;
        break;
      case ItemOptionLevelInt::kIncStrR:
        rate.str_r += value;
        break;
      case ItemOptionLevelInt::kIncDexR:
        rate.dex_r += value;
        break;
      case ItemOptionLevelInt::kIncIntR:
        rate.int_r += value;
        break;
      case ItemOptionLevelInt::kIncLukR:
        rate.luk_r += value;
        break;
      case ItemOptionLevelInt::kIncMhpR:
        rate.mhp_r += value;
        break;
      case ItemOptionLevelInt::kIncMmpR:
        if (!no_mana) {
          rate.mmp_r += value;
        }
        break;
      default:
        break;
    }
  }
}

// sub_D0A200: a cash item's STR, DEX, INT and LUK options
void ApplyCashItemOption(BasicStat& basic, const item::CashItemOption& cash,
                         const int64_t now) {
  if (!cash.IsActive(now)) {
    return;
  }
  for (const int32_t option : cash.options) {
    const int32_t value = item::CashItemOption::GetCashItemOptionValue(option);
    switch (item::CashItemOption::GetCashItemOptionType(option)) {
      case item::CashItemOptionType::kInt:
        basic.int_ += value;
        break;
      case item::CashItemOptionType::kDex:
        basic.dex += value;
        break;
      case item::CashItemOptionType::kStr:
        basic.str += value;
        break;
      case item::CashItemOptionType::kLuk:
        basic.luk += value;
        break;
      default:
        break;
    }
  }
}

// sub_D1E560 0xD1E560 and sub_D1E860 0xD1E860: one nebulite of an equip
void ApplySocketOption(BasicStat& basic, BasicStatRateOption& rate,
                       const wz::ItemOptionLevelData* data, const bool no_mana,
                       const bool kanna) {
  if (data == nullptr) {
    return;
  }
  basic.str += data->inc_str();
  basic.dex += data->inc_dex();
  basic.int_ += data->inc_int();
  basic.luk += data->inc_luk();
  basic.mhp += data->inc_mhp();
  if (!no_mana) {
    basic.mmp += data->inc_mmp();
  }
  // sub_D1E560 adds a Kanna's incMHP a second time, not its incMMP
  if (kanna) {
    basic.mhp += data->inc_mhp();
  }
  rate.str_r += data->inc_str_r();
  rate.dex_r += data->inc_dex_r();
  rate.int_r += data->inc_int_r();
  rate.luk_r += data->inc_luk_r();
  rate.mhp_r += data->inc_mhp_r();
  if (!no_mana) {
    rate.mmp_r += data->inc_mmp_r();
  }
}

}  // namespace

bool IsNoPotentialFieldtype(const wz::ItemTemplate* item,
                            const int32_t field_type) {
  return item != nullptr &&
         item->info_ints().Has(wz::ItemInfoInt::kNoPotentialFieldtype) &&
         item->no_potential_fieldtype() == field_type;
}

namespace {

void PushIgnoreTargetDef(AttackItemOption& out, const int32_t value) {
  if (out.item_ignore_target_def_count < out.item_ignore_target_def.size()) {
    out.item_ignore_target_def[out.item_ignore_target_def_count++] = value;
  }
}

// sub_14D6D80: a boss line's incDAMr counts against bosses, any sign
void AddItemOptionDamR(AttackItemOption& out,
                       const wz::ItemOptionLevelData& data) {
  const int32_t dam_r = data.inc_dam_r();
  if (data.boss() > 0) {
    out.boss_dam_r += dam_r;
  } else if (dam_r > 0) {
    out.total_dam_r += dam_r;
  }
}

// sub_14D6D80: one potential or soul line of an equip
void ApplyAttackItemOption(AttackItemOption& out,
                           const wz::ItemOptionLevelData* data) {
  if (data == nullptr) {
    return;
  }
  if (data->inc_cr() > 0) {
    out.critical_prob += data->inc_cr();
  }
  if (data->inc_cd_r() > 0) {
    out.critical_damage = data->inc_cd_r();
  }
  AddItemOptionDamR(out, *data);
  if (data->ignore_target_def() > 0) {
    PushIgnoreTargetDef(out, data->ignore_target_def());
  }
}

// CUserLocal::ApplySetItemOption 0x14D6C10, the level indexes aLevelData raw
void ApplySetItemOption(AttackItemOption& out, const int32_t option,
                        const int32_t level) {
  const wz::ItemOptionLevelData* data = FindItemOptionLevel(option, level);
  if (data == nullptr) {
    return;
  }
  if (data->ignore_target_def() > 0) {
    PushIgnoreTargetDef(out, data->ignore_target_def());
  }
  AddItemOptionDamR(out, *data);
}

// One raw part -1 to -65 of CUserLocal::ApplyItemOption 0x14DC9A0
void ApplyAttackEquip(AttackItemOption& out, const EquippedItem& worn,
                      const ItemOptionContext& options,
                      const bool item_options) {
  const item::ItemSlotEquip& equip = *worn.equip;
  out.total_dam_r += equip.item.dam_r;
  out.boss_dam_r += equip.item.bdr;
  if (equip.item.imdr != 0) {
    PushIgnoreTargetDef(out, equip.item.imdr);
  }
  if (!equip.IsReleased() && !equip.IsAdditionalReleased()) {
    return;
  }
  if (worn.item == nullptr ||
      IsNoPotentialFieldtype(worn.item, options.field_type) || !item_options) {
    return;
  }
  const EquippedItemOptions& lines = worn.options;
  for (size_t line = lines.first_line; line < lines.last_line; ++line) {
    ApplyAttackItemOption(out, lines.lines[line]);
  }
  ApplyAttackItemOption(out, lines.soul);
}

// Line nodes at GetItemPotentialOptionLevel 0x9877E0, the soul on part 11
EquippedItemOptions FindEquippedItemOptions(const item::ItemSlotEquip& equip,
                                            const wz::ItemTemplate* item,
                                            const int16_t part,
                                            const bool cash) {
  EquippedItemOptions out;
  if (item == nullptr) {
    return out;
  }
  const PotentialOptionLines lines = GetPotentialOptionLines(equip);
  out.first_line = static_cast<uint8_t>(lines.first);
  out.last_line = static_cast<uint8_t>(lines.last);
  if (lines.first < lines.last) {
    const item::PotentialOptionLevels levels =
        item::GetItemPotentialOptionLevel(equip, item);
    for (size_t line = lines.first; line < lines.last; ++line) {
      out.lines[line] =
          FindItemOptionLevel(equip.GetPotentialOption(line), levels[line]);
    }
  }
  if (!cash && part == static_cast<int16_t>(BodyPart::kWeapon)) {
    out.soul = FindItemOptionLevel(equip.option.soul_option,
                                   item::GetSoulOptionLevel(*item));
  }
  for (size_t socket = 0; socket < out.sockets.size(); ++socket) {
    if ((equip.option.socket_state & (kFilledSocketFlag << socket)) != 0) {
      out.sockets[socket] = wz::ItemOptionInfo::Get().GetSocketOption(
          equip.option.sockets[socket]);
    }
  }
  return out;
}

}  // namespace

void AttackItemOption::SetFrom(const EquippedItems& equipped,
                               const EquippedSetItems& sets,
                               const ItemOptionContext& options) {
  *this = {};
  if (options.field_type == kFieldTypePvp) {
    return;
  }
  const bool item_options = options.dispel_item_option <= 0 &&
                            options.dispel_item_option_by_field <= 0;
  const std::span<const EquippedItem> left_out = equipped.left_out();
  size_t next_left_out = 0;
  for (const EquippedItem& worn : equipped.view()) {
    if (worn.cash) {
      continue;
    }
    for (; next_left_out < left_out.size() &&
           left_out[next_left_out].part < worn.part;
         ++next_left_out) {
      ApplyAttackEquip(*this, left_out[next_left_out], options, item_options);
    }
    ApplyAttackEquip(*this, worn, options, item_options);
  }
  for (; next_left_out < left_out.size(); ++next_left_out) {
    ApplyAttackEquip(*this, left_out[next_left_out], options, item_options);
  }
  for (const EquippedSetItem& set : sets.view()) {
    for (const wz::SetItemEffect& effect : set.info->effects) {
      if (effect.count > set.count) {
        continue;
      }
      for (const wz::SetItemOption& option : effect.options) {
        ApplySetItemOption(*this, option.option, option.level);
      }
    }
  }
}

// BasicStat::SetFrom 0xD22540 and SecondaryStat::SetFrom 0xD1F470
PotentialOptionLines GetPotentialOptionLines(const item::ItemSlotEquip& equip) {
  PotentialOptionLines lines{
      .first = equip.IsReleased() ? 0 : item::kMainPotentialOptionCount,
      .last = equip.IsAdditionalReleased() ? item::kPotentialOptionCount
                                           : item::kMainPotentialOptionCount,
  };
  while (lines.first < lines.last &&
         equip.GetPotentialOption(lines.first) == 0) {
    ++lines.first;
  }
  while (lines.last > lines.first &&
         equip.GetPotentialOption(lines.last - 1) == 0) {
    --lines.last;
  }
  return lines;
}

const EquippedItem* EquippedItems::Find(const int16_t part,
                                        const bool cash) const {
  for (const EquippedItem& item : view()) {
    if (item.part == part && item.cash == cash) {
      return &item;
    }
  }
  return nullptr;
}

EquippedItems GetRealEquip(const CharacterData& character, const int64_t now) {
  EquippedItems out;
  const inventory::Inventory& equips =
      character.inventory(inventory::InventoryType::kEquip);
  const bool zero_beta = character::IsZeroJob(character.character_stat().job) &&
                         character.zero_info().is_beta;
  const int16_t android = static_cast<int16_t>(BodyPart::kAndroid);
  const bool has_android =
      equips.Find(static_cast<int16_t>(-android)) != nullptr;
  const int64_t pendant_expire = character.ex().equip_ext_expire;
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  for (const bool cash : {false, true}) {
    for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
      const int16_t position = static_cast<int16_t>(
          cash ? -(inventory::kCashEquipOffset + part) : -part);
      const inventory::InventoryItem* slot = equips.Find(position);
      if (slot == nullptr) {
        continue;
      }
      const auto* equip = std::get_if<item::ItemSlotEquip>(&slot->item);
      if (equip == nullptr) {
        continue;
      }
      const wz::ItemTemplate* item = items.GetItem(equip->base.item_id);
      const EquippedItem worn{
          .equip = equip,
          .item = item,
          .part = part,
          .cash = cash,
          .zero_beta_hidden = zero_beta && cash && !IsPetWearPart(part),
          .options = FindEquippedItemOptions(*equip, item, part, cash),
      };
      // BasicStat::SetFrom 0xD22540 checks these two on the normal parts only
      if (!cash && ((part == static_cast<int16_t>(BodyPart::kPendant2) &&
                     pendant_expire < now) ||
                    (part == static_cast<int16_t>(BodyPart::kMachineHeart) &&
                     !has_android))) {
        out.left_out_items[out.left_out_count++] = worn;
        continue;
      }
      out.items[out.count++] = worn;
    }
  }
  return out;
}

EquippedSetItems CheckEquippedSetItem(const EquippedItems& equipped) {
  EquippedSetItems out;
  // One bit per part of each set already filled, parallel to out.sets
  std::array<uint64_t, kMaxEquippedSetItems> filled{};
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  for (const EquippedItem& worn : equipped.view()) {
    if (worn.item == nullptr || worn.item->set_item_id() == 0) {
      continue;
    }
    const wz::SetItemInfo* info =
        items.GetSetItemInfo(worn.item->set_item_id());
    if (info == nullptr) {
      continue;
    }
    size_t index = 0;
    while (index < out.count && out.sets[index].info != info) {
      ++index;
    }
    if (index == out.count) {
      out.sets[out.count++] = EquippedSetItem{.info = info, .count = 0};
    }
    const int32_t item_id = worn.equip->base.item_id;
    size_t part_index = 0;
    for (; part_index < info->items.size(); ++part_index) {
      if (std::ranges::contains(info->items[part_index].item_ids, item_id)) {
        break;
      }
    }
    if (part_index < info->items.size() && part_index < 64) {
      const uint64_t bit = uint64_t{1} << part_index;
      if ((filled[index] & bit) != 0) {
        continue;
      }
      filled[index] |= bit;
    }
    ++out.sets[index].count;
  }
  return out;
}

int32_t GetSkillLevel(const CharacterData& character, const int32_t skill_id,
                      const wz::SkillEntry** entry) {
  *entry = nullptr;
  for (const character::SkillRecord& record : character.skill_records()) {
    if (record.skill_id != skill_id) {
      continue;
    }
    if (record.level <= 0) {
      return 0;
    }
    const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
    if (skill == nullptr) {
      return 0;
    }
    *entry = skill;
    return CapSkillLevel(character, *skill, record.level);
  }
  return 0;
}

bool IsDSlayerJobBorn(const int32_t job) {
  return job / kJobBranchDivisor == kDemonBranch || job == kDemonBeginnerJob;
}

void PassiveSkillData::Update(const CharacterData& character) {
  *this = {};
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  for (const character::SkillRecord& record : character.skill_records()) {
    if (record.level <= 0) {
      continue;
    }
    const wz::SkillEntry* entry = skills.GetSkill(record.skill_id);
    if (entry == nullptr || !entry->passive()) {
      continue;
    }
    const int32_t level = CapSkillLevel(character, *entry, record.level);
    if (level <= 0) {
      continue;
    }
    const wz::SkillLevelData data = entry->GetLevelData(level);
    AddPassive(*this, *entry, data);
    AddAdditionPsd(*this, *entry, data);
    AddWeaponPsd(*this, *entry);
  }
  // Inner abilities apply whatever their psd flag, capped at maxLevel only
  const std::span<const character::CharacterPotentialSkill> abilities =
      character.records().character_potential_skills;
  for (uint8_t pos = kFirstInnerAbilityPos; pos <= kLastInnerAbilityPos;
       ++pos) {
    const auto ability = std::ranges::find(
        abilities, pos, &character::CharacterPotentialSkill::pos);
    if (ability == abilities.end() || ability->skill_id <= 0 ||
        ability->skill_level == 0) {
      continue;
    }
    const wz::SkillEntry* entry = skills.GetSkill(ability->skill_id);
    if (entry == nullptr) {
      continue;
    }
    const int32_t level = std::max(
        std::min(entry->max_level(), int32_t{ability->skill_level}), 0);
    const wz::SkillLevelData data = entry->GetLevelData(level);
    AddPassive(*this, *entry, data);
    AddAdditionPsd(*this, *entry, data);
    AddWeaponPsd(*this, *entry);
  }
  RevisePassiveSkillData();
}

const AdditionPsd* PassiveSkillData::FindAdditionPsd(
    const int32_t skill_id) const {
  for (const KeyedAdditionPsd& entry :
       std::span(addition_psds).first(addition_psd_count)) {
    if (entry.key == skill_id) {
      return &entry.psd;
    }
  }
  return nullptr;
}

const AdditionPsd* PassiveSkillData::FindWeaponPsd(
    const int32_t weapon_type) const {
  for (const KeyedAdditionPsd& entry :
       std::span(weapon_psds).first(weapon_psd_count)) {
    if (entry.key == weapon_type) {
      return &entry.psd;
    }
  }
  return nullptr;
}

void PassiveSkillData::RevisePassiveSkillData() {
  meso_r = std::clamp(meso_r, 0, kMaxPsdMesoR);
}

bool ForcedStat::IsForced() const {
  return str > 0 || dex > 0 || int_ > 0 || luk > 0 || pad > 0 || pdd > 0 ||
         mad > 0 || mdd > 0 || acc > 0 || eva > 0 || speed > 0 || jump > 0 ||
         speed_max > 0;
}

int32_t BasicStat::GetHpUpByWill() const { return TraitHpMp(will); }

int32_t BasicStat::GetMpUpBySense() const { return TraitHpMp(sense); }

int32_t BasicStat::GetTotalChuc(const CharacterData& character) {
  const inventory::Inventory& equips =
      character.inventory(inventory::InventoryType::kEquip);
  const bool zero = character::IsZeroJob(character.character_stat().job);
  const int16_t shield = static_cast<int16_t>(BodyPart::kShield);
  int32_t total = 0;
  for (int16_t position = 0; position >= kLastChucPosition; --position) {
    if (zero && position == -shield) {
      continue;
    }
    const inventory::InventoryItem* slot = equips.Find(position);
    if (slot == nullptr) {
      continue;
    }
    const auto* equip = std::get_if<item::ItemSlotEquip>(&slot->item);
    if (equip == nullptr) {
      continue;
    }
    const int32_t category = equip->base.item_id / kEquipCategoryDivisor;
    const int32_t times =
        category == static_cast<int32_t>(item::EquipCategory::kLongcoat) ? 2
                                                                         : 1;
    total += times * equip->option.chuc;
  }
  return total;
}

int32_t BasicStat::GetHpUpByStarForce(const CharacterData& character) const {
  if (!std::ranges::contains(kStarForceHpJobs, job, character::JobId)) {
    return 0;
  }
  const wz::SkillEntry* entry = nullptr;
  if (GetSkillLevel(character, skill::SkillIdValue(kStarForceHpSkill),
                    &entry) == 0 ||
      entry == nullptr) {
    return 0;
  }
  const int32_t total = GetTotalChuc(character);
  for (size_t i = 0; i < kStarForceHpPerChuc.size(); ++i) {
    if (kStarForceChucThresholds[i] < total &&
        total <= kStarForceChucThresholds[i + 1]) {
      return total * kStarForceHpPerChuc[i];
    }
  }
  return 0;
}

int32_t GetMultilateralBuff(const CharacterData& character,
                            const MultilateralBuff buff) {
  const CharacterStat& stat = character.character_stat();
  if (!character::IsXenonJob(stat.job)) {
    return 0;
  }
  std::array<int32_t, kMultilateralSkills.size()> thresholds{};
  std::array<int32_t, kMultilateralSkills.size()> values{};
  for (size_t i = 0; i < kMultilateralSkills.size(); ++i) {
    thresholds[i] = kMultilateralUnlearnedThreshold;
    const wz::SkillLevelData data =
        LearnedLevelData(character, kMultilateralSkills[i]);
    if (!data.valid()) {
      continue;
    }
    thresholds[i] = data.x();
    switch (buff) {
      case MultilateralBuff::kStance:
        values[i] = data.y();
        break;
      case MultilateralBuff::kResistance:
        values[i] = data.z();
        break;
      case MultilateralBuff::kEvasion:
        values[i] = data.u();
        break;
      case MultilateralBuff::kDamage:
        values[i] = data.w();
        break;
      case MultilateralBuff::kMaxHpMp:
        values[i] = data.s();
        break;
    }
  }
  int32_t total = 0;
  for (size_t i = 0; i < kMultilateralSkills.size(); ++i) {
    const int32_t need = thresholds[i];
    bool reached = false;
    switch (buff) {
      case MultilateralBuff::kStance:
        reached = stat.str >= need;
        break;
      case MultilateralBuff::kResistance:
        reached = stat.dex >= need;
        break;
      case MultilateralBuff::kEvasion:
        reached = stat.luk >= need;
        break;
      case MultilateralBuff::kDamage:
      case MultilateralBuff::kMaxHpMp:
        reached = stat.str >= need && stat.dex >= need && stat.luk >= need;
        break;
    }
    if (!reached) {
      break;
    }
    total += values[i];
  }
  return total;
}

void BasicStat::SetFrom(const CharacterData& character,
                        const EquippedItems& equipped,
                        const EquippedSetItems& sets, const ForcedStat& forced,
                        const TemporaryStats& temporary,
                        const PassiveSkillData& psd,
                        const ItemOptionContext& options) {
  const CharacterStat& stat = character.character_stat();
  gender = stat.gender;
  level = stat.level;
  job = stat.job;
  str = stat.str;
  dex = stat.dex;
  int_ = stat.int_;
  luk = stat.luk;
  pop = stat.pop;
  mhp = stat.max_hp;
  mmp = stat.max_mp;
  charisma = character::NonCombatStatLevelFromExp(stat.charisma_exp);
  insight = character::NonCombatStatLevelFromExp(stat.insight_exp);
  will = character::NonCombatStatLevelFromExp(stat.will_exp);
  sense = character::NonCombatStatLevelFromExp(stat.sense_exp);
  charm = character::NonCombatStatLevelFromExp(stat.charm_exp);
  pvp_damage = 0;
  attack_count_inc_by_equip = 0;

  const bool no_mana = character::IsNoManaJob(job);
  const bool kanna = IsKannaJob(job);
  int32_t mhp_rate = 0;
  int32_t mmp_rate = 0;
  for (const SkillId skill_id : kMhpMmpRateSkills) {
    const wz::SkillLevelData data = LearnedLevelData(character, skill_id);
    mhp_rate += data.x();
    mmp_rate += data.x();
  }
  for (const SkillId skill_id : kLevelBonusSkills) {
    level += LearnedLevelData(character, skill_id).x();
  }

  int32_t str_rate = 0;
  int32_t dex_rate = 0;
  int32_t int_rate = 0;
  int32_t luk_rate = 0;
  int32_t equip_craft = 0;
  BasicStatRateOption option_rate;
  const bool item_options = options.dispel_item_option == 0 &&
                            options.dispel_item_option_by_field == 0 &&
                            options.field_type != kFieldTypePvp;
  for (const EquippedItem& worn : equipped.view()) {
    const item::ItemSlotEquipBase& equip = worn.equip->item;
    str_rate += equip.stat_r;
    dex_rate += equip.stat_r;
    int_rate += equip.stat_r;
    luk_rate += equip.stat_r;
    if (IsNoPotentialFieldtype(worn.item, options.field_type) ||
        equip.durability == 0 || worn.equip->IsVestige() ||
        worn.zero_beta_hidden) {
      continue;
    }
    str += equip.str;
    int_ += equip.int_;
    dex += equip.dex;
    luk += equip.luk;
    mhp += equip.max_hp;
    const bool demon_shield =
        worn.equip->base.item_id / kItemIdThousands == kDemonShieldPrefix &&
        IsDSlayerJobBorn(job);
    if (!no_mana || demon_shield) {
      mmp += equip.max_mp;
    }
    // A Kanna turns positive MP from equips and sets into HP
    if (kanna && equip.max_mp > 0) {
      mhp += equip.max_mp;
    }
    equip_craft += equip.craft;
    pvp_damage += equip.pvp_damage;
    if (worn.equip->base.IsCashItem()) {
      ApplyCashItemOption(*this, worn.equip->cash_item_option, options.now);
    }
    if (worn.item == nullptr) {
      continue;
    }
    mhp_rate += worn.item->inc_mh_pr();
    if (!no_mana) {
      mmp_rate += worn.item->inc_mm_pr();
    }
    if (kanna && worn.item->inc_mm_pr() > 0) {
      mhp_rate += worn.item->inc_mm_pr();
    }
    if (!item_options) {
      continue;
    }
    const EquippedItemOptions& lines = worn.options;
    ApplyItemOption(*this, option_rate, lines.soul, no_mana, kanna);
    for (const wz::ItemOptionLevelData* socket : lines.sockets) {
      ApplySocketOption(*this, option_rate, socket, no_mana, kanna);
    }
    // A Zero weapon's lines count twice, once per weapon form
    const bool weapon =
        !worn.cash && worn.part == static_cast<int16_t>(BodyPart::kWeapon);
    const int32_t times =
        weapon && item::IsZeroWeaponItem(worn.equip->base.item_id) ? 2 : 1;
    for (size_t line = lines.first_line; line < lines.last_line; ++line) {
      for (int32_t i = 0; i < times; ++i) {
        ApplyItemOption(*this, option_rate, lines.lines[line], no_mana, kanna);
      }
    }
  }
  str_rate += option_rate.str_r;
  dex_rate += option_rate.dex_r;
  int_rate += option_rate.int_r;
  luk_rate += option_rate.luk_r;
  mhp_rate += option_rate.mhp_r;
  mmp_rate += option_rate.mmp_r;

  for (const EquippedSetItem& set : sets.view()) {
    for (const wz::SetItemEffect& effect : set.info->effects) {
      if (effect.count > set.count) {
        continue;
      }
      str += effect.inc_all_stat + effect.inc_str;
      int_ += effect.inc_all_stat + effect.inc_int;
      dex += effect.inc_all_stat + effect.inc_dex;
      luk += effect.inc_all_stat + effect.inc_luk;
      mhp += effect.inc_mhp;
      if (!no_mana) {
        mmp += effect.inc_mmp;
      }
      if (kanna && effect.inc_mmp > 0) {
        mhp += effect.inc_mmp;
      }
      mhp_rate += effect.inc_mhp_r;
      if (!no_mana) {
        mmp_rate += effect.inc_mmp_r;
      }
      if (kanna && effect.inc_mmp_r > 0) {
        mhp_rate += effect.inc_mmp_r;
      }
      pvp_damage += effect.inc_pvp_damage;
    }
  }
  // BasicStat::ApplyCoreAura 0xD0A320
  const character::CoreAura& aura = character.ex().core_aura;
  str += aura.str;
  dex += aura.dex;
  int_ += aura.int_;
  luk += aura.luk;
  craft = character::NonCombatStatLevelFromExp(stat.craft_exp + equip_craft +
                                               temporary.GetValue(CTS::kCraft));

  const int32_t stat_level = stat.level;
  str += psd.str_x + Percent(psd.lv2str, stat_level);
  dex += psd.dex_x + Percent(psd.lv2dex, stat_level);
  int_ += psd.int_x + Percent(psd.lv2int, stat_level);
  luk += psd.luk_x + Percent(psd.lv2luk, stat_level);

  if (const int32_t dex_r = temporary.GetValue(CTS::kDEXR); dex_r > 0) {
    dex += Percent(stat.dex, dex_r);
  }
  const int32_t stat_up = temporary.GetValue(CTS::kBasicStatUp);
  str += Percent(stat.str, stat_up);
  int_ += Percent(stat.int_, stat_up);
  dex += Percent(stat.dex, stat_up);
  luk += Percent(stat.luk, stat_up);

  // SpiritLink's rate is the x of the reason skill at this character's level
  int32_t spirit_link_rate = 0;
  const int32_t spirit_link = temporary.GetValue(CTS::kSpiritLink);
  const int32_t spirit_link_skill = temporary.GetReason(CTS::kSpiritLink);
  if (spirit_link > 0 &&
      spirit_link_skill != skill::SkillIdValue(kSpiritLinkExcludedReason) &&
      (spirit_link & kSpiritLinkMaxHpMpFlag) != 0) {
    const wz::SkillEntry* entry = nullptr;
    const int32_t skill_level =
        GetSkillLevel(character, spirit_link_skill, &entry);
    if (entry != nullptr) {
      spirit_link_rate = entry->GetLevelData(skill_level).x();
    }
  }

  if (const int32_t all = temporary.GetValue(CTS::kIndieAllStat); all > 0) {
    str += all;
    dex += all;
    int_ += all;
    luk += all;
  }
  str += std::max(temporary.GetValue(CTS::kIndieSTR), 0);
  dex += std::max(temporary.GetValue(CTS::kIndieDEX), 0);
  int_ += std::max(temporary.GetValue(CTS::kIndieINT), 0);
  luk += std::max(temporary.GetValue(CTS::kIndieLUK), 0);
  str += temporary.GetValue(CTS::kSTR);
  int_ += temporary.GetValue(CTS::kINT);
  dex += temporary.GetValue(CTS::kDEX);
  luk += temporary.GetValue(CTS::kLUK);
  pvp_damage += temporary.GetValue(CTS::kPVPDamage);
  pvp_damage += temporary.GetValue(CTS::kPVPDamageSkill);

  if (forced.str > 0) {
    str = forced.str;
  }
  if (forced.dex > 0) {
    dex = forced.dex;
  }
  if (forced.int_ > 0) {
    int_ = forced.int_;
  }
  if (forced.luk > 0) {
    luk = forced.luk;
  }

  if (const int32_t stat_r = temporary.GetValue(CTS::kIndieStatR); stat_r > 0) {
    str_rate += stat_r;
    dex_rate += stat_r;
    int_rate += stat_r;
    luk_rate += stat_r;
  }
  str_rate += psd.str_r;
  dex_rate += psd.dex_r;
  luk_rate += psd.luk_r;
  int_rate += psd.int_r;
  str += Percent(str, str_rate);
  int_ += Percent(int_, int_rate);
  dex += Percent(dex, dex_rate);
  luk += Percent(luk, luk_rate);

  str += psd.str_fx;
  dex += psd.dex_fx;
  int_ += psd.int_fx;
  luk += psd.luk_fx;
  str += Percent(psd.dex2str, stat.dex);
  dex += Percent(psd.str2dex, stat.str);
  dex += Percent(psd.luk2dex, stat.luk);
  luk += Percent(psd.int2luk, stat.int_);

  const int32_t multilateral =
      GetMultilateralBuff(character, MultilateralBuff::kMaxHpMp);
  mhp += psd.mhp_x;
  mhp += temporary.GetValue(CTS::kEMHP);
  mhp += temporary.GetValue(CTS::kIncMaxHP);
  mhp += GetHpUpByWill();
  mhp += temporary.GetValue(CTS::kIndieMHP);
  mhp += psd.lv2mhp * stat_level;
  mhp += GetHpUpByStarForce(character);
  const int32_t max_hp_buff_rate = std::max(
      {temporary.GetValue(CTS::kMaxHP), temporary.GetValue(CTS::kConversion),
       temporary.GetValue(CTS::kBeastFormMaxHP)});
  mhp += Percent(mhp, temporary.GetValue(CTS::kBattlePvPHelenaMark) +
                          spirit_link_rate + psd.mhp_r +
                          temporary.GetValue(CTS::kIndieMHPR) +
                          max_hp_buff_rate + mhp_rate);
  mhp += Percent(mhp, multilateral);
  mhp -= Percent(mhp, temporary.GetValue(CTS::kReflectDamR));

  if (!no_mana) {
    mmp += temporary.GetValue(CTS::kEMMP);
    mmp += temporary.GetValue(CTS::kIncMaxMP);
    mmp += GetMpUpBySense();
    mmp += temporary.GetValue(CTS::kIndieMMP);
    mmp += psd.mmp_x;
    mmp += Percent(mmp, temporary.GetValue(CTS::kBattlePvPHelenaWindSpirit) +
                            psd.mmp_r + temporary.GetValue(CTS::kIndieMMPR) +
                            spirit_link_rate +
                            temporary.GetValue(CTS::kHowlingMaxMP) +
                            temporary.GetValue(CTS::kMaxMP) + mmp_rate);
    mmp += psd.lv2mmp * stat_level;
    mmp += Percent(mmp, multilateral);
    mmp -= Percent(mmp, temporary.GetValue(CTS::kComboTempest));
  }
  if (IsDSlayerJobBorn(job) || character::IsZeroJob(job)) {
    mmp += psd.mdf + temporary.GetValue(CTS::kIndieMDF);
  }
  if (const int32_t mp_limit = temporary.GetValue(CTS::kPreReviveOnce);
      !no_mana && mp_limit > 0 && mp_limit < mmp) {
    mmp = mp_limit;
  }
  mhp = std::min(mhp, stat.pvp_mode_type == kHighMaxHpPvpModeType
                          ? kMaxBasicHpHighPvpMode
                          : kMaxBasicHpMp);
  mmp = std::min(mmp, kMaxBasicHpMp);
}

}  // namespace lonems::game::stat

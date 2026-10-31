#include "game/stat/basic_stat.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/character/non_combat_stat.h"
#include "game/combat/calc_damage.h"
#include "game/combat/calc_damage_pvm.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/stat_bonus.h"
#include "game/stat/temporary_stat.h"
#include "util/log.h"
#include "util/numeric.h"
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
// BasicStat::SetFrom 0xD22E52 caps BasicStat +0xC0 (incAttackCount)
constexpr int32_t kMaxAttackCountIncByEquip = 1;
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
// BasicStat::SetFrom 0xD22540 NonBP loop: array 8 adds rates and options,
// the others their stats. It skips arrays 2 and 6, and reads 5 only for a Zero
// beta
constexpr uint8_t kStatNonBpArray = 8;
constexpr uint8_t kAndroidNonBpStatArray = 2;
constexpr uint8_t kZeroNonBpStatArray = 5;
constexpr uint8_t kNoStatNonBpArray6 = 6;
// sub_6DAC00 0x6DAC00: socket_state bit 0x10 << i marks socket i filled
constexpr int32_t kNonBpFilledSocketFlag = 0x10;
// CUserLocal::ApplyItemOption 0x14DC9A0 reads the soul at raw -11 only
constexpr int16_t kAttackSoulPosition = -11;
// UpdatePassiveSkillData 0x152C360 reads mCharacterPotentialSkill keys 1 to 3
constexpr uint8_t kFirstInnerAbilityPos = 1;
constexpr uint8_t kLastInnerAbilityPos = 3;

// BasicStat::GetHpUpByStarForce 0xD1EA90 jobs
constexpr auto kStarForceHpJobs = std::to_array<job::Job>({
    job::Job::kDAvenger,
    job::Job::kDAvenger2,
    job::Job::kDAvenger3,
    job::Job::kDAvenger4,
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

void PushImpr(std::span<int32_t> values, uint8_t& count, const int32_t value) {
  if (count < values.size()) {
    values[count++] = value;
  }
}

void PushImpr(std::vector<int32_t>& values, const int32_t value) {
  if (values.size() < kMaxPsdImpr) {
    if (values.capacity() == 0) {
      values.reserve(8);
    }
    values.push_back(value);
  }
}

// The entry for key, added when missing, nullptr when the list is full
AdditionPsd* FindOrAddPsd(std::vector<KeyedAdditionPsd>& entries,
                          const size_t max_entries, const int32_t key) {
  for (KeyedAdditionPsd& entry : entries) {
    if (entry.key == key) {
      return &entry.psd;
    }
  }
  if (entries.size() >= max_entries) {
    return nullptr;
  }
  if (entries.capacity() == 0) {
    entries.reserve(std::min<size_t>(max_entries, 8));
  }
  entries.push_back(KeyedAdditionPsd{.key = key, .psd = {}});
  return &entries.back().psd;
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
        FindOrAddPsd(psd.addition_psds, kMaxAdditionPsds, offset.key);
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
        FindOrAddPsd(psd.weapon_psds, kMaxWeaponPsds, offset.key);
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

// SetPassiveSkillData 0x151D500. count multiplies the ungated values, except
// actionSpeed (at most once) and psdIncMaxDam
void AddPassive(PassiveSkillData& psd, const wz::SkillEntry& entry,
                const wz::SkillLevelData& data, const int32_t count) {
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
      PushImpr(psd.impr_values, data.ignore_mobpdp_r());
    }
    psd.emc_dam_r += data.mob_count_dam_r();
    psd.dam_absorb_shield_r += data.dam_absorb_shield_r();
    psd.target_plus += data.target_plus();
  }
  psd.nbdam_r += count * data.nbd_r();
  psd.tower_dam_r += count * data.td_r();
  psd.minion_death_prop += count * data.minion_death_prop();
  psd.abnormal_dam_r += count * data.abnormal_dam_r();
  psd.acc2dam += count * data.acc2dam();
  psd.pdd2dam += count * data.pdd2dam();
  psd.mdd2dam += count * data.mdd2dam();
  psd.pdd2mdx += count * data.pdd2mdx();
  psd.mdd2pdx += count * data.mdd2pdx();
  psd.lv2pdam_x += count * data.lv2pd_x();
  psd.lv2mdam_x += count * data.lv2md_x();
  psd.lv2dam_x += count * data.lv2dam_x();
  psd.sudden_death_r += count * data.sudden_death_r();
  psd.mhp2dam_x += count * data.mhp2dam_x();
  psd.mmp2dam_x += count * data.mmp2dam_x();
  psd.final_attack_dam_r += count * data.final_attack_dam_r();
  psd.psd_inc_max_dam += data.psd_inc_max_dam();
  psd.mhp_r += count * data.mhp_r();
  psd.mmp_r += count * data.mmp_r();
  psd.mhp_x += count * data.mhp_x();
  psd.mmp_x += count * data.mmp_x();
  psd.acc_r += count * data.acc_r();
  psd.eva_r += count * data.eva_r();
  psd.er += count * data.er();
  psd.pdd_r += count * data.pdd_r();
  psd.mdd_r += count * data.mdd_r();
  psd.pd_r += count * data.pdr_lower();
  psd.md_r += count * data.mdr_lower();
  psd.pad_r += count * data.pad_r();
  psd.mad_r += count * data.mad_r();
  psd.asr_r += count * data.asr_r();
  psd.ter_r += count * data.ter_r();
  psd.meso_r += count * data.meso_r();
  psd.exp_r += count * data.exp_r();
  psd.dis_count_r += count * data.dis_count_r();
  psd.pq_point_r += count * data.pq_point_r();
  psd.buff_time_r += count * data.buff_time_r();
  psd.pad_x += count * data.pad_x();
  psd.mad_x += count * data.mad_x();
  psd.imd_r += count * data.ignore_mob_dam_r();
  psd.psd_jump += count * data.psd_jump();
  psd.psd_speed += count * data.psd_speed();
  psd.psd_speed_max += count * data.speed_max();
  psd.pdd_x += count * data.pdd_x();
  psd.mdd_x += count * data.mdd_x();
  psd.acc_x += count * data.acc_x();
  psd.eva_x += count * data.eva_x();
  psd.str_x += count * data.str_x();
  psd.dex_x += count * data.dex_x();
  psd.int_x += count * data.int_x();
  psd.luk_x += count * data.luk_x();
  psd.action_speed += std::min(count, 1) * data.action_speed();
  psd.str_fx += count * data.str_fx();
  psd.dex_fx += count * data.dex_fx();
  psd.int_fx += count * data.int_fx();
  psd.luk_fx += count * data.luk_fx();
  psd.pdd2mdd += count * data.pdd2mdd();
  psd.mdd2pdd += count * data.mdd2pdd();
  psd.acc2mp += count * data.acc2mp();
  psd.eva2hp += count * data.eva2hp();
  psd.str2dex += count * data.str2dex();
  psd.dex2str += count * data.dex2str();
  psd.int2luk += count * data.int2luk();
  psd.luk2dex += count * data.luk2dex();
  psd.lv2pad += count * data.lv2pad();
  psd.lv2mad += count * data.lv2mad();
  psd.str_r += count * data.str_r();
  psd.dex_r += count * data.dex_r();
  psd.luk_r += count * data.luk_r();
  psd.int_r += count * data.int_r();
  psd.mdf += count * data.mdf();
  psd.lv2str += count * data.lv2str();
  psd.lv2dex += count * data.lv2dex();
  psd.lv2int += count * data.lv2int();
  psd.lv2luk += count * data.lv2luk();
  psd.stance_prop += count * data.stance_prop();
  psd.lv2mmp += count * data.lv2mmp();
  psd.lv2mhp += count * data.lv2mhp();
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
  const skill::SkillLevel level =
      skill::GetSkillLevel(character, skill::SkillIdValue(skill_id));
  if (level.entry == nullptr || level.level <= 0) {
    return {};
  }
  return level.entry->GetLevelData(level.level);
}

// 0x5B15E0, named is_kinesis_job in the IDB, tests for Kanna in v162.4
bool IsKannaJob(const int32_t job) {
  return job::IsJobBranch(job, job::Job::kKanna) ||
         job == job::JobId(job::Job::kKannaJr);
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

const wz::ItemOptionLevelData* FindItemOptionLevel(
    const wz::ItemOptionInfo& option_info, const int32_t option,
    const int32_t level) {
  if (option == 0) {
    return nullptr;
  }
  return option_info.GetItemOptionLevelData(option, level);
}

bool HasNoPotentialFieldtype(const wz::ItemInfo& items,
                             const wz::ItemTemplate* item,
                             const int32_t field_type) {
  if (item == nullptr) {
    return false;
  }
  if (const wz::EquipItem* equip = items.GetEquipItem(*item)) {
    return equip->has_no_potential_fieldtype &&
           equip->no_potential_fieldtype == field_type;
  }
  return item->info_ints().Has(wz::ItemInfoInt::kNoPotentialFieldtype) &&
         item->no_potential_fieldtype() == field_type;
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
        // sub_D1E560 adds a Kanna's incMHP a second time, not its incMMP
        if (kanna) {
          basic.mhp += value;
        }
        break;
      case ItemOptionLevelInt::kIncMmp:
        if (!no_mana) {
          basic.mmp += value;
        }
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

}  // namespace

bool IsNoPotentialFieldtype(const wz::ItemTemplate* item,
                            const int32_t field_type) {
  return HasNoPotentialFieldtype(wz::ItemInfo::Get(), item, field_type);
}

namespace {

void PushIgnoreTargetDef(AttackItemOption& out, const int32_t value) {
  const auto clamped = static_cast<int16_t>(
      std::clamp<int32_t>(value, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
  std::ignore = out.item_ignore_target_def.try_push_back(clamped);
}

// sub_14D6D80: a boss line's incDAMr counts against bosses, any sign
void AddItemOptionDamR(AttackItemOption& out, const int32_t dam_r,
                       const int32_t boss) {
  if (boss > 0) {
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
  using wz::ItemOptionLevelInt;
  int32_t dam_r = 0;
  int32_t boss = 0;
  int32_t ignore_target_def = 0;
  for (const wz::ItemOptionValue& entry : data->values().all()) {
    const int32_t value = entry.value;
    switch (entry.field) {
      case ItemOptionLevelInt::kIncCr:
        if (value > 0) {
          out.critical_prob += value;
        }
        break;
      case ItemOptionLevelInt::kIncCdR:
        if (value > 0) {
          out.critical_damage = value;
        }
        break;
      case ItemOptionLevelInt::kIncDamR:
        dam_r = value;
        break;
      case ItemOptionLevelInt::kBoss:
        boss = value;
        break;
      case ItemOptionLevelInt::kIgnoreTargetDef:
        ignore_target_def = value;
        break;
      default:
        break;
    }
  }
  AddItemOptionDamR(out, dam_r, boss);
  if (ignore_target_def > 0) {
    PushIgnoreTargetDef(out, ignore_target_def);
  }
}

// CUserLocal::ApplySetItemOption 0x14D6C10, the level indexes aLevelData raw
void ApplySetItemOption(AttackItemOption& out,
                        const wz::ItemOptionInfo& option_info,
                        const int32_t option, const int32_t level) {
  const wz::ItemOptionLevelData* data =
      FindItemOptionLevel(option_info, option, level);
  if (data == nullptr) {
    return;
  }
  using wz::ItemOptionLevelInt;
  int32_t dam_r = 0;
  int32_t boss = 0;
  int32_t ignore_target_def = 0;
  for (const wz::ItemOptionValue& entry : data->values().all()) {
    switch (entry.field) {
      case ItemOptionLevelInt::kIgnoreTargetDef:
        ignore_target_def = entry.value;
        break;
      case ItemOptionLevelInt::kIncDamR:
        dam_r = entry.value;
        break;
      case ItemOptionLevelInt::kBoss:
        boss = entry.value;
        break;
      default:
        break;
    }
  }
  if (ignore_target_def > 0) {
    PushIgnoreTargetDef(out, ignore_target_def);
  }
  AddItemOptionDamR(out, dam_r, boss);
}

// One raw part -1 to -65 of CUserLocal::ApplyItemOption 0x14DC9A0
void ApplyAttackEquip(AttackItemOption& out, const wz::ItemInfo& items,
                      const EquippedItem& worn,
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
      HasNoPotentialFieldtype(items, worn.item, options.field_type) ||
      !item_options) {
    return;
  }
  const EquippedItemOptions& lines = worn.options;
  for (size_t line = lines.first_line; line < lines.last_line; ++line) {
    ApplyAttackItemOption(out, lines.lines[line]);
  }
  if (worn.position == kAttackSoulPosition) {
    ApplyAttackItemOption(out, lines.soul);
  }
}

}  // namespace

void AttackItemOption::SetFrom(const EquippedItems& equipped,
                               const EquippedSetItems& sets,
                               const ItemOptionContext& options) {
  critical_prob = 0;
  critical_damage = 0;
  total_dam_r = 0;
  boss_dam_r = 0;
  item_ignore_target_def.clear();
  if (options.field_type == kFieldTypePvp) {
    return;
  }
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemOptionInfo& option_info = wz::ItemOptionInfo::Get();
  const bool item_options = options.dispel_item_option <= 0 &&
                            options.dispel_item_option_by_field <= 0;
  const std::span<const EquippedItem> left_out = equipped.left_out();
  size_t next_left_out = 0;
  for (const EquippedItem& worn : equipped.view()) {
    if (worn.cash) {
      continue;
    }
    for (; next_left_out < left_out.size() &&
           left_out[next_left_out].position > worn.position;
         ++next_left_out) {
      ApplyAttackEquip(*this, items, left_out[next_left_out], options,
                       item_options);
    }
    ApplyAttackEquip(*this, items, worn, options, item_options);
  }
  for (; next_left_out < left_out.size(); ++next_left_out) {
    ApplyAttackEquip(*this, items, left_out[next_left_out], options,
                     item_options);
  }
  for (const EquippedSetItem& set : sets.view()) {
    for (const wz::SetItemEffect& effect : set.info->effects) {
      if (effect.count > set.count) {
        continue;
      }
      for (const wz::SetItemOption& option : effect.options) {
        ApplySetItemOption(*this, option_info, option.option, option.level);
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

wz::SkillLevelData LearnedSkill::data() const {
  if (entry == nullptr) {
    return {};
  }
  const bool in_range = level >= 1 && level <= entry->level_count();
  return entry->GetLevelData(in_range ? level : 1);
}

LearnedSkill GetLearnedSkill(const CharacterData& character,
                             const int32_t skill_id) {
  const skill::SkillLevel level = skill::GetSkillLevel(character, skill_id);
  return LearnedSkill{.level = level.level, .entry = level.entry};
}

bool IsDSlayerJobBorn(const int32_t job) {
  return job / kJobBranchDivisor == kDemonBranch || job == kDemonBeginnerJob;
}

namespace {

// UpdatePassiveSkillData 0x152C360 passes count -1 for every skill but two,
// which SetPassiveSkillData 0x151D500 reads as 1
constexpr int32_t kSinglePassiveCount = 1;
// UpdatePassiveSkillData 0x152C360 applies a nick item's skill at level 1
constexpr int32_t kNickItemSkillLevel = 1;
// UpdatePassiveSkillData 0x152C360 applies only these guild skills
constexpr auto kGuildPassiveSkillRanges = std::to_array<std::array<SkillId, 2>>(
    {{SkillId::kGuildPointAccrual, SkillId::kGuildFearless},
     {SkillId::kGuildOnMyWay, SkillId::kGuildMorePartyPlay}});
// The same function needs CUserLocal+2116 1932016 for this skill, a ride the
// server does not track yet
constexpr SkillId kRideOnlyPassiveSkill = SkillId::kMechanic2PerfectArmor;
// The same function needs a shield or a paladin rosario at -10 for this one
constexpr SkillId kShieldPassiveSkill = SkillId::kKnightShieldMastery;
// is_paladin_rosario: item id / 10 == 135221
constexpr int32_t kPaladinRosarioDivisor = 10;
constexpr int32_t kPaladinRosarioPrefix = 135221;
// is_reshuffle_switch_att_skill / is_reshuffle_switch_def_skill
constexpr auto kReshuffleSwitchAttackSkills = std::to_array<SkillId>({
    SkillId::kKaiserJrRealignAttackerMode,
    SkillId::kKaiser2AttackerModeI,
    SkillId::kKaiser3AttackerModeIi,
    SkillId::kKaiser4AttackerModeIii,
});
constexpr auto kReshuffleSwitchDefenseSkills = std::to_array<SkillId>({
    SkillId::kKaiserJrRealignDefenderMode,
    SkillId::kKaiser2DefenderModeI,
    SkillId::kKaiser3DefenderModeIi,
    SkillId::kKaiser4DefenderModeIii,
});
// SetPassiveSkillData multiplies these by a count. Kaiser's by the SmashStack
// extra, Xenon's by the SurplusSupply n
constexpr SkillId kSmashStackCountSkill = SkillId::kKaiserJrTransfiguration219;
constexpr SkillId kSurplusSupplyCountSkill = SkillId::kResHybridJrSupplySurplus;
// UpdatePassiveSkillData skips these growthInfo skills
constexpr auto kExcludedGrowthSkills = std::to_array<SkillId>({
    SkillId::kLuminousJrSunfire,
    SkillId::kLuminousJrEclipse,
    SkillId::kLuminousJrChangeLightDarkMode,
});
// The same function applies a growthInfo skill only when id / 1000 % 10 is
// 0 or 9
constexpr int32_t kGrowthSkillDigitDivisor = 1000;
constexpr int32_t kGrowthSkillDigitModulo = 10;
constexpr int32_t kGrowthSkillLastDigit = 9;
// UpdatePassiveSkillData skips these farm skills
constexpr auto kExcludedFarmSkills = std::to_array<SkillId>({
    SkillId::kMonsterBookSetMushroomPower,
    SkillId::kMonsterBookSetBattyCandyPower,
    SkillId::kMonsterBookSetMoonBunnyPower,
    SkillId::kMonsterBookSetPharaohYetiPower,
    SkillId::kMonsterBookSetMoonBunnyTwinPower,
    SkillId::kMonsterBookSetAufhebenPower,
});
// is_zero_alpha_skill 0xC6D630 / is_zero_beta_skill 0xC6D6A0: id % 1000 / 100
constexpr int32_t kZeroFormDigitModulo = 1000;
constexpr int32_t kZeroFormDigitDivisor = 100;
constexpr int32_t kZeroAlphaDigit = 2;
constexpr int32_t kZeroBetaDigit = 1;
// is_match_skill 0xC6D710 lets this root through for both forms
constexpr int32_t kBothZeroFormsSkillRoot = 9500;
// sub_12530D0: skill roots 11200, 11210, 11211 and 11212 are families 1 to 4
constexpr auto kBeastTamerFamilyRoots = std::to_array<job::Job>({
    job::Job::kBeastTamer,
    job::Job::kBeastTamer2,
    job::Job::kBeastTamer3,
    job::Job::kBeastTamer4,
});

bool IsAnyOf(const std::span<const SkillId> skills, const int32_t skill_id) {
  return std::ranges::contains(skills, skill_id, skill::SkillIdValue);
}

bool IsZeroFormSkill(const int32_t skill_id, const int32_t digit) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  return job::IsZeroJob(root) && !job::IsBeginnerJob(root) &&
         skill_id % kZeroFormDigitModulo / kZeroFormDigitDivisor == digit;
}

// is_match_skill 0xC6D710: whether a skill counts in this Zero form
bool IsMatchSkill(const bool beta, const int32_t skill_id) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  if (job::IsBeginnerJob(root) ||
      (skill_id > 0 && root == kBothZeroFormsSkillRoot)) {
    return true;
  }
  return (IsZeroFormSkill(skill_id, kZeroAlphaDigit) && !beta) ||
         (IsZeroFormSkill(skill_id, kZeroBetaDigit) && beta);
}

// UpdatePassiveSkillData 0x152C360 needs a shield or a paladin rosario at -10
bool HasShieldForMastery(const CharacterData& character) {
  const inventory::InventoryItem* slot =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(-static_cast<int16_t>(BodyPart::kShield)));
  if (slot == nullptr) {
    return false;
  }
  const int32_t item_id = item::Base(slot->item).item_id;
  return item_id / kEquipCategoryDivisor ==
             static_cast<int32_t>(item::EquipCategory::kShield) ||
         item_id / kPaladinRosarioDivisor == kPaladinRosarioPrefix;
}

// 0x152C799: a Phantom's stealable passive needs its own id in its psdSkill
bool IsStolenPassiveWithoutOwnPsd(const int32_t job,
                                  const wz::SkillEntry& entry) {
  const int32_t skill_id = entry.skill_id();
  return combat::IsPhantomJob(job) && combat::IsStealableSkill(skill_id) &&
         !std::ranges::contains(entry.addition_psd(), skill_id,
                                &wz::AdditionPsdOffset::key);
}

// sub_12530D0: the animal family of a Beast Tamer skill, 0 outside the four
int32_t GetBeastTamerFamily(const int32_t skill_id) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  for (size_t family = 0; family < kBeastTamerFamilyRoots.size(); ++family) {
    if (root == job::JobId(kBeastTamerFamilyRoots[family])) {
      return static_cast<int32_t>(family) + 1;
    }
  }
  return 0;
}

// sub_1488410: a Beast Tamer's non-hyper family skill needs that family's mode
bool IsBeastTamerFamilyGated(const int32_t job, const wz::SkillEntry& entry) {
  return job::IsBeastTamerJob(job) && entry.hyper() == 0 &&
         GetBeastTamerFamily(entry.skill_id()) != 0;
}

int32_t GetContextBeastTamerMode(const PassiveSkillContext& context) {
  return context.skill_values == nullptr
             ? 0
             : skill::GetBeastTamerMode(*context.skill_values);
}

// SetPassiveSkillData 0x151D500 a8: the count, 1 when negative
int32_t PassiveCount(const int32_t count) {
  return count >= 0 ? count : kSinglePassiveCount;
}

// SetPassiveSkillData 0x151D500, which does nothing for level 0
void ApplyPassive(PassiveSkillData& psd, const wz::SkillEntry& entry,
                  const int32_t level, const int32_t count) {
  if (level <= 0) {
    return;
  }
  const wz::SkillLevelData data = entry.GetLevelData(level);
  AddPassive(psd, entry, data, count);
  AddAdditionPsd(psd, entry, data);
  AddWeaponPsd(psd, entry);
}

// The card and farm loops: the level capped at maxLevel, no psd check
void ApplySkillAtLevel(PassiveSkillData& psd, const wz::SkillInfo& skills,
                       const ApplySkill skill) {
  if (skill.skill_id <= 0 || skill.level <= 0) {
    return;
  }
  const wz::SkillEntry* entry = skills.GetSkill(skill.skill_id);
  if (entry == nullptr) {
    return;
  }
  ApplyPassive(psd, *entry,
               std::max(std::min(entry->max_level(), skill.level), 0),
               kSinglePassiveCount);
}

// The skill record loop's count for one skill, nullopt to skip it
std::optional<int32_t> RecordPassiveCount(const int32_t skill_id,
                                          const int32_t level,
                                          const TemporaryStats& temporary) {
  if (level <= 0) {
    return std::nullopt;
  }
  if (IsAnyOf(kReshuffleSwitchAttackSkills, skill_id) ||
      IsAnyOf(kReshuffleSwitchDefenseSkills, skill_id)) {
    const int32_t mode = temporary.GetReason(CTS::kReshuffleSwitch);
    const bool attack =
        mode == skill::SkillIdValue(SkillId::kKaiserJrRealignAttackerMode);
    const bool defense =
        mode == skill::SkillIdValue(SkillId::kKaiserJrRealignDefenderMode);
    if ((attack && IsAnyOf(kReshuffleSwitchAttackSkills, skill_id)) ||
        (defense && IsAnyOf(kReshuffleSwitchDefenseSkills, skill_id))) {
      return kSinglePassiveCount;
    }
    return std::nullopt;
  }
  if (skill_id == skill::SkillIdValue(kSmashStackCountSkill)) {
    if (temporary.GetValue(CTS::kSmashStack) <= 0) {
      return std::nullopt;
    }
    return PassiveCount(temporary.GetExtra(CTS::kSmashStack, 0));
  }
  if (skill_id == skill::SkillIdValue(kSurplusSupplyCountSkill)) {
    const int32_t surplus = temporary.GetValue(CTS::kSurplusSupply);
    if (surplus <= 0) {
      return std::nullopt;
    }
    return PassiveCount(surplus);
  }
  return kSinglePassiveCount;
}

// CSkillInfo+3656, the applicable growthInfo skills, in id order
std::span<const int32_t> GrowthInfoSkills() {
  static const std::vector<int32_t> skills = [] {
    std::vector<int32_t> ids;
    for (const wz::SkillEntry& entry : wz::SkillInfo::Get().skills()) {
      if (!entry.growth_info()) {
        continue;
      }
      const int32_t skill_id = entry.skill_id();
      if (IsAnyOf(kExcludedGrowthSkills, skill_id)) {
        continue;
      }
      const int32_t digit =
          skill_id / kGrowthSkillDigitDivisor % kGrowthSkillDigitModulo;
      if (digit != 0 && digit != kGrowthSkillLastDigit) {
        continue;
      }
      ids.push_back(skill_id);
    }
    std::ranges::sort(ids);
    return ids;
  }();
  return skills;
}

void ApplyGuildSkills(PassiveSkillData& psd, const wz::SkillInfo& skills,
                      const std::span<const ApplySkill> guild_skills) {
  for (const ApplySkill& skill : guild_skills) {
    const bool listed = std::ranges::any_of(
        kGuildPassiveSkillRanges, [&](const std::array<SkillId, 2>& range) {
          return skill.skill_id >= skill::SkillIdValue(range[0]) &&
                 skill.skill_id <= skill::SkillIdValue(range[1]);
        });
    const wz::SkillEntry* entry =
        listed ? skills.GetSkill(skill.skill_id) : nullptr;
    if (entry != nullptr) {
      ApplyPassive(psd, *entry, skill.level, kSinglePassiveCount);
    }
  }
}

void ApplySkillRecord(PassiveSkillData& psd, const CharacterData& character,
                      const TemporaryStats& temporary,
                      const PassiveSkillContext& context,
                      const wz::SkillInfo& skills, const bool zero,
                      const bool beta, const int32_t skill_id) {
  if (zero && !IsMatchSkill(beta, skill_id)) {
    return;
  }
  const wz::SkillEntry* entry = skills.GetSkill(skill_id);
  if (entry == nullptr || !entry->passive()) {
    return;
  }
  const int32_t job = character.character_stat().job;
  if (IsStolenPassiveWithoutOwnPsd(job, *entry)) {
    return;
  }
  const int32_t level = skill::GetSkillLevel(character, skill_id).level;
  if (IsBeastTamerFamilyGated(job, *entry) && level > 0) {
    psd.beast_tamer_mode_gated = true;
    if (GetBeastTamerFamily(skill_id) != GetContextBeastTamerMode(context)) {
      return;
    }
  }
  if (skill_id == skill::SkillIdValue(kRideOnlyPassiveSkill)) {
    return;
  }
  if (skill_id == skill::SkillIdValue(kShieldPassiveSkill) &&
      !HasShieldForMastery(character)) {
    return;
  }
  if (const skill::PassiveSkillGate gate =
          skill::FindPassiveSkillGate(skill_id);
      gate != nullptr && !gate(context.skill_values)) {
    return;
  }
  if (const std::optional<int32_t> count =
          RecordPassiveCount(skill_id, level, temporary)) {
    ApplyPassive(psd, *entry, level, *count);
  }
}

void ApplySkillRecords(PassiveSkillData& psd, const CharacterData& character,
                       const TemporaryStats& temporary,
                       const PassiveSkillContext& context,
                       const wz::SkillInfo& skills) {
  const int32_t job = character.character_stat().job;
  const bool zero = job::IsZeroJob(job);
  // GetPassiveSkillData 0x1492C30: a Zero in beta form reads the beta data
  const bool beta = zero && character.zero_info().is_beta;
  for (const std::span<const character::SkillRecord> records :
       {character.skill_records(), character.account_skill_records()}) {
    for (const character::SkillRecord& record : records) {
      ApplySkillRecord(psd, character, temporary, context, skills, zero, beta,
                       record.skill_id);
    }
  }
}

void ApplyGrowthSkills(PassiveSkillData& psd, const CharacterData& character) {
  for (const int32_t skill_id : GrowthInfoSkills()) {
    const skill::SkillLevel level = skill::GetSkillLevel(character, skill_id);
    if (level.entry != nullptr) {
      ApplyPassive(psd, *level.entry, level.level, kSinglePassiveCount);
    }
  }
}

// UpdatePassiveSkillData 0x152C360: the active nick's nickSkill at level 1
void ApplyNickItemSkill(PassiveSkillData& psd, const CharacterData& character,
                        const wz::SkillInfo& skills) {
  const int32_t nick_item = item::GetActiveNickItem(character);
  if (!item::IsNickItem(nick_item)) {
    return;
  }
  const wz::ItemTemplate* nick = wz::ItemInfo::Get().GetItem(nick_item);
  if (nick == nullptr || nick->nick_skill() <= 0) {
    return;
  }
  ApplySkillAtLevel(psd, skills,
                    ApplySkill{.skill_id = nick->nick_skill(),
                               .level = kNickItemSkillLevel});
}

// UpdatePassiveSkillData 0x152CDC5: a dice face above 1 adds aDiceInfo
void ApplyDiceInfo(PassiveSkillData& psd, const TemporaryStats& temporary) {
  constexpr int32_t kDiceNoEffectFace = 1;
  if (temporary.GetValue(CTS::kDice) <= kDiceNoEffectFace) {
    return;
  }
  const DiceInfo& dice = temporary.dice_info();
  psd.mhp_r += dice.Get(DiceInfoSlot::kMhpR);
  psd.mmp_r += dice.Get(DiceInfoSlot::kMmpR);
  psd.cr += dice.Get(DiceInfoSlot::kCr);
  psd.cd_min += dice.Get(DiceInfoSlot::kCdMin);
  psd.eva_r += dice.Get(DiceInfoSlot::kEvaR);
  psd.ar += dice.Get(DiceInfoSlot::kAr);
  psd.er += dice.Get(DiceInfoSlot::kEr);
  psd.pdd_r += dice.Get(DiceInfoSlot::kPddR);
  psd.mdd_r += dice.Get(DiceInfoSlot::kMddR);
  psd.pd_r += dice.Get(DiceInfoSlot::kPdR);
  psd.md_r += dice.Get(DiceInfoSlot::kMdR);
  psd.dip_r += dice.Get(DiceInfoSlot::kDipR);
  psd.pdam_r += dice.Get(DiceInfoSlot::kPDamR);
  psd.mdam_r += dice.Get(DiceInfoSlot::kMDamR);
  psd.pad_r += dice.Get(DiceInfoSlot::kPadR);
  psd.mad_r += dice.Get(DiceInfoSlot::kMadR);
  psd.exp_r += dice.Get(DiceInfoSlot::kExpR);
  PushImpr(psd.impr_values, dice.Get(DiceInfoSlot::kImpR));
  psd.asr_r += dice.Get(DiceInfoSlot::kAsrR);
  psd.ter_r += dice.Get(DiceInfoSlot::kTerR);
  psd.meso_r += dice.Get(DiceInfoSlot::kMesoR);
}

// Inner abilities apply whatever their psd flag, capped at maxLevel only
void ApplyInnerAbilities(PassiveSkillData& psd, const CharacterData& character,
                         const wz::SkillInfo& skills) {
  const std::span<const character::CharacterPotentialSkill> abilities =
      character.records().character_potential_skills;
  for (uint8_t pos = kFirstInnerAbilityPos; pos <= kLastInnerAbilityPos;
       ++pos) {
    const auto ability = std::ranges::find(
        abilities, pos, &character::CharacterPotentialSkill::pos);
    if (ability == abilities.end()) {
      continue;
    }
    ApplySkillAtLevel(psd, skills,
                      {.skill_id = ability->skill_id,
                       .level = int32_t{ability->skill_level}});
  }
}

}  // namespace

void PassiveSkillData::Reset() {
  mhp_r = 0;
  mmp_r = 0;
  mhp_x = 0;
  mmp_x = 0;
  cr = 0;
  cd_min = 0;
  cd_max = 0;
  acc_r = 0;
  eva_r = 0;
  ar = 0;
  er = 0;
  pdd_r = 0;
  mdd_r = 0;
  pd_r = 0;
  md_r = 0;
  dip_r = 0;
  pdam_r = 0;
  mdam_r = 0;
  bdam_r = 0;
  pad_r = 0;
  mad_r = 0;
  asr_r = 0;
  ter_r = 0;
  meso_r = 0;
  exp_r = 0;
  pad_x = 0;
  mad_x = 0;
  imd_r = 0;
  psd_jump = 0;
  psd_speed = 0;
  psd_speed_max = 0;
  pdd_x = 0;
  mdd_x = 0;
  acc_x = 0;
  eva_x = 0;
  str_x = 0;
  dex_x = 0;
  int_x = 0;
  luk_x = 0;
  action_speed = 0;
  str_fx = 0;
  dex_fx = 0;
  int_fx = 0;
  luk_fx = 0;
  pdd2mdd = 0;
  mdd2pdd = 0;
  acc2mp = 0;
  eva2hp = 0;
  str2dex = 0;
  dex2str = 0;
  int2luk = 0;
  luk2dex = 0;
  lv2pad = 0;
  lv2mad = 0;
  str_r = 0;
  dex_r = 0;
  luk_r = 0;
  int_r = 0;
  mdf = 0;
  lv2str = 0;
  lv2dex = 0;
  lv2int = 0;
  lv2luk = 0;
  stance_prop = 0;
  lv2mmp = 0;
  lv2mhp = 0;
  bpdam_r = 0;
  nbdam_r = 0;
  tower_dam_r = 0;
  minion_death_prop = 0;
  dis_count_r = 0;
  pq_point_r = 0;
  buff_time_r = 0;
  abnormal_dam_r = 0;
  acc2dam = 0;
  pdd2dam = 0;
  mdd2dam = 0;
  pdd2mdx = 0;
  mdd2pdx = 0;
  lv2pdam_x = 0;
  lv2mdam_x = 0;
  lv2dam_x = 0;
  sudden_death_r = 0;
  mhp2dam_x = 0;
  mmp2dam_x = 0;
  final_attack_dam_r = 0;
  emc_dam_r = 0;
  dam_absorb_shield_r = 0;
  target_plus = 0;
  psd_inc_max_dam = 0;
  beast_tamer_mode_gated = false;
  impr_values.clear();
  addition_psds.clear();
  weapon_psds.clear();
}

void PassiveSkillData::Update(const CharacterData& character,
                              const TemporaryStats& temporary,
                              const PassiveSkillContext& context) {
  Reset();
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  ApplyGuildSkills(*this, skills, context.guild_skills);
  ApplySkillRecords(*this, character, temporary, context, skills);
  ApplyNickItemSkill(*this, character, skills);
  ApplySkillAtLevel(*this, skills,
                    GetEventNameTagApplySkill(character, context.now));
  ApplySkillAtLevel(*this, skills, context.ps_enchant_skill);
  ApplyGrowthSkills(*this, character);
  ApplyDiceInfo(*this, temporary);
  ApplyInnerAbilities(*this, character, skills);
  for (const ApplySkill& skill :
       GetCharacterCardApplySkills(character.MakeCharacterCard()).view()) {
    ApplySkillAtLevel(*this, skills, skill);
  }
  for (const ApplySkill& skill :
       GetFarmApplySkills(character.records().farm_monsters,
                          context.farm_potential_time)
           .view()) {
    if (!IsAnyOf(kExcludedFarmSkills, skill.skill_id)) {
      ApplySkillAtLevel(*this, skills, skill);
    }
  }
  RevisePassiveSkillData();
}

const AdditionPsd* PassiveSkillData::FindAdditionPsd(
    const int32_t skill_id) const {
  for (const KeyedAdditionPsd& entry : addition_psds) {
    if (entry.key == skill_id) {
      return &entry.psd;
    }
  }
  return nullptr;
}

const AdditionPsd* PassiveSkillData::FindWeaponPsd(
    const int32_t weapon_type) const {
  for (const KeyedAdditionPsd& entry : weapon_psds) {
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

int32_t BasicStat::GetSetItemMobDamR(const int32_t mob_template_id) const {
  const auto* const found = std::ranges::find(
      set_item_mob_dam_r, mob_template_id, &SetItemMobDamR::mob_template_id);
  return found != set_item_mob_dam_r.end() ? found->damage_r : 0;
}

int32_t BasicStat::GetHpUpByWill() const { return TraitHpMp(will); }

int32_t BasicStat::GetMpUpBySense() const { return TraitHpMp(sense); }

int32_t BasicStat::GetTotalChuc(const CharacterData& character) {
  return stat::GetTotalChuc(character, kLastChucPosition);
}

int32_t GetTotalChuc(const CharacterData& character,
                     const int16_t last_position) {
  const inventory::Inventory& equips =
      character.inventory(inventory::InventoryType::kEquip);
  const bool zero = job::IsZeroJob(character.character_stat().job);
  const int16_t shield = static_cast<int16_t>(BodyPart::kShield);
  int32_t total = 0;
  equips.ForEachItem([&](const inventory::InventoryItem& slot) {
    if (slot.position > 0 || slot.position < last_position) {
      return;
    }
    if (zero && slot.position == -shield) {
      return;
    }
    const auto* equip = item::GetEquip(slot.item);
    if (equip == nullptr) {
      return;
    }
    const int32_t category = equip->base.item_id / kEquipCategoryDivisor;
    const int32_t times =
        category == static_cast<int32_t>(item::EquipCategory::kLongcoat) ? 2
                                                                         : 1;
    total += times * equip->option.chuc;
  });
  return total;
}

int32_t BasicStat::GetHpUpByStarForce(const CharacterData& character) const {
  if (!std::ranges::contains(kStarForceHpJobs, job, job::JobId)) {
    return 0;
  }
  if (skill::GetSkillLevel(character, skill::SkillIdValue(kStarForceHpSkill))
          .level == 0) {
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
  if (!job::IsXenonJob(stat.job)) {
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

namespace {

// sub_D0F0B0 0xD0F0B0 and CalcDamage::GetTotalAccuracyForStatToDamage
// 0xD0EFE0 clamp the EVA and ACC that eva2hp and acc2mp read
constexpr int32_t kMaxStatToHpMpTotal = 9999;

struct StatToHpMpInput {
  // The larger of the physical and magic base of this BasicStat
  int32_t base = 0;
  // SecondaryStat EVA or ACC of the last pass (+576 / +516)
  int32_t previous = 0;
  int32_t inc = 0;
  int32_t indie = 0;
  int32_t bless = 0;
  int32_t rate = 0;
  int32_t flat = 0;
};

// BasicStat::SetFrom 0xD22540 adds each OptionToMob pair into +204
void AddSetItemMobDamR(BasicStat& basic, const int32_t mob_template_id,
                       const int32_t damage_r) {
  if (auto* const found = std::ranges::find(basic.set_item_mob_dam_r,
                                            mob_template_id,
                                            &SetItemMobDamR::mob_template_id);
      found != basic.set_item_mob_dam_r.end()) {
    found->damage_r += damage_r;
    return;
  }
  if (basic.set_item_mob_dam_r.try_push_back(SetItemMobDamR{
          .mob_template_id = mob_template_id, .damage_r = damage_r}) ==
      nullptr) {
    util::LogError("[Stat] set OptionToMob table full, mob {} dropped",
                   mob_template_id);
  }
}

// The same two functions. previous counts twice, as in the client
int32_t StatToHpMpTotal(const StatToHpMpInput& in) {
  const int32_t sum =
      in.flat + in.base + in.previous + in.inc + in.indie + in.bless;
  const int32_t total = in.base + in.flat + Percent(sum, in.rate) + in.previous;
  return std::clamp(total, 0, kMaxStatToHpMpTotal);
}

}  // namespace

int32_t GetTotalAccuracyForStatToDamage(
    const SecondaryStat& secondary, const CharacterData& character,
    const TemporaryStats& temporary, const int32_t acc_r, const int32_t acc_x,
    const int32_t base_pacc, const int32_t base_macc) {
  return StatToHpMpTotal({.base = std::max(base_pacc, base_macc),
                          .previous = secondary.acc(),
                          .inc = secondary.GetIncAcc(character, temporary),
                          .indie = temporary.GetValue(CTS::kIndieACC),
                          .bless = GetBlessAcc(temporary),
                          .rate = acc_r + secondary.item_acc_r(),
                          .flat = acc_x});
}

void BasicStat::SetFrom(const CharacterData& character,
                        const EquippedItems& equipped,
                        const EquippedSetItems& sets, const ForcedStat& forced,
                        const TemporaryStats& temporary,
                        const PassiveSkillData& psd,
                        const SecondaryStat& previous,
                        const ItemOptionContext& options) {
  const CharacterStat& stat = character.character_stat();
  gender = stat.gender;
  item_addition = equipped.unread_elem_boost;
  set_item_mob_dam_r.clear();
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

  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemOptionInfo& option_info = wz::ItemOptionInfo::Get();
  const bool no_mana = character::IsNoManaJob(job);
  const bool kanna = IsKannaJob(job);
  const bool dslayer_born = IsDSlayerJobBorn(job);
  const bool has_temp = !temporary.empty();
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
    if (HasNoPotentialFieldtype(items, worn.item, options.field_type) ||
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
        dslayer_born &&
        worn.equip->base.item_id / kItemIdThousands == kDemonShieldPrefix;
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
      ApplyCashItemOption(*this, worn.equip->cash_item_option(), options.now);
    }
    if (worn.item == nullptr) {
      continue;
    }
    // 0xD22E10: Item.wz incAttackCount, at most one line in all
    if (const std::string_view inc_attack_count =
            worn.item->inc_attack_count();
        !inc_attack_count.empty()) {
      attack_count_inc_by_equip = std::min(
          util::AddWrapped(attack_count_inc_by_equip,
                           util::ParseInt32(inc_attack_count).value_or(0)),
          kMaxAttackCountIncByEquip);
    }
    mhp_rate += worn.item->inc_mh_pr();
    if (!no_mana || kanna) {
      const int32_t inc_mm_pr = worn.item->inc_mm_pr();
      if (!no_mana) {
        mmp_rate += inc_mm_pr;
      }
      if (kanna && inc_mm_pr > 0) {
        mhp_rate += inc_mm_pr;
      }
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
  // The NonBP loop reads the raw arrays: 2 and 6 never, 5 only for a Zero
  // beta (with the linked cash parts), 4 only with CheckBitsCase
  const auto apply_non_bp = [&](const item::ItemSlotEquip& equip,
                                const uint8_t array) {
    if (equip.item.durability == 0 || equip.IsVestige()) {
      return;
    }
    if (array != kStatNonBpArray) {
      str += equip.item.str;
      int_ += equip.item.int_;
      dex += equip.item.dex;
      luk += equip.item.luk;
      mhp += equip.item.max_hp;
      if (!no_mana) {
        mmp += equip.item.max_mp;
      }
      if (kanna && equip.item.max_mp > 0) {
        mhp += equip.item.max_mp;
      }
      equip_craft += equip.item.craft;
      pvp_damage += equip.item.pvp_damage;
      if (equip.base.IsCashItem()) {
        ApplyCashItemOption(*this, equip.cash_item_option(), options.now);
      }
      return;
    }
    const wz::ItemTemplate* item = items.GetItem(equip.base.item_id);
    if (item == nullptr) {
      return;
    }
    mhp_rate += item->inc_mh_pr();
    if (!no_mana || kanna) {
      const int32_t inc_mm_pr = item->inc_mm_pr();
      if (!no_mana) {
        mmp_rate += inc_mm_pr;
      }
      if (kanna && inc_mm_pr > 0) {
        mhp_rate += inc_mm_pr;
      }
    }
    if (!item_options) {
      return;
    }
    for (size_t socket = 0; socket < item::kEquipSocketCount; ++socket) {
      if ((equip.option.socket_state & (kNonBpFilledSocketFlag << socket)) !=
          0) {
        ApplySocketOption(*this, option_rate,
                          option_info.GetSocketOption(
                              equip.option.sockets[socket]),
                          no_mana, kanna);
      }
    }
    if (equip.base.IsCashItem()) {
      ApplyCashItemOption(*this, equip.cash_item_option(), options.now);
    }
    const PotentialOptionLines lines = GetPotentialOptionLines(equip);
    if (lines.first < lines.last) {
      const item::PotentialOptionLevels levels =
          item::GetItemPotentialOptionLevel(equip, item);
      for (size_t line = lines.first; line < lines.last; ++line) {
        ApplyItemOption(*this, option_rate,
                        FindItemOptionLevel(option_info,
                                            equip.GetPotentialOption(line),
                                            levels[line]),
                        no_mana, kanna);
      }
    }
  };
  std::array<const item::ItemSlotEquip*, inventory::kZeroPartCount>
      zero_parts{};
  for (const NonBpEquippedItem& worn : equipped.non_bp()) {
    if (worn.array == kZeroNonBpStatArray) {
      zero_parts[static_cast<size_t>(
          worn.worn.part - inventory::kZeroPartFirst)] = worn.worn.equip;
      continue;
    }
    if (worn.array == kAndroidNonBpStatArray ||
        worn.array == kNoStatNonBpArray6) {
      continue;
    }
    apply_non_bp(*worn.worn.equip, worn.array);
  }
  if (job::IsZeroJob(job) && character.zero_info().is_beta) {
    std::array<const item::ItemSlotEquip*, kMaxStatBodyPart + 1> real_cash{};
    for (const EquippedItem& worn : equipped.view()) {
      if (worn.cash) {
        real_cash[static_cast<size_t>(worn.part)] = worn.equip;
      }
    }
    for (size_t i = 0; i < zero_parts.size(); ++i) {
      const item::ItemSlotEquip* equip = zero_parts[i];
      if (equip == nullptr &&
          (character.zero_info().zero_link_cash_part & (1U << i)) != 0) {
        equip =
            real_cash[static_cast<size_t>(inventory::kZeroPartBodyParts[i])];
      }
      if (equip != nullptr) {
        apply_non_bp(*equip, kZeroNonBpStatArray);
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
      for (const wz::SetItemMobDamage& mob : effect.option_to_mob) {
        AddSetItemMobDamR(*this, mob.mob_id, mob.damage_r);
      }
    }
  }
  // BasicStat::ApplyCoreAura 0xD0A320
  const character::CoreAura& aura = character.ex().core_aura;
  str += aura.str;
  dex += aura.dex;
  int_ += aura.int_;
  luk += aura.luk;
  // sub_D0A060 0xD0A060: the Additional STAT_INC block, the HP and MP rates on
  // the total before the flat add
  const AdditionalStatInc& inc = equipped.stat_inc;
  str += inc.str;
  dex += inc.dex;
  int_ += inc.int_;
  luk += inc.luk;
  const int32_t mhp_before_inc = mhp;
  mhp += inc.mhp;
  mhp += Percent(mhp_before_inc, inc.mhp_r);
  if (!no_mana) {
    const int32_t mmp_before_inc = mmp;
    mmp += inc.mmp;
    mmp += Percent(mmp_before_inc, inc.mmp_r);
  }
  craft = character::NonCombatStatLevelFromExp(
      stat.craft_exp + equip_craft +
      (has_temp ? temporary.GetValue(CTS::kCraft) : 0));

  const int32_t stat_level = stat.level;
  str += psd.str_x + Percent(psd.lv2str, stat_level);
  dex += psd.dex_x + Percent(psd.lv2dex, stat_level);
  int_ += psd.int_x + Percent(psd.lv2int, stat_level);
  luk += psd.luk_x + Percent(psd.lv2luk, stat_level);

  int32_t spirit_link_rate = 0;
  if (has_temp) {
    if (const int32_t dex_r = temporary.GetValue(CTS::kDEXR); dex_r > 0) {
      dex += Percent(stat.dex, dex_r);
    }
    const int32_t stat_up = temporary.GetValue(CTS::kBasicStatUp);
    str += Percent(stat.str, stat_up);
    int_ += Percent(stat.int_, stat_up);
    dex += Percent(stat.dex, stat_up);
    luk += Percent(stat.luk, stat_up);

    // SpiritLink's rate is the x of the reason skill at this character's level
    const int32_t spirit_link = temporary.GetValue(CTS::kSpiritLink);
    const int32_t spirit_link_skill = temporary.GetReason(CTS::kSpiritLink);
    if (spirit_link > 0 &&
        spirit_link_skill != skill::SkillIdValue(kSpiritLinkExcludedReason) &&
        (spirit_link & kSpiritLinkMaxHpMpFlag) != 0) {
      const skill::SkillLevel link_level =
          skill::GetSkillLevel(character, spirit_link_skill);
      if (link_level.entry != nullptr) {
        spirit_link_rate = link_level.entry->GetLevelData(link_level.level).x();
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
  }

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

  if (has_temp) {
    if (const int32_t stat_r = temporary.GetValue(CTS::kIndieStatR);
        stat_r > 0) {
      str_rate += stat_r;
      dex_rate += stat_r;
      int_rate += stat_r;
      luk_rate += stat_r;
    }
  }
  str_rate += psd.str_r;
  dex_rate += psd.dex_r;
  luk_rate += psd.luk_r;
  int_rate += psd.int_r;
  // BasicStat::GetMonsterBattleInGameAbillity 0xD00980
  const int32_t monster_battle = GetMonsterBattleInGameAbilityRate(character);
  str_rate += monster_battle;
  dex_rate += monster_battle;
  int_rate += monster_battle;
  luk_rate += monster_battle;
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
  if (has_temp) {
    mhp += temporary.GetValue(CTS::kEMHP);
    mhp += temporary.GetValue(CTS::kIncMaxHP);
  }
  mhp += GetHpUpByWill();
  if (has_temp) {
    mhp += temporary.GetValue(CTS::kIndieMHP);
  }
  mhp += psd.lv2mhp * stat_level;
  mhp += GetHpUpByStarForce(character);
  int32_t mhp_total_rate = psd.mhp_r + mhp_rate;
  if (has_temp) {
    const int32_t max_hp_buff_rate = std::max(
        {temporary.GetValue(CTS::kMaxHP), temporary.GetValue(CTS::kConversion),
         temporary.GetValue(CTS::kBeastFormMaxHP)});
    mhp_total_rate = temporary.GetValue(CTS::kBattlePvPHelenaMark) +
                     spirit_link_rate + psd.mhp_r +
                     temporary.GetValue(CTS::kIndieMHPR) + max_hp_buff_rate +
                     mhp_rate;
  }
  mhp += Percent(mhp, mhp_total_rate);
  mhp += Percent(mhp, multilateral);
  if (psd.eva2hp != 0) {
    mhp +=
        Percent(StatToHpMpTotal(
                    {.base = std::max(CalcBasePeva(*this), CalcBaseMeva(*this)),
                     .previous = previous.eva(),
                     .inc = previous.GetIncEva(character, temporary),
                     .indie = temporary.GetValue(CTS::kIndieEVA),
                     .bless = GetBlessEva(temporary),
                     .rate = psd.eva_r + previous.item_eva_r(),
                     .flat = psd.eva_x}),
                psd.eva2hp);
  }
  if (has_temp) {
    mhp -= Percent(mhp, temporary.GetValue(CTS::kMHPCutR));
  }

  if (!no_mana) {
    if (has_temp) {
      mmp += temporary.GetValue(CTS::kEMMP);
      mmp += temporary.GetValue(CTS::kIncMaxMP);
    }
    mmp += GetMpUpBySense();
    if (has_temp) {
      mmp += temporary.GetValue(CTS::kIndieMMP);
    }
    mmp += psd.mmp_x;
    int32_t mmp_total_rate = psd.mmp_r + mmp_rate;
    if (has_temp) {
      mmp_total_rate = temporary.GetValue(CTS::kBattlePvPHelenaWindSpirit) +
                       psd.mmp_r + temporary.GetValue(CTS::kIndieMMPR) +
                       spirit_link_rate +
                       temporary.GetValue(CTS::kHowlingMaxMP) +
                       temporary.GetValue(CTS::kMaxMP) + mmp_rate;
    }
    mmp += Percent(mmp, mmp_total_rate);
    if (psd.acc2mp != 0) {
      mmp +=
          Percent(StatToHpMpTotal(
                      {.base =
                           std::max(CalcBasePacc(*this), CalcBaseMacc(*this)),
                       .previous = previous.acc(),
                       .inc = previous.GetIncAcc(character, temporary),
                       .indie = temporary.GetValue(CTS::kIndieACC),
                       .bless = GetBlessAcc(temporary),
                       .rate = psd.acc_r + previous.item_acc_r(),
                       .flat = psd.acc_x}),
                  psd.acc2mp);
    }
    mmp += psd.lv2mmp * stat_level;
    mmp += Percent(mmp, multilateral);
    if (has_temp) {
      mmp -= Percent(mmp, temporary.GetValue(CTS::kMMPCutR));
    }
  }
  if (dslayer_born || job::IsZeroJob(job)) {
    mmp += psd.mdf + (has_temp ? temporary.GetValue(CTS::kIndieMDF) : 0);
  }
  if (has_temp && !no_mana) {
    if (const int32_t mp_limit = temporary.GetValue(CTS::kLimitMP);
        mp_limit > 0 && mp_limit < mmp) {
      mmp = mp_limit;
    }
  }
  mhp = std::min(mhp, stat.pvp_mode_type == kHighMaxHpPvpModeType
                          ? kMaxBasicHpHighPvpMode
                          : kMaxBasicHpMp);
  mmp = std::min(mmp, kMaxBasicHpMp);
}

}  // namespace lonems::game::stat

#include "game/stat/secondary_stat.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "util/numeric.h"
#include "wz/field_info.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::stat {

namespace {

// SecondaryStat::SetFrom 0xD1F470 starts speed and jump here
constexpr int32_t kBaseSpeedJump = 100;
// SecondaryStat::SetFrom 0xD1F470 NonBP loop: array 8 adds options, the
// others their stats. It skips arrays 2 and 6, and reads 5 only for a Zero beta
constexpr uint8_t kStatNonBpArray = 8;
constexpr uint8_t kAndroidNonBpStatArray = 2;
constexpr uint8_t kZeroNonBpStatArray = 5;
constexpr uint8_t kNoStatNonBpArray6 = 6;
// GW_ItemSlotEquip::IsSocketStateSet 0x6DAC00: bit 0x10 << i, socket i filled
constexpr int32_t kNonBpFilledSocketFlag = 0x10;

// SecondaryStat::SetFrom 0xD1F470 caps
constexpr int32_t kMaxIncMaxDamage = 520'000;
constexpr int32_t kMaxPadMad = 99'999;
constexpr int32_t kMaxAccEva = 9'999;
constexpr int32_t kMaxDefenseDefault = 9'999;
constexpr int32_t kMaxDefensePageLine = 20'000;

// SecondaryStat::SetFrom 0xD1F470: jobs 120 to 122 get the higher defense cap
constexpr int32_t kPageLineFirst = 120;
constexpr int32_t kPageLineLast = 122;

// 0xD1F470 pirate with no weapon: 31 past level 30, else level * 0.7 + 10
constexpr int32_t kPirateBarehandMaxLevel = 30;
constexpr int32_t kPirateBarehandPad = 31;
constexpr double kPirateBarehandPadPerLevel = 0.7;
constexpr double kPirateBarehandPadBase = 10.0;
using skill::SkillId;

// SecondaryStat::SetFrom 0xD1F470: these skills add x to ACC and y to EVA
constexpr auto kAccEvaXySkills = std::to_array<SkillId>({
    SkillId::kRogueNimbleBody,
    SkillId::kNightWalkerNimbleBody0,
    SkillId::kNightWalkerNimbleBody25,
});
// SecondaryStat::SetFrom 0xD1F470: this skill's mad adds to MAD
constexpr SkillId kMadSkill = SkillId::kEvanDragonSoul;

// SecondaryStat::SetFrom 0xD1F470: these skills' acc and eva add to ACC, EVA
constexpr auto kAccEvaSkills = std::to_array<SkillId>({
    SkillId::kArcherArcheryMastery,
    SkillId::kJettSeasonedHunter,
});

// 0xD1F470: root * 10000 + 12 or + 73, the higher level adds x PAD y MAD z
constexpr int32_t kNoviceStatSkill1 = 12;
constexpr int32_t kNoviceStatSkill2 = 73;

// get_increase_speed 0xCDF930: the bowman (job / 100 == 3) or Jett speed skill
constexpr SkillId kBowmanSpeedSkill = SkillId::kArcherArcheryMastery;
constexpr SkillId kJettSpeedSkill = SkillId::kJettSeasonedHunter;

// SecondaryStat+2256 / +2259 add once per this many levels
constexpr int32_t kIncLvStep = 10;
constexpr int32_t kBranchDivisor = 100;
constexpr int32_t kRaceDivisor = 1000;
constexpr int32_t kLineDivisor = 10;

// SecondaryStat::SetFrom 0xD1F470: job % 1000 / 100 == 5, Evan counts as 2
bool IsPirateJob(const int32_t job) {
  constexpr int32_t kPirateCategory = 5;
  constexpr int32_t kEvanBranch = 27;
  constexpr int32_t kXenonBranch = 36;
  const int32_t branch = job / kBranchDivisor;
  if (branch == kEvanBranch || branch == kXenonBranch) {
    return false;
  }
  return job % kRaceDivisor / kBranchDivisor == kPirateCategory;
}

bool IsPageLineJob(const int32_t job) {
  return job >= kPageLineFirst && job <= kPageLineLast;
}

// Job_IsJett 0x5B15B0
bool IsJettJob(const int32_t job) {
  constexpr int32_t kJettLine = 57;
  constexpr int32_t kJettBeginner = 508;
  return job / kLineDivisor == kJettLine || job == kJettBeginner;
}

wz::SkillLevelData LearnedLevelData(const character::CharacterData& character,
                                    const SkillId skill_id) {
  const skill::SkillLevel level =
      skill::GetSkillLevel(character, skill::SkillIdValue(skill_id));
  if (level.entry == nullptr || level.level <= 0) {
    return {};
  }
  return level.entry->GetLevelData(level.level);
}

// get_increase_speed 0xCDF930
int32_t GetSkillSpeed(const character::CharacterData& character,
                      const int32_t job) {
  constexpr int32_t kBowmanBranch = 3;
  if (job / kBranchDivisor == kBowmanBranch) {
    return LearnedLevelData(character, kBowmanSpeedSkill).speed();
  }
  if (IsJettJob(job)) {
    return LearnedLevelData(character, kJettSpeedSkill).speed();
  }
  return 0;
}

// 0xD1F470 asks get_weapon_mastery_for_wt with no skill
constexpr int32_t kMasteryNoSkill = 0;

// 0xD1F470: the get_weapon_mastery_for_wt attack type, 1 for shooters
int32_t GetMasteryAttackType(const int32_t job) {
  constexpr int32_t kBowmanCategory = 3;
  constexpr int32_t kXenonBranch = 36;
  constexpr int32_t kAssassinLine = 41;
  constexpr int32_t kNightWalkerBranch = 14;
  constexpr int32_t kGunslingerLine = 52;
  const bool bowman = job / kBranchDivisor != kXenonBranch &&
                      job % kRaceDivisor / kBranchDivisor == kBowmanCategory;
  return bowman || job / kLineDivisor == kAssassinLine ||
                 job / kBranchDivisor == kNightWalkerBranch ||
                 job / kLineDivisor == kGunslingerLine || IsJettJob(job)
             ? 1
             : 0;
}

// SetFrom 0xD1FB7F: RideVehicle n / 10000 of a taming mob mount
constexpr int32_t kTamingMobVehicleType = 190;
// IsRidingSkillVehicle 0x6EE798: the riding skill mount types
constexpr int32_t kRidingSkillVehicleType = 193;
constexpr int32_t kRidingSkillVehicleTypeEx = 199;
// RideVehicle n / this is the item type
constexpr int32_t kVehicleTypeDivisor = 10000;
// IsMechanicVehicle 0xC75290: the vehicle the Mechanic rides
constexpr int32_t kMechanicVehicle = 1932016;
// IsSSFShootingVehicle 0xD074CF
constexpr int32_t kSsfShootingVehicle = 1932279;

// Taming mob, saddle and mob equip count only while riding a 190xxxx mount
bool IsTamingMobPart(const int16_t part) {
  return part == static_cast<int16_t>(item::BodyPart::kTamingMob) ||
         part == static_cast<int16_t>(item::BodyPart::kSaddle) ||
         part == static_cast<int16_t>(item::BodyPart::kMobEquip);
}

}  // namespace

void SecondaryStat::EncodeForRemote(net::OutPacket& packet) const {
  EncodeForRemote(packet, TemporaryStats{});
}

void SecondaryStat::EncodeForRemote(net::OutPacket& packet,
                                    const TemporaryStats& temporary) const {
  CharacterTemporaryStatFlag flags = remote_flags_;
  const CharacterTemporaryStatFlag temporary_flags =
      RemoteTemporaryStatFlag(temporary.flag());
  flags |= temporary_flags;
  flags.Encode(packet);
  temporary.EncodeForRemote(packet, temporary_flags, RemotePart::kValues);
  packet.Encode1(temporary.defense_att());
  packet.Encode1(defense_state_);
  packet.Encode1(pvp_damage_);
  temporary.EncodeForRemote(packet, temporary_flags, RemotePart::kAfterDefense);
  temporary.stop_force_atom().Encode(packet);
  packet.Encode4(static_cast<uint32_t>(temporary.viper_energy_charge()));
  temporary.EncodeForRemote(packet, temporary_flags, RemotePart::kTwoState);
  temporary.EncodeForRemote(packet, temporary_flags,
                            RemotePart::kAfterTwoState);
}

namespace {

// DecodeForLocal 0x468F6A u16 count of (u32 item, u8) into the +0x3948 map
constexpr uint16_t kNoBuffedForSpec = 0;

}  // namespace

void SecondaryStat::EncodeForLocal(
    net::OutPacket& packet, const TemporaryStats& temporary,
    const CharacterTemporaryStatFlag& flag,
    const TemporaryStatClock::time_point now) const {
  flag.Encode(packet);
  temporary.EncodeForLocal(packet, flag, LocalPart::kBlocks, now);
  packet.Encode2(kNoBuffedForSpec);
  temporary.EncodeForLocal(packet, flag, LocalPart::kAfterBuffedForSpec, now);
  packet.Encode1(temporary.defense_att());
  packet.Encode1(defense_state_);
  packet.Encode1(pvp_damage_);
  temporary.EncodeForLocal(packet, flag, LocalPart::kAfterDefense, now);
  packet.Encode4(static_cast<uint32_t>(temporary.viper_energy_charge()));
  temporary.EncodeForLocal(packet, flag, LocalPart::kTwoState, now);
  temporary.EncodeForLocal(packet, flag, LocalPart::kIndieTempStat, now);
  temporary.EncodeForLocal(packet, flag, LocalPart::kAfterIndieTempStat, now);
}

void SecondaryStat::ApplyItemOption(const wz::ItemOptionLevelData* data,
                                    SecondaryStatRateOption& rate) {
  if (data == nullptr) {
    return;
  }
  using wz::ItemOptionLevelInt;
  for (const wz::ItemOptionValue& entry : data->values().all()) {
    const int32_t value = entry.value;
    switch (entry.field) {
      case ItemOptionLevelInt::kIncAcc:
        acc_ += value;
        break;
      case ItemOptionLevelInt::kIncEva:
        eva_ += value;
        break;
      case ItemOptionLevelInt::kIncPad:
        pad_ += value;
        break;
      case ItemOptionLevelInt::kIncMad:
        mad_ += value;
        break;
      case ItemOptionLevelInt::kIncPdd:
        pdd_ += value;
        break;
      case ItemOptionLevelInt::kIncMdd:
        mdd_ += value;
        break;
      case ItemOptionLevelInt::kIncSpeed:
        speed_ += value;
        break;
      case ItemOptionLevelInt::kIncJump:
        jump_ += value;
        break;
      case ItemOptionLevelInt::kIncMaxDamage:
        inc_max_damage_ += value;
        break;
      case ItemOptionLevelInt::kIncExpR:
        inc_exp_r_ += value;
        break;
      case ItemOptionLevelInt::kIncPqExpR:
        inc_pq_exp_r_ += value;
        break;
      case ItemOptionLevelInt::kIncPadLv:
        inc_pad_lv_ += value;
        break;
      case ItemOptionLevelInt::kIncMadLv:
        inc_mad_lv_ += value;
        break;
      case ItemOptionLevelInt::kIncCriticaldamageMin:
        inc_critical_dam_min_ += value;
        break;
      case ItemOptionLevelInt::kIncCriticaldamageMax:
        inc_critical_dam_max_ += value;
        break;
      case ItemOptionLevelInt::kIncTerR:
        inc_ter_r_ += value;
        break;
      case ItemOptionLevelInt::kIncAsrR:
        inc_asr_r_ += value;
        break;
      case ItemOptionLevelInt::kReduceCooltime:
        reduce_cool_time_ += value;
        break;
      case ItemOptionLevelInt::kMpconReduce:
        mp_con_reduce_ += value;
        break;
      case ItemOptionLevelInt::kIncMesoProp:
        meso_up_by_item_ += value;
        break;
      case ItemOptionLevelInt::kIncRewardProp:
        item_up_by_item_ += value;
        break;
      case ItemOptionLevelInt::kDamReflect:
        dam_reflect_ += value;
        break;
      case ItemOptionLevelInt::kIncPadR:
        rate.pad_r += value;
        break;
      case ItemOptionLevelInt::kIncPddR:
        rate.pdd_r += value;
        break;
      case ItemOptionLevelInt::kIncMadR:
        rate.mad_r += value;
        break;
      case ItemOptionLevelInt::kIncMddR:
        rate.mdd_r += value;
        break;
      case ItemOptionLevelInt::kIncAccR:
        rate.acc_r += value;
        break;
      case ItemOptionLevelInt::kIncEvaR:
        rate.eva_r += value;
        break;
      default:
        break;
    }
  }
}

void SecondaryStat::ApplySocketOption(const wz::ItemOptionLevelData* data,
                                      SecondaryStatRateOption& rate) {
  if (data == nullptr) {
    return;
  }
  acc_ += data->inc_acc();
  eva_ += data->inc_eva();
  pad_ += data->inc_pad();
  mad_ += data->inc_mad();
  pdd_ += data->inc_pdd();
  mdd_ += data->inc_mdd();
  speed_ += data->inc_speed();
  jump_ += data->inc_jump();
  inc_critical_dam_min_ += data->inc_criticaldamage_min();
  inc_critical_dam_max_ += data->inc_criticaldamage_max();
  inc_ter_r_ += data->inc_ter_r();
  inc_asr_r_ += data->inc_asr_r();
  reduce_cool_time_ += data->reduce_cooltime();
  mp_con_reduce_ += data->mpcon_reduce();
  meso_up_by_item_ += data->inc_meso_prop();
  item_up_by_item_ += data->inc_reward_prop();
  dam_reflect_ += data->dam_reflect();
  rate.acc_r += data->inc_acc_r();
  rate.eva_r += data->inc_eva_r();
  rate.pad_r += data->inc_pad_r();
  rate.mad_r += data->inc_mad_r();
  rate.pdd_r += data->inc_pdd_r();
  rate.mdd_r += data->inc_mdd_r();
}

void SecondaryStat::ApplyCashItemOption(const item::CashItemOption& cash,
                                        const int64_t now) {
  if (!cash.IsActive(now)) {
    return;
  }
  for (const int32_t option : cash.options) {
    const int32_t value = item::CashItemOption::GetCashItemOptionValue(option);
    switch (item::CashItemOption::GetCashItemOptionType(option)) {
      case item::CashItemOptionType::kPad:
        pad_ += value;
        break;
      case item::CashItemOptionType::kMad:
        mad_ += value;
        break;
      case item::CashItemOptionType::kPdd:
        pdd_ += value;
        break;
      case item::CashItemOptionType::kMdd:
        mdd_ += value;
        break;
      case item::CashItemOptionType::kAcc:
        acc_ += value;
        break;
      case item::CashItemOptionType::kEva:
        eva_ += value;
        break;
      case item::CashItemOptionType::kJump:
        jump_ += value;
        break;
      case item::CashItemOptionType::kSpeed:
        speed_ += value;
        break;
      default:
        break;
    }
  }
}

void SecondaryStat::SetFrom(const character::CharacterData& character,
                            const BasicStat& basic,
                            const EquippedItems& equipped,
                            const EquippedSetItems& sets,
                            const ForcedStat& forced,
                            const ItemOptionContext& options) {
  inc_max_damage_ = 0;
  pad_ = 0;
  item_pad_r_ = 0;
  pdd_ = 0;
  item_pdd_r_ = 0;
  mad_ = 0;
  item_mad_r_ = 0;
  mdd_ = 0;
  item_mdd_r_ = 0;
  acc_ = 0;
  item_acc_r_ = 0;
  eva_ = 0;
  item_eva_r_ = 0;
  speed_ = kBaseSpeedJump;
  jump_ = kBaseSpeedJump;
  inc_pq_exp_r_ = 0;
  inc_pad_lv_ = 0;
  inc_mad_lv_ = 0;
  inc_exp_r_ = 0;
  inc_critical_dam_min_ = 0;
  inc_critical_dam_max_ = 0;
  inc_ter_r_ = 0;
  inc_asr_r_ = 0;
  reduce_cool_time_ = 0;
  mp_con_reduce_ = 0;
  dam_reflect_ = 0;
  meso_up_by_item_ = 0;
  item_up_by_item_ = 0;

  for (const auto& [info, count] : sets.view()) {
    for (const wz::SetItemEffect& effect : info->effects) {
      if (effect.count > count) {
        continue;
      }
      pad_ += effect.inc_pad;
      pdd_ += effect.inc_pdd;
      mad_ += effect.inc_mad;
      mdd_ += effect.inc_mdd;
      acc_ += effect.inc_acc;
      eva_ += effect.inc_eva;
      jump_ += effect.inc_jump;
      speed_ += effect.inc_speed;
      inc_pq_exp_r_ += effect.inc_pq_exp_r;
    }
  }

  // 0xD1F470 reads job and level (Empress Might included) from BasicStat
  const int32_t job = basic.job;
  const int32_t level = basic.level;
  const int16_t weapon = static_cast<int16_t>(item::BodyPart::kWeapon);
  if (equipped.Find(weapon, false) == nullptr && IsPirateJob(job)) {
    pad_ += level > kPirateBarehandMaxLevel
                ? kPirateBarehandPad
                : static_cast<int32_t>(level * kPirateBarehandPadPerLevel +
                                       kPirateBarehandPadBase);
  }
  SecondaryStatRateOption option_rate;
  const bool item_options = options.dispel_item_option <= 0 &&
                            options.dispel_item_option_by_field <= 0 &&
                            options.field_type != kFieldTypePvp;
  for (const EquippedItem& worn : equipped.view()) {
    if (!worn.cash && IsTamingMobPart(worn.part) &&
        options.ride_vehicle_id / kVehicleTypeDivisor !=
            kTamingMobVehicleType) {
      continue;
    }
    if (IsNoPotentialFieldtype(worn.item, options.field_type) ||
        worn.zero_beta_hidden) {
      continue;
    }
    const item::ItemSlotEquipBase equip = item::GetEquipStats(*worn.equip);
    pad_ += equip.pad;
    pdd_ += equip.pdd;
    mad_ += equip.mad;
    mdd_ += equip.mdd;
    acc_ += equip.acc;
    eva_ += equip.eva;
    speed_ += equip.speed;
    jump_ += equip.jump;
    if (!item_options) {
      continue;
    }
    if (worn.equip->base.IsCashItem()) {
      ApplyCashItemOption(worn.equip->cash_item_option, options.now);
    }
    const EquippedItemOptions& lines = worn.options;
    ApplyItemOption(lines.soul, option_rate);
    for (const wz::ItemOptionLevelData* socket : lines.sockets) {
      ApplySocketOption(socket, option_rate);
    }
    // A Zero weapon's lines count twice, once per weapon form
    const bool weapon_part = !worn.cash && worn.part == weapon;
    const int32_t times =
        weapon_part && item::IsZeroWeaponItem(worn.equip->base.item_id) ? 2 : 1;
    for (size_t line = lines.first_line; line < lines.last_line; ++line) {
      for (int32_t i = 0; i < times; ++i) {
        ApplyItemOption(lines.lines[line], option_rate);
      }
    }
  }
  // The NonBP loop reads the real arrays with BasicStat's filters
  std::array<const item::ItemSlotEquip*, kMaxStatBodyPart + 1> real_cash{};
  for (const EquippedItem& worn : equipped.view()) {
    if (worn.cash) {
      real_cash[static_cast<size_t>(worn.part)] = worn.equip;
    }
  }
  const auto apply_non_bp = [&](const item::ItemSlotEquip& equip,
                                const uint8_t array) {
    if (array != kStatNonBpArray) {
      const item::ItemSlotEquipBase stats = item::GetEquipStats(equip);
      pad_ += stats.pad;
      mad_ += stats.mad;
      pdd_ += stats.pdd;
      mdd_ += stats.mdd;
      acc_ += stats.acc;
      eva_ += stats.eva;
      speed_ += stats.speed;
      jump_ += stats.jump;
      if (item_options && equip.base.IsCashItem()) {
        ApplyCashItemOption(equip.cash_item_option, options.now);
      }
      return;
    }
    const wz::ItemTemplate* item =
        wz::ItemInfo::Get().GetItem(equip.base.item_id);
    if (!item_options || item == nullptr) {
      return;
    }
    for (size_t socket = 0; socket < item::kEquipSocketCount; ++socket) {
      if ((equip.option.socket_state & (kNonBpFilledSocketFlag << socket)) !=
          0) {
        ApplySocketOption(wz::ItemOptionInfo::Get().GetSocketOption(
                              equip.option.sockets[socket]),
                          option_rate);
      }
    }
    if (equip.base.IsCashItem()) {
      ApplyCashItemOption(equip.cash_item_option, options.now);
    }
    if (!equip.IsReleased()) {
      return;
    }
    const PotentialOptionLines lines = GetPotentialOptionLines(equip);
    if (lines.first < lines.last) {
      const item::PotentialOptionLevels levels =
          item::GetItemPotentialOptionLevel(equip, item);
      for (size_t line = lines.first; line < lines.last; ++line) {
        ApplyItemOption(wz::ItemOptionInfo::Get().GetItemOptionLevelData(
                            equip.GetPotentialOption(line), levels[line]),
                        option_rate);
      }
    }
  };
  std::array<const item::ItemSlotEquip*, inventory::kZeroPartCount>
      zero_parts{};
  for (const NonBpEquippedItem& worn : equipped.non_bp()) {
    if (!worn.real) {
      continue;
    }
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
  // SecondaryStat::ApplyCoreAura 0xD0AA50
  const character::CoreAura& aura = character.ex().core_aura;
  pad_ += aura.pad;
  mad_ += aura.mad;
  // SecondaryStat::ApplyConditionalItemProperty 0xD0A8E0: Additional STAT_INC
  const AdditionalStatInc& inc = equipped.stat_inc;
  pad_ += inc.pad;
  mad_ += inc.mad;
  pdd_ += inc.pdd;
  mdd_ += inc.mdd;
  acc_ += inc.acc;
  eva_ += inc.eva;
  speed_ += inc.speed;
  jump_ += inc.jump;

  for (const SkillId skill_id : kAccEvaXySkills) {
    const wz::SkillLevelData data = LearnedLevelData(character, skill_id);
    acc_ += data.x();
    eva_ += data.y();
  }
  mad_ += LearnedLevelData(character, kMadSkill).mad();
  for (const SkillId skill_id : kAccEvaSkills) {
    const wz::SkillLevelData data = LearnedLevelData(character, skill_id);
    acc_ += data.acc();
    eva_ += data.eva();
  }
  const int32_t novice_root = skill::GetNoviceSkillRoot(job);
  const skill::SkillLevel first = skill::GetSkillLevel(
      character, novice_root * skill::kSkillsPerRoot + kNoviceStatSkill1);
  const skill::SkillLevel second = skill::GetSkillLevel(
      character, novice_root * skill::kSkillsPerRoot + kNoviceStatSkill2);
  const skill::SkillLevel& novice =
      first.level <= second.level ? second : first;
  if (novice.level > 0 && novice.entry != nullptr) {
    const wz::SkillLevelData data = novice.entry->GetLevelData(novice.level);
    pad_ += data.x();
    mad_ += data.y();
    acc_ += data.z();
    eva_ += data.z();
  }
  // 0xD210B4: the mastery skills' x values, only when a mastery applies
  const EquippedItem* worn_weapon = equipped.Find(weapon, false);
  const int32_t weapon_type = static_cast<int32_t>(character::GetWeaponType(
      worn_weapon != nullptr ? worn_weapon->equip->base.item_id : 0));
  const int32_t character_job = character.character_stat().job;
  const combat::CharacterDataSkillSource skills(character);
  combat::WeaponMasteryBonus mastery_bonus;
  if (combat::GetWeaponMasteryForWT(skills, character_job, weapon_type,
                                    GetMasteryAttackType(job), kMasteryNoSkill,
                                    combat::IsEquipedDualDagger(character),
                                    &mastery_bonus) != 0) {
    acc_ += mastery_bonus.acc;
    pad_ += mastery_bonus.pad;
  }
  combat::CalcDamageUser mastery_user;
  mastery_user.job = character_job;
  mastery_user.skills = &skills;
  if (int32_t mastery_mad = 0;
      combat::GetMagicMastery(mastery_user, weapon_type, &mastery_mad) != 0) {
    mad_ += mastery_mad;
  }
  speed_ += GetSkillSpeed(character, job);
  pad_ += inc_pad_lv_ * (level / kIncLvStep);
  mad_ += inc_mad_lv_ * (level / kIncLvStep);

  if (forced.pad > 0) {
    pad_ = forced.pad;
  }
  if (forced.pdd > 0) {
    pdd_ = forced.pdd;
  }
  if (forced.mad > 0) {
    mad_ = forced.mad;
  }
  if (forced.mdd > 0) {
    mdd_ = forced.mdd;
  }
  if (forced.acc > 0) {
    acc_ = forced.acc;
  }
  if (forced.eva > 0) {
    eva_ = forced.eva;
  }
  if (forced.speed > 0) {
    speed_ = forced.speed;
  }
  if (forced.jump > 0) {
    jump_ = forced.jump;
  }
  item_pad_r_ += option_rate.pad_r;
  item_pdd_r_ += option_rate.pdd_r;
  item_mad_r_ += option_rate.mad_r;
  item_mdd_r_ += option_rate.mdd_r;
  item_acc_r_ += option_rate.acc_r;
  item_eva_r_ += option_rate.eva_r;

  inc_max_damage_ = std::clamp(inc_max_damage_, 0, kMaxIncMaxDamage);
  pad_ = std::clamp(pad_, 0, kMaxPadMad);
  mad_ = std::clamp(mad_, 0, kMaxPadMad);
  const int32_t max_defense =
      IsPageLineJob(job) ? kMaxDefensePageLine : kMaxDefenseDefault;
  pdd_ = std::clamp(pdd_, 0, max_defense);
  mdd_ = std::clamp(mdd_, 0, max_defense);
  acc_ = std::clamp(acc_, 0, kMaxAccEva);
  eva_ = std::clamp(eva_, 0, kMaxAccEva);
  speed_ = std::max(speed_, kBaseSpeedJump);
  jump_ = std::max(jump_, kBaseSpeedJump);
  attack_item_option_.SetFrom(equipped, sets, options);
  attack_socket_item_option_ = attack_item_option_;
  attack_socket_item_option_.AddSocketOptions(equipped, options);
}

namespace {

using Cts = CharacterTemporaryStat;
using LevelField = int32_t (wz::SkillLevelData::*)() const;

// Every rate the getters apply is a percent
constexpr int32_t kPercent = 100;
constexpr double kPercentDouble = 100.0;

// SecondaryStat::GetIncPAD 0xD04330: buffs scale with the energy charge
constexpr int32_t kViperChargeJobFirst = 510;
constexpr int32_t kViperChargeJobLast = 512;
// get_viper_charge_skill 0xCE2180 checks these in order, the last one wins
constexpr auto kViperChargeSkills = std::to_array<SkillId>({
    SkillId::kInfighterEnergyCharge,
    SkillId::kBuccaneerSupercharge,
    SkillId::kViperUltraCharge,
});

// ComboAbilityBuff n counts hits, every 10 is one step of the combo skill
constexpr int32_t kComboStep = 10;
// GetPAD 0xD0C610: a Legend (job 2000) takes this combo skill instead
constexpr SkillId kLegendComboSkill = SkillId::kLegendTutorialSkill17;

// GetPAD 0xD0C610: jobs 420 to 422 and 120 to 122 have a shield mastery
constexpr int32_t kShadowerLineFirst = 420;
constexpr int32_t kShadowerLineLast = 422;
// GetPAD 0xD0C610: the secondary of these id / 10 groups counts as a shield
constexpr int32_t kShadowerSecondaryGroup = 135228;
constexpr int32_t kPageSecondaryGroup = 135221;
constexpr int32_t kItemGroupDivisor = 10;
// get_shield_mastery 0xCDE500: job lines (job / 10) whose Shield Mastery adds
constexpr int32_t kKnightShieldLine = 12;
constexpr int32_t kKnightShieldFirst = 121;
constexpr int32_t kThiefShieldLine = 42;
constexpr int32_t kThiefShieldFirst = 420;

// GetPAD 0xD0C610: Ahoy Mateys links w to PAD, any other link its pad
constexpr SkillId kSpiritLinkWSkill = SkillId::kCaptainAhoyMateys;
// GetPDD 0xD0D7C0 skips this SpiritLink reason, it has no Skill.wz entry
constexpr int32_t kUnknownJettSkill5720010 = 5'720'010;
// GetSpeed 0xD0F300 adds the link's u only while this n bit is set
constexpr int32_t kSpiritLinkSpeedBit = 0x4;

// get_pvp_race_effect_skill_id 0xC70B60: novice root * 10000 + 93
constexpr int32_t kPvpRaceEffectSkill = 93;

// GetMAD 0xD0D120: BlessOfDarkness n 1, 2 and 3 give these percents of y
constexpr int32_t kBlessOfDarknessOneStack = 1;
constexpr int32_t kBlessOfDarknessTwoStacks = 2;
constexpr int32_t kBlessOfDarknessThreeStacks = 3;
constexpr int32_t kBlessOfDarknessOnePercent = 30;
constexpr int32_t kBlessOfDarknessTwoPercent = 80;

// GetPDD 0xD0D7C0: CarnivalDefence n holds PDD / 1000 and MDD % 1000
constexpr int32_t kCarnivalDefenceDivisor = 1000;

// Job_GetJettDummyBulletItemId 0xC6C400: a Jett adds this bullet's incPAD
struct JettBullet {
  int32_t job = 0;
  int32_t item_id = 0;
};
constexpr auto kJettBullets = std::to_array<JettBullet>({
    {.job = 508, .item_id = 2'330'010},
    {.job = 570, .item_id = 2'330'011},
    {.job = 571, .item_id = 2'330'012},
    {.job = 572, .item_id = 2'330'013},
});

// GetDecreasedSpeed 0xD07E70 divides a slow by -100.0 (dbl_1B0AFB0)
constexpr double kSlowDivisor = -100.0;

// SKILLENTRY::GetLevelData 0xCBE7A0 reads level 1 for a level out of range
wz::SkillLevelData ClientLevelData(const wz::SkillEntry& entry,
                                   const int32_t level) {
  const bool in_range = level >= 1 && level <= entry.level_count();
  return entry.GetLevelData(in_range ? level : 1);
}

LearnedSkill FindLearnedSkill(const character::CharacterData& character,
                              const SkillId skill_id) {
  return GetLearnedSkill(character, skill::SkillIdValue(skill_id));
}

int32_t AddRate(const int32_t value, const int64_t rate) {
  return value + static_cast<int32_t>(int64_t{value} * rate / kPercent);
}

// (int)((percent + 100.0) / 100.0 * value), how the debuff skills scale
int32_t ScaleUp(const int32_t value, const int32_t percent) {
  return static_cast<int32_t>((static_cast<double>(percent) + kPercentDouble) /
                              kPercentDouble * static_cast<double>(value));
}

// (int)((100.0 - percent) / 100.0 * value), ExtremeArchery's cut
int32_t ScaleDown(const int32_t value, const int32_t percent) {
  return static_cast<int32_t>((kPercentDouble - static_cast<double>(percent)) /
                              kPercentDouble * static_cast<double>(value));
}

int32_t Job(const character::CharacterData& character) {
  return character.character_stat().job;
}

// SecondaryStat::GetIncPAD 0xD04330, GetIncACC 0xD044A0 and siblings, bBase 0
int32_t GetIncTemporaryStat(const character::CharacterData& character,
                            const TemporaryStats& temporary, const Cts stat,
                            const LevelField charge_field) {
  const int32_t energy_charge = temporary.viper_energy_charge();
  const int32_t value = temporary.GetValue(stat);
  const int32_t job = Job(character);
  if (job < kViperChargeJobFirst || job > kViperChargeJobLast) {
    return value;
  }
  const LearnedSkill charge =
      GetLearnedSkill(character, GetViperChargeSkill(character));
  if (charge.entry == nullptr) {
    return value;
  }
  if (charge.level > 0 && energy_charge != 0) {
    const int32_t inc =
        (ClientLevelData(*charge.entry, charge.level).*charge_field)();
    return value >= inc ? 2 * value : value + inc;
  }
  if (charge.level <= 0) {
    return value;
  }
  const int32_t inc = std::max(
      value, (ClientLevelData(*charge.entry, charge.level).*charge_field)());
  return inc != 0 ? inc / 2 + value : value;
}

struct BlessSkill {
  const wz::SkillEntry* entry = nullptr;
  int32_t level = 0;
};

// SecondaryStat::GetBlessSkill 0xD04EB0: the first bless set, at level n
BlessSkill GetBlessSkill(const TemporaryStats& temporary) {
  struct BlessStat {
    Cts stat;
    SkillId skill;
  };
  constexpr auto kBlessStats = std::to_array<BlessStat>({
      {.stat = Cts::kBless, .skill = SkillId::kClericBless},
      {.stat = Cts::kAdvancedBless, .skill = SkillId::kBishopAdvancedBlessing},
      {.stat = Cts::kUsefulAdvancedBless,
       .skill = SkillId::kNoviceDecentAdvancedBlessing},
  });
  for (const BlessStat& bless : kBlessStats) {
    if (const int32_t level = temporary.GetValue(bless.stat); level != 0) {
      return {.entry = wz::SkillInfo::Get().GetSkill(
                  skill::SkillIdValue(bless.skill)),
              .level = level};
    }
  }
  return {};
}

// SecondaryStat::GetBlessIncPAD 0xD04F90 (x), GetBlessIncMAD (y) and siblings
int32_t GetBlessInc(const TemporaryStats& temporary, const LevelField field) {
  const BlessSkill bless = GetBlessSkill(temporary);
  if (bless.entry == nullptr) {
    return 0;
  }
  return (ClientLevelData(*bless.entry, bless.level).*field)();
}

SkillId GetComboAbilitySkill(const int32_t job) {
  return job == job::JobId(job::Job::kLegend) ? kLegendComboSkill
                                              : SkillId::kAranComboAbility;
}

// min(x, combo / 10) times per_step of a learned combo skill
int32_t GetComboStepBonus(const character::CharacterData& character,
                          const SkillId skill_id, const int32_t combo,
                          const LevelField per_step) {
  const LearnedSkill learned = FindLearnedSkill(character, skill_id);
  if (learned.entry == nullptr || learned.level <= 0) {
    return 0;
  }
  const wz::SkillLevelData data =
      ClientLevelData(*learned.entry, learned.level);
  return std::min(data.x(), combo / kComboStep) * (data.*per_step)();
}

bool IsShadowerLineJob(const int32_t job) {
  return job >= kShadowerLineFirst && job <= kShadowerLineLast;
}

int16_t EquippedPosition(const item::BodyPart part, const bool cash) {
  const auto value = static_cast<int16_t>(part);
  return static_cast<int16_t>(
      -(cash ? value + inventory::kCashEquipOffset : value));
}

const item::ItemSlot* GetEquippedItem(const character::CharacterData& character,
                                      const item::BodyPart part,
                                      const bool cash) {
  return character.GetItem(inventory::InventoryType::kEquip,
                           EquippedPosition(part, cash));
}

int32_t GetNormalItemId(const character::CharacterData& character,
                        const item::BodyPart part) {
  const item::ItemSlot* slot = GetEquippedItem(character, part, false);
  return slot != nullptr ? item::Base(*slot).item_id : 0;
}

// GetPAD 0xD0C610: CharacterData +723 (the normal shield slot) as a shield
bool IsShieldMasterySecondary(const character::CharacterData& character) {
  const int32_t item_id = GetNormalItemId(character, item::BodyPart::kShield);
  if (item_id == 0) {
    return false;
  }
  const int32_t job = Job(character);
  const int32_t group = item_id / kItemGroupDivisor;
  return (IsShadowerLineJob(job) && group == kShadowerSecondaryGroup) ||
         (IsPageLineJob(job) && group == kPageSecondaryGroup);
}

// get_shield_mastery 0xCDE500: Shield Mastery x adds to the GetPDD, GetMDD rate
int32_t GetShieldMasteryDefenseRate(const character::CharacterData& character) {
  const int32_t job = Job(character);
  SkillId skill_id = SkillId::kThiefShieldMastery;
  if (job / kLineDivisor == kKnightShieldLine && job >= kKnightShieldFirst) {
    skill_id = SkillId::kKnightShieldMastery;
  } else if (job / kLineDivisor != kThiefShieldLine ||
             job < kThiefShieldFirst) {
    return 0;
  }
  const LearnedSkill learned = FindLearnedSkill(character, skill_id);
  if (learned.entry == nullptr || learned.level == 0) {
    return 0;
  }
  return ClientLevelData(*learned.entry, learned.level).x();
}

// The skill a CTS reason names, read at level n (DisOrder, Thread, TrueSight)
const wz::SkillEntry* GetReasonSkill(const TemporaryStats& temporary,
                                     const Cts stat) {
  return wz::SkillInfo::Get().GetSkill(temporary.GetReason(stat));
}

// GetPAD 0xD0C610 and GetMAD 0xD0D120: Thread's attack percent
int32_t GetThreadAttackPercent(const int32_t reason,
                               const wz::SkillLevelData& data) {
  switch (static_cast<SkillId>(reason)) {
    case SkillId::kCrusaderPanic:
      return data.z();
    case SkillId::kMercedes4SpikesRoyale:
      return 0;
    case SkillId::kDSlayer4DemonCry:
      return data.v();
    default:
      return data.x();
  }
}

// GetPDD 0xD0D7C0 and GetMDD 0xD0E360: Thread's defense percent
int32_t GetThreadDefensePercent(const int32_t reason,
                                const wz::SkillLevelData& data) {
  switch (static_cast<SkillId>(reason)) {
    case SkillId::kCrusaderPanic:
      return 0;
    case SkillId::kNightLordFrailtyCurse:
      return data.z();
    case SkillId::kMercedes4SpikesRoyale:
      return data.x();
    default:
      return data.y();
  }
}

// DisOrder, Thread and (defense only) TrueSight, then the PvP race effect
int32_t ApplyDebuffSkills(const character::CharacterData& character,
                          const TemporaryStats& temporary, int32_t value,
                          const bool defense) {
  if (temporary.GetValue(Cts::kDisOrder) != 0) {
    if (const wz::SkillEntry* entry = GetReasonSkill(temporary, Cts::kDisOrder);
        entry != nullptr) {
      const wz::SkillLevelData data =
          ClientLevelData(*entry, temporary.GetValue(Cts::kDisOrder));
      value = ScaleUp(value, defense ? data.y() : data.x());
    }
  }
  if (const int32_t level = temporary.GetValue(Cts::kThread); level != 0) {
    if (const wz::SkillEntry* entry = GetReasonSkill(temporary, Cts::kThread);
        entry != nullptr) {
      const wz::SkillLevelData data = ClientLevelData(*entry, level);
      const int32_t reason = temporary.GetReason(Cts::kThread);
      value = ScaleUp(value, defense ? GetThreadDefensePercent(reason, data)
                                     : GetThreadAttackPercent(reason, data));
    }
  }
  if (defense) {
    if (const int32_t level = temporary.GetValue(Cts::kTrueSight); level != 0) {
      if (const wz::SkillEntry* entry =
              GetReasonSkill(temporary, Cts::kTrueSight);
          entry != nullptr) {
        value = ScaleUp(value, ClientLevelData(*entry, level).x());
      }
    }
  }
  const int32_t job = Job(character);
  if (temporary.GetValue(Cts::kPvPRaceEffect) != 0 && job / kRaceDivisor == 0) {
    const LearnedSkill race = GetLearnedSkill(
        character, skill::GetNoviceSkillRoot(job) * skill::kSkillsPerRoot +
                       kPvpRaceEffectSkill);
    if (race.entry != nullptr && race.level != 0) {
      const wz::SkillLevelData data = ClientLevelData(*race.entry, race.level);
      value = ScaleUp(value, defense ? data.y() : data.x());
    }
  }
  return value;
}

int32_t ClampAttack(const int32_t value) {
  return std::clamp(value, 0, kMaxPadMad);
}

int32_t ClampDefense(const character::CharacterData& character,
                     const int32_t value) {
  return std::clamp(
      value, 0,
      IsPageLineJob(Job(character)) ? kMaxDefensePageLine : kMaxDefenseDefault);
}

int32_t GetBulletPad(const int32_t item_id) {
  const wz::ItemTemplate* bullet = wz::ItemInfo::Get().GetItem(item_id);
  return bullet != nullptr ? bullet->inc_pad() : 0;
}

// Job_GetJettDummyBulletItemId 0xC6C400
int32_t GetJettBulletItem(const int32_t job) {
  for (const JettBullet& bullet : kJettBullets) {
    if (bullet.job == job) {
      return bullet.item_id;
    }
  }
  return 0;
}

}  // namespace

int32_t SecondaryStat::GetPad(const character::CharacterData& character,
                              const TemporaryStats& temporary,
                              const int32_t bullet_item_id,
                              const int32_t psd_pad_x, const int32_t psd_pad_r,
                              const int32_t psd_lv2pad, const int32_t inc_pad,
                              const bool shield) const {
  int32_t spirit_link = 0;
  if (temporary.GetValue(Cts::kSpiritLink) > 0) {
    const int32_t reason = temporary.GetReason(Cts::kSpiritLink);
    const LearnedSkill link = GetLearnedSkill(character, reason);
    if (link.level > 0 && link.entry != nullptr) {
      const wz::SkillLevelData data = ClientLevelData(*link.entry, link.level);
      spirit_link = reason == skill::SkillIdValue(kSpiritLinkWSkill)
                        ? data.w()
                        : data.pad();
    }
  }
  const int32_t indie = temporary.GetValue(Cts::kPyramidBonusDamageBuff) +
                        temporary.GetValue(Cts::kIndiePAD);
  int32_t value = temporary.GetExtra(Cts::kElementalCharge, 1) +
                  GetBlessInc(temporary, &wz::SkillLevelData::x) + pad_ +
                  GetIncTemporaryStat(character, temporary, Cts::kPAD,
                                      &wz::SkillLevelData::pad) +
                  GetIncTemporaryStat(character, temporary, Cts::kEPAD,
                                      &wz::SkillLevelData::epad) +
                  indie + spirit_link + psd_pad_x + inc_pad;
  if (bullet_item_id != 0) {
    value += GetBulletPad(bullet_item_id);
  }
  const int32_t job = Job(character);
  if (IsJettJob(job)) {
    value += GetBulletPad(GetJettBulletItem(job));
  }
  if (shield || IsShieldMasterySecondary(character)) {
    const bool shadower = IsShadowerLineJob(job);
    if (shadower || IsPageLineJob(job)) {
      const LearnedSkill mastery =
          FindLearnedSkill(character, shadower ? SkillId::kThiefShieldMastery
                                               : SkillId::kKnightShieldMastery);
      if (mastery.entry != nullptr && mastery.level > 0) {
        value += ClientLevelData(*mastery.entry, mastery.level).y();
      }
    }
  }
  if (temporary.GetValue(Cts::kExtremeArchery) > 0 &&
      temporary.GetReason(Cts::kExtremeArchery) ==
          skill::SkillIdValue(SkillId::kRangerRecklessHuntBow)) {
    const LearnedSkill hunt =
        FindLearnedSkill(character, SkillId::kRangerRecklessHuntBow);
    if (hunt.entry != nullptr && hunt.level > 0) {
      value += ClientLevelData(*hunt.entry, hunt.level).pad_x();
    }
  }
  if (const int32_t combo = temporary.GetValue(Cts::kComboAbilityBuff);
      combo != 0) {
    value += GetComboStepBonus(character, GetComboAbilitySkill(job), combo,
                               &wz::SkillLevelData::y);
    value += GetComboStepBonus(character, SkillId::kAran3AdvancedComboAbility,
                               combo, &wz::SkillLevelData::z);
  }
  if (temporary.GetReason(Cts::kAddAttackCount) != 0) {
    value += std::min(temporary.GetExtra(Cts::kAddAttackCount, 0),
                      temporary.GetValue(Cts::kAddAttackCount)) *
             temporary.GetExtra(Cts::kAddAttackCount, 1);
  }
  const int32_t max_level = temporary.GetValue(Cts::kMaxLevelBuff);
  const int32_t beast = temporary.GetValue(Cts::kBeastFormDamageUp);
  const int32_t howling = temporary.GetValue(Cts::kHowlingAttackDamage);
  const int32_t carnival = temporary.GetValue(Cts::kCarnivalAttack);
  const int32_t soul = temporary.GetValue(Cts::kSoulSkillDamageUp);
  int64_t rate = 0;
  if (max_level > 0 || beast > 0 || howling > 0 || carnival > 0 || soul > 0) {
    rate = int64_t{max_level} + beast + howling + carnival + soul;
  }
  if (const int32_t bat = temporary.GetValue(Cts::kNightWalkerBat); bat > 0) {
    rate += bat;
  }
  rate +=
      int64_t{psd_pad_r} + item_pad_r_ + temporary.GetValue(Cts::kIndiePADR);
  if (rate > 0) {
    value = AddRate(value, rate);
  }
  value = ApplyDebuffSkills(character, temporary, value, false);
  if (psd_lv2pad > 0) {
    value += character.character_stat().level / psd_lv2pad;
  }
  return ClampAttack(value);
}

int32_t SecondaryStat::GetMad(const character::CharacterData& character,
                              const TemporaryStats& temporary,
                              const int32_t psd_mad_x, const int32_t psd_mad_r,
                              const int32_t psd_lv2mad,
                              const int32_t dragon_fury) const {
  int32_t value = GetBlessInc(temporary, &wz::SkillLevelData::y) + mad_ +
                  temporary.GetValue(Cts::kMAD) +
                  GetIncTemporaryStat(character, temporary, Cts::kEMAD,
                                      &wz::SkillLevelData::emad) +
                  temporary.GetValue(Cts::kPyramidBonusDamageBuff) +
                  temporary.GetValue(Cts::kIndieMAD) + psd_mad_x;
  if (const int32_t stacks = temporary.GetValue(Cts::kBlessOfDarkness);
      stacks > 0) {
    const LearnedSkill darkness =
        FindLearnedSkill(character, SkillId::kLuminous2BlackBlessing);
    if (darkness.level > 0 && darkness.entry != nullptr) {
      const int32_t y = ClientLevelData(*darkness.entry, darkness.level).y();
      if (stacks == kBlessOfDarknessOneStack) {
        value += kBlessOfDarknessOnePercent * y / kPercent;
      } else if (stacks == kBlessOfDarknessTwoStacks) {
        value += kBlessOfDarknessTwoPercent * y / kPercent;
      } else if (stacks == kBlessOfDarknessThreeStacks) {
        value += y;
      }
    }
  }
  const int32_t max_level = temporary.GetValue(Cts::kMaxLevelBuff);
  const int32_t howling = temporary.GetValue(Cts::kHowlingAttackDamage);
  const int32_t carnival = temporary.GetValue(Cts::kCarnivalAttack);
  const int32_t soul = temporary.GetValue(Cts::kSoulSkillDamageUp);
  const int32_t yoyo = temporary.GetValue(Cts::kPinkbeanYoYoStack);
  int64_t rate = 0;
  if (max_level > 0 || dragon_fury > 0 || howling > 0 || carnival > 0 ||
      soul > 0 || yoyo > 0) {
    rate = int64_t{max_level} + dragon_fury + howling + carnival + soul + yoyo;
  }
  rate +=
      int64_t{psd_mad_r} + item_mad_r_ + temporary.GetValue(Cts::kIndieMADR);
  if (rate > 0) {
    value = AddRate(value, rate);
  }
  value = ApplyDebuffSkills(character, temporary, value, false);
  if (psd_lv2mad > 0) {
    value += character.character_stat().level / psd_lv2mad;
  }
  return ClampAttack(value);
}

int32_t SecondaryStat::GetPdd(const int32_t base_pdd,
                              const character::CharacterData& character,
                              const TemporaryStats& temporary,
                              const int32_t psd_pdd_r, const int32_t psd_pdd_x,
                              const bool shield, const int32_t reincarnation,
                              const int32_t mdd_to_pdd) const {
  const int32_t job = Job(character);
  int32_t value = temporary.GetValue(Cts::kEPDD) +
                  GetIncTemporaryStat(character, temporary, Cts::kPDD,
                                      &wz::SkillLevelData::pdd) +
                  temporary.GetValue(Cts::kIndiePDD) +
                  GetBlessInc(temporary, &wz::SkillLevelData::z) + pdd_ +
                  base_pdd + psd_pdd_x;
  if (const int32_t combo = temporary.GetValue(Cts::kComboAbilityBuff);
      combo != 0) {
    value += GetComboStepBonus(character, GetComboAbilitySkill(job), combo,
                               &wz::SkillLevelData::z);
  }
  const int32_t mastery = shield || IsShieldMasterySecondary(character)
                              ? GetShieldMasteryDefenseRate(character)
                              : 0;
  int32_t spirit_link = 0;
  if (temporary.GetValue(Cts::kSpiritLink) > 0) {
    const int32_t reason = temporary.GetReason(Cts::kSpiritLink);
    if (reason != skill::SkillIdValue(kSpiritLinkWSkill) &&
        reason != kUnknownJettSkill5720010) {
      const LearnedSkill link = GetLearnedSkill(character, reason);
      if (link.entry != nullptr) {
        spirit_link = ClientLevelData(*link.entry, link.level).y();
      }
    }
  }
  const int32_t carnival_value = temporary.GetValue(Cts::kCarnivalDefence);
  const int32_t carnival =
      carnival_value != 0 ? carnival_value / kCarnivalDefenceDivisor - kPercent
                          : 0;
  const int64_t rate = int64_t{mastery} + spirit_link + carnival + item_pdd_r_ +
                       temporary.GetValue(Cts::kDDR) +
                       temporary.GetValue(Cts::kIndiePDDR) + psd_pdd_r +
                       reincarnation;
  if (rate != 0) {
    value = AddRate(value, rate);
  }
  value = ApplyDebuffSkills(character, temporary, value, true);
  if (const int32_t cut = temporary.GetExtra(Cts::kExtremeArchery, 0);
      cut != 0 && temporary.GetReason(Cts::kExtremeArchery) ==
                      skill::SkillIdValue(SkillId::kRangerRecklessHuntBow)) {
    value = ScaleDown(value, cut);
  }
  value += mdd_to_pdd;
  if (temporary.GetValue(Cts::kHalfstatByDebuff) != 0) {
    value /= 2;
  }
  return ClampDefense(character, value);
}

int32_t SecondaryStat::GetBasicPdd(const int32_t base_pdd,
                                   const character::CharacterData& character,
                                   const TemporaryStats& temporary,
                                   const int32_t psd_pdd_r,
                                   const int32_t psd_pdd_x) const {
  int32_t value = GetIncTemporaryStat(character, temporary, Cts::kPDD,
                                      &wz::SkillLevelData::pdd) +
                  temporary.GetValue(Cts::kIndiePDD) +
                  GetBlessInc(temporary, &wz::SkillLevelData::z) +
                  temporary.GetValue(Cts::kEPDD) + pdd_ + base_pdd + psd_pdd_x;
  if (const int32_t combo = temporary.GetValue(Cts::kComboAbilityBuff);
      combo != 0) {
    value += GetComboStepBonus(character, GetComboAbilitySkill(Job(character)),
                               combo, &wz::SkillLevelData::z);
  }
  const int32_t rated =
      psd_pdd_x +
      static_cast<int32_t>(int64_t{value} * (int64_t{psd_pdd_r} + item_pdd_r_) /
                           kPercent);
  return ClampDefense(character, base_pdd + rated + pdd_);
}

int32_t SecondaryStat::GetMdd(const int32_t base_mdd,
                              const character::CharacterData& character,
                              const TemporaryStats& temporary,
                              const int32_t psd_mdd_r, const int32_t psd_mdd_x,
                              const bool shield,
                              const int32_t pdd_to_mdd) const {
  const int32_t job = Job(character);
  int32_t value = temporary.GetValue(Cts::kEMDD) +
                  GetIncTemporaryStat(character, temporary, Cts::kMDD,
                                      &wz::SkillLevelData::mdd) +
                  temporary.GetValue(Cts::kIndieMDD) +
                  GetBlessInc(temporary, &wz::SkillLevelData::u) + mdd_ +
                  base_mdd + psd_mdd_x;
  if (const int32_t combo = temporary.GetValue(Cts::kComboAbilityBuff);
      combo != 0) {
    value += GetComboStepBonus(character, GetComboAbilitySkill(job), combo,
                               &wz::SkillLevelData::z);
  }
  const int32_t mastery = shield || IsShieldMasterySecondary(character)
                              ? GetShieldMasteryDefenseRate(character)
                              : 0;
  int32_t spirit_link = 0;
  if (temporary.GetValue(Cts::kSpiritLink) > 0) {
    const int32_t reason = temporary.GetReason(Cts::kSpiritLink);
    if (reason != skill::SkillIdValue(kSpiritLinkWSkill) &&
        reason != kUnknownJettSkill5720010) {
      const LearnedSkill link = GetLearnedSkill(character, reason);
      if (link.entry != nullptr) {
        spirit_link = ClientLevelData(*link.entry, link.level).z();
      }
    }
  }
  const int32_t carnival_value = temporary.GetValue(Cts::kCarnivalDefence);
  const int32_t carnival =
      carnival_value != 0 ? carnival_value % kCarnivalDefenceDivisor - kPercent
                          : 0;
  const int64_t rate = int64_t{mastery} + spirit_link + carnival + item_mdd_r_ +
                       temporary.GetValue(Cts::kDDR) +
                       temporary.GetValue(Cts::kIndieMDDR) + psd_mdd_r;
  if (rate != 0) {
    value = AddRate(value, rate);
  }
  value = ApplyDebuffSkills(character, temporary, value, true);
  if (const int32_t cut = temporary.GetExtra(Cts::kExtremeArchery, 0);
      cut != 0 && temporary.GetReason(Cts::kExtremeArchery) ==
                      skill::SkillIdValue(SkillId::kRangerRecklessHuntBow)) {
    value = ScaleDown(value, cut);
  }
  value += pdd_to_mdd;
  if (temporary.GetValue(Cts::kHalfstatByDebuff) != 0) {
    value /= 2;
  }
  return ClampDefense(character, value);
}

int32_t SecondaryStat::GetBasicMdd(const int32_t base_mdd,
                                   const character::CharacterData& character,
                                   const TemporaryStats& temporary,
                                   const int32_t psd_mdd_r,
                                   const int32_t psd_mdd_x) const {
  int32_t value = GetIncTemporaryStat(character, temporary, Cts::kMDD,
                                      &wz::SkillLevelData::mdd) +
                  temporary.GetValue(Cts::kIndieMDD) +
                  GetBlessInc(temporary, &wz::SkillLevelData::u) +
                  temporary.GetValue(Cts::kEMDD) + mdd_ + base_mdd + psd_mdd_x;
  if (const int32_t combo = temporary.GetValue(Cts::kComboAbilityBuff);
      combo != 0) {
    value += GetComboStepBonus(character, GetComboAbilitySkill(Job(character)),
                               combo, &wz::SkillLevelData::z);
  }
  const int32_t rated =
      psd_mdd_x +
      static_cast<int32_t>(int64_t{value} * (int64_t{psd_mdd_r} + item_mdd_r_) /
                           kPercent);
  return ClampDefense(character, base_mdd + rated + mdd_);
}

int32_t SecondaryStat::GetAcc(const character::CharacterData& character,
                              const TemporaryStats& temporary,
                              const int32_t psd_acc_r, const int32_t psd_acc_x,
                              const int32_t base_acc) const {
  int32_t value = base_acc + psd_acc_x + acc_ +
                  GetIncAcc(character, temporary) +
                  temporary.GetValue(Cts::kIndieACC) + GetBlessAcc(temporary);
  if (const int64_t rate = int64_t{psd_acc_r} + item_acc_r_; rate > 0) {
    value = AddRate(value, rate);
  }
  return std::clamp(value, 0, kMaxAccEva);
}

int32_t SecondaryStat::GetEva(const character::CharacterData& character,
                              const TemporaryStats& temporary,
                              const int32_t psd_eva_r, const int32_t psd_eva_x,
                              const int32_t base_eva) const {
  int32_t value = base_eva + psd_eva_x + eva_ +
                  GetIncEva(character, temporary) +
                  temporary.GetValue(Cts::kIndieEVA) + GetBlessEva(temporary);
  if (const int64_t rate = int64_t{psd_eva_r} + item_eva_r_ +
                           temporary.GetValue(Cts::kEVAR) +
                           temporary.GetValue(Cts::kIndieEVAR);
      rate > 0) {
    value = AddRate(value, rate);
  }
  if (const int32_t cut = temporary.GetExtra(Cts::kExtremeArchery, 0);
      cut != 0 &&
      temporary.GetReason(Cts::kExtremeArchery) ==
          skill::SkillIdValue(SkillId::kSniperRecklessHuntCrossbow)) {
    value = ScaleDown(value, cut);
  }
  return std::clamp(value, 0, kMaxAccEva);
}

int32_t SecondaryStat::GetIncSpeed(const character::CharacterData& character,
                                   const TemporaryStats& temporary) {
  return GetIncTemporaryStat(character, temporary, Cts::kSpeed,
                             &wz::SkillLevelData::speed);
}

int32_t SecondaryStat::GetIncAcc(const character::CharacterData& character,
                                 const TemporaryStats& temporary) {
  return GetIncTemporaryStat(character, temporary, Cts::kACC,
                             &wz::SkillLevelData::acc);
}

int32_t SecondaryStat::GetIncEva(const character::CharacterData& character,
                                 const TemporaryStats& temporary) {
  return GetIncTemporaryStat(character, temporary, Cts::kEVA,
                             &wz::SkillLevelData::eva);
}

int32_t GetBlessAcc(const TemporaryStats& temporary) {
  return GetBlessInc(temporary, &wz::SkillLevelData::v);
}

int32_t GetBlessEva(const TemporaryStats& temporary) {
  return GetBlessInc(temporary, &wz::SkillLevelData::w);
}

int32_t GetBlessMpConReduce(const TemporaryStats& temporary) {
  return GetBlessInc(temporary, &wz::SkillLevelData::mp_con_reduce);
}

int32_t SecondaryStat::GetSpeed(const character::CharacterData& character,
                                const TemporaryStats& temporary,
                                const int32_t psd_speed) const {
  int32_t combo_speed = 0;
  if (const int32_t combo = temporary.GetValue(Cts::kComboAbilityBuff);
      combo != 0) {
    combo_speed =
        GetComboStepBonus(character, GetComboAbilitySkill(Job(character)),
                          combo, &wz::SkillLevelData::w);
  }
  int32_t spirit_link = 0;
  if ((temporary.GetValue(Cts::kSpiritLink) & kSpiritLinkSpeedBit) != 0) {
    const LearnedSkill link =
        GetLearnedSkill(character, temporary.GetReason(Cts::kSpiritLink));
    if (link.entry != nullptr) {
      spirit_link = ClientLevelData(*link.entry, link.level).u();
    }
  }
  // 0xD0F4F9: Dash_Speed n when it is above a non-negative speed buff
  const int32_t inc = GetIncSpeed(character, temporary);
  const int32_t speed_buff =
      inc < 0 ? inc : std::max(temporary.GetValue(Cts::kDashSpeed), inc);
  return spirit_link + speed_ + speed_buff +
         temporary.GetValue(Cts::kIndieSpeed) + combo_speed + psd_speed;
}

int32_t SecondaryStat::GetJump(const TemporaryStats& temporary,
                               const int32_t psd_jump) const {
  // 0x160FAC9: the larger of Dash_Jump n and Jump n
  const int32_t jump_buff = std::max(temporary.GetValue(Cts::kDashJump),
                                     temporary.GetValue(Cts::kJump));
  return jump_ + jump_buff + temporary.GetValue(Cts::kIndieJump) + psd_jump;
}

int32_t SecondaryStat::GetDecreasedSpeed(const TemporaryStats& temporary,
                                         const int32_t speed) {
  const int32_t slow = temporary.GetValue(Cts::kSlow);
  int32_t value = speed;
  if (slow > 0) {
    value = slow;
  } else if (slow < 0) {
    value = speed + slow;
  }
  for (const Cts stat : {Cts::kFrozen, Cts::kFrozen2, Cts::kWeb}) {
    const int32_t percent = temporary.GetValue(stat);
    if (percent > 0) {
      value += static_cast<int32_t>(static_cast<double>(value * percent) /
                                    kSlowDivisor);
    } else if (percent < 0) {
      value += static_cast<int32_t>(static_cast<double>(value * percent) /
                                    kPercentDouble);
    }
  }
  if (const int32_t moving = temporary.GetValue(Cts::kKeyDownMoving);
      moving > 0 && !IsSsfShootingVehicle(temporary)) {
    return moving;
  }
  return value;
}

bool IsRidingSkillVehicle(const TemporaryStats& temporary) {
  const int32_t type =
      temporary.GetValue(Cts::kRideVehicle) / kVehicleTypeDivisor;
  return type == kRidingSkillVehicleType || type == kRidingSkillVehicleTypeEx;
}

bool IsMechanicVehicle(const TemporaryStats& temporary) {
  return IsRidingSkillVehicle(temporary) &&
         temporary.GetValue(Cts::kRideVehicle) == kMechanicVehicle;
}

bool IsSsfShootingVehicle(const TemporaryStats& temporary) {
  return temporary.GetValue(Cts::kRideVehicle) == kSsfShootingVehicle;
}

namespace {

// BasicStat::GetAccUpByInsight 0xD053C0 and GetEvaUpByInsight 0xD05420
constexpr auto kAccEvaUpByInsight = std::to_array<int32_t>(
    {0,   10,  15,  25,  40,  60,  85,  115, 150, 190, 235,
     285, 340, 400, 465, 535, 610, 690, 775, 865, 960});
// BasicStat::GetDefUpByWill 0xD055B0 (dword_1B0A618)
constexpr auto kDefUpByWill =
    std::to_array<int32_t>({0,  5,  10, 15, 20, 25, 30, 35, 40, 45, 50,
                            55, 60, 65, 70, 75, 80, 85, 90, 95, 100});
// The trait level the tables stop at, and their step
constexpr int32_t kMaxTraitLevel = 100;
constexpr int32_t kTraitStep = 5;

int32_t TraitTable(const std::array<int32_t, 21>& table, const int32_t level) {
  if (level < 0 || level > kMaxTraitLevel) {
    return 0;
  }
  return table[static_cast<size_t>(level / kTraitStep)];
}

// The CalcBase* weights (dbl_1B0AF58 0.4, dbl_1ADB048 1.5, ...)
constexpr double kDefenseMainWeight = 1.5;
constexpr double kDefenseSubWeight = 0.4;
constexpr double kAccMainWeight = 1.6;
constexpr double kAccLukWeight = 0.8;
constexpr double kAccSubWeight = 0.4;
constexpr double kEvaLukWeight = 1.4;
constexpr double kEvaMainWeight = 0.6;
constexpr double kEvaSubWeight = 0.2;

}  // namespace

int32_t GetAccUpByInsight(const BasicStat& basic) {
  return TraitTable(kAccEvaUpByInsight, basic.insight);
}

int32_t GetEvaUpByInsight(const BasicStat& basic) {
  return TraitTable(kAccEvaUpByInsight, basic.insight);
}

int32_t GetDefUpByWill(const BasicStat& basic) {
  return TraitTable(kDefUpByWill, basic.will);
}

int32_t CalcBasePdd(const BasicStat& basic) {
  return static_cast<int32_t>(static_cast<double>(GetDefUpByWill(basic)) +
                              basic.dex * kDefenseSubWeight +
                              basic.str * kDefenseMainWeight +
                              kDefenseSubWeight * basic.luk);
}

int32_t CalcBaseMdd(const BasicStat& basic) {
  return static_cast<int32_t>(static_cast<double>(GetDefUpByWill(basic)) +
                              basic.luk * kDefenseSubWeight +
                              basic.int_ * kDefenseMainWeight +
                              kDefenseSubWeight * basic.dex);
}

int32_t CalcBasePacc(const BasicStat& basic) {
  return static_cast<int32_t>(static_cast<double>(GetAccUpByInsight(basic)) +
                              basic.luk * kAccLukWeight +
                              basic.dex * kAccMainWeight +
                              basic.str * kAccSubWeight);
}

int32_t CalcBaseMacc(const BasicStat& basic) {
  return static_cast<int32_t>(static_cast<double>(GetAccUpByInsight(basic)) +
                              basic.luk * kAccLukWeight +
                              basic.int_ * kAccMainWeight +
                              basic.dex * kAccSubWeight);
}

int32_t CalcBasePeva(const BasicStat& basic) {
  return static_cast<int32_t>(static_cast<double>(GetEvaUpByInsight(basic)) +
                              basic.luk * kEvaLukWeight +
                              basic.dex * kEvaMainWeight +
                              basic.str * kEvaSubWeight);
}

int32_t CalcBaseMeva(const BasicStat& basic) {
  return static_cast<int32_t>(static_cast<double>(GetEvaUpByInsight(basic)) +
                              basic.luk * kEvaLukWeight +
                              basic.int_ * kEvaMainWeight +
                              basic.dex * kEvaSubWeight);
}

bool IsVehicle(const int32_t vehicle_id) {
  constexpr int32_t kVehicleGroup = 1983;
  constexpr int32_t kVehicleGroupDivisor = 1000;
  const int32_t type = vehicle_id / kVehicleTypeDivisor;
  return type == kTamingMobVehicleType || type == kRidingSkillVehicleType ||
         type == kRidingSkillVehicleTypeEx ||
         vehicle_id / kVehicleGroupDivisor == kVehicleGroup;
}

namespace {

// CUserLocal+2016, the weapon attack speed with no weapon (inferred)
constexpr int32_t kNoWeaponAttackSpeed = 6;
// CAvatar::IsShiedEquiped 0xD43A10 tests the visible item id / 10000
constexpr int32_t kEquipCategoryDivisor = 10'000;

// get_attack_speed_degree 0xCDEBB0: these skills ignore booster and frozen
constexpr auto kNoBoosterSkills = std::to_array<SkillId>({
    SkillId::kRangerHookshot,
    SkillId::kSniperHookshot,
    SkillId::kDual1TornadoSpin,
    SkillId::kDual2SlashStorm,
    SkillId::kDual3FlyingAssaulter,
    SkillId::kDual4BloodyStorm,
    SkillId::kDual5FinalCut,
    SkillId::kUnknownJett2Skill1012,
    SkillId::kUnknownJett3Skill23,
    SkillId::kUnknownJett3Skill24,
    SkillId::kUnknownJett3Skill25,
    SkillId::kUnknownJett3Skill26,
    SkillId::kWindBreakerWindWalk,
    SkillId::kStriker3Thunder,
    SkillId::kMercedes2RisingRush,
    SkillId::kMercedes3GustDive,
    SkillId::kPhantom3RapierWit1006,
    SkillId::kDAvenger2ExceedDemonStrike1000,
    SkillId::kDAvenger2ExceedDemonStrike1007,
    SkillId::kDAvenger2ExceedDemonStrike1008,
    SkillId::kDAvenger2ExceedDemonStrike1009,
    SkillId::kDAvenger2ExceedDemonStrike1010,
    SkillId::kResHybrid3DiagonalChase,
    SkillId::kHayato2Dankuusen,
    SkillId::kUnknownHayato2Skill1010,
    SkillId::kHayato3WhirlwindCut,
    SkillId::kUnknownHayato3Skill1013,
    SkillId::kHayato4HitokiriStrike,
    SkillId::kHayato4FalconDive,
    SkillId::kKanna2ShikigamiCharm,
    SkillId::kMichael2RadiantDriver,
    SkillId::kKaiser4DragonBarrage,
    SkillId::kKaiser4DragonBarrageTransfiguration,
    SkillId::kABurster2PinkPummel,
    SkillId::kCommonAdvanceOfMagnus,
    SkillId::kCommon2WhirlwindCut,
    SkillId::kUnknownCommon2Skill1034,
    SkillId::kCommon2HitokiriStrike,
    SkillId::kCommon2FalconDive,
    SkillId::kZeroJrBurstStep,
    SkillId::kZero2FlashAssault,
    SkillId::kZero3GrandRollingCross,
    SkillId::kZero3RollingAssault,
    SkillId::kZero3AdvancedRollingAssault,
    SkillId::kZero3RollingCross,
});
// get_attack_speed_degree 0xCDEBB0: these take Leopard Reflexes' speed
constexpr auto kLeopardReflexesSkills = std::to_array<SkillId>({
    SkillId::kBeastTamer2LeopardPaw,
    SkillId::kUnknownBeastTamer2Skill1,
    SkillId::kBeastTamer2LeopardPounce,
    SkillId::kBeastTamer2LeopardRoar,
    SkillId::kBeastTamer2MachoIncarnate,
    SkillId::kBeastTamer2AdvancedThunderDash,
    SkillId::kBeastTamer2MachoDance,
    SkillId::kBeastTamer2MachoSlam,
    SkillId::kBeastTamer2ThunderDash,
});
// get_attack_speed_degree 0xCDEBB0: a fixed degree for this skill
constexpr SkillId kFixedDegreeSkill = SkillId::kZeroJrShadowRain;
constexpr int32_t kFixedAttackSpeedDegree = 6;
// get_attack_speed_degree 0xCDEBB0: Double Stab is 2 degrees faster
constexpr SkillId kFastStabSkill = SkillId::kRogueDoubleStab;
constexpr int32_t kFastStabDegrees = 2;
// get_attack_speed_degree 0xCDEBB0: degree 0 for these four skills
constexpr SkillId kZeroDegreeSkillFirst = SkillId::kUnknownCommonSkill1389;
constexpr SkillId kZeroDegreeSkillLast = SkillId::kUnknownCommonSkill1392;
// get_attack_speed_degree 0xCDEBB0: the degree range, and a plain attack's 2
constexpr int32_t kSlowestAttackSpeed = 10;
constexpr int32_t kFastestAttackSpeed = 2;
constexpr int32_t kPlainAttackDegrees = 2;

bool ContainsSkill(const std::span<const SkillId> skills,
                   const int32_t skill_id) {
  return std::ranges::any_of(skills, [skill_id](const SkillId skill) {
    return skill::SkillIdValue(skill) == skill_id;
  });
}

const item::ItemSlotEquip* GetEquip(const character::CharacterData& character,
                                    const item::BodyPart part,
                                    const bool cash) {
  const item::ItemSlot* slot = GetEquippedItem(character, part, cash);
  return slot != nullptr ? std::get_if<item::ItemSlotEquip>(slot) : nullptr;
}

// CVecCtrlUser::CalcPhysicsElements 0x1610FB0 on foot (case 0, no PvP)
constexpr int32_t kMinSpeed = 70;
constexpr int32_t kMinSpeedSlowField = 30;
constexpr int32_t kMaxSpeed = 140;
constexpr int32_t kMinJump = 80;
constexpr int32_t kMaxJump = 123;
// CalcPhysicsElements 0x1610FB0: fields 350060000 to 350069999 go to 30
constexpr int32_t kSlowFieldGroup = 35'006;
constexpr int32_t kFieldGroupDivisor = 10'000;
// CalcPhysicsElements adds 20 to the speed, the window takes it off
constexpr int32_t kPhysicsSpeedOffset = 20;

int32_t MinSpeed(const int32_t field_id) {
  return field_id / kFieldGroupDivisor == kSlowFieldGroup ? kMinSpeedSlowField
                                                          : kMinSpeed;
}

// CalcPhysicsElements 0x1610FB0 on a vehicle with its own speed (type 1)
constexpr int32_t kMaxRidingSpeed = 190;

// CTamingMobTemplate, filled by RegisterTamingMob 0xD6A890 from TamingMob.wz
struct TamingMobTemplate {
  int32_t taming_mob_id = 0;
  int32_t speed = 0;
  int32_t jump = 0;
  // userSpeed / userJump: the rider's own speed or jump instead
  bool user_speed = false;
  bool user_jump = false;
};

// RegisterTamingMob 0xD6A890: speed defaults to 100 within 80 .. 190
constexpr int32_t kTamingMobDefaultSpeed = 100;
constexpr int32_t kTamingMobMinSpeed = 80;
constexpr int32_t kTamingMobMaxSpeed = 190;
// RegisterTamingMob 0xD6A890: jump defaults to 100, at most 123
constexpr int32_t kTamingMobDefaultJump = 100;
constexpr int32_t kTamingMobMaxJump = 123;

std::vector<TamingMobTemplate> LoadTamingMobTemplates() {
  std::vector<TamingMobTemplate> templates;
  const wz::WzPackage* package = wz::GameData::Get().package("TamingMob.wz");
  if (package == nullptr) {
    return templates;
  }
  for (const wz::WzProperty image : package->root()) {
    const std::string_view name = image.name();
    const std::optional<int32_t> id =
        util::ParseInt32(name.substr(0, name.find('.')));
    if (!id.has_value()) {
      continue;
    }
    const wz::WzProperty info = image["info"];
    templates.push_back(
        {.taming_mob_id = *id,
         .speed = std::clamp(info.GetInt("speed", kTamingMobDefaultSpeed),
                             kTamingMobMinSpeed, kTamingMobMaxSpeed),
         .jump = std::min(info.GetInt("jump", kTamingMobDefaultJump),
                          kTamingMobMaxJump),
         .user_speed = info.GetInt("userSpeed", 0) != 0,
         .user_jump = info.GetInt("userJump", 0) != 0});
  }
  std::ranges::sort(templates, {}, &TamingMobTemplate::taming_mob_id);
  return templates;
}

// CTamingMobTemplate::GetTamingMobTemplate 0xD6A5F0
const TamingMobTemplate* GetTamingMobTemplate(const int32_t taming_mob_id) {
  static const std::vector<TamingMobTemplate> templates =
      LoadTamingMobTemplates();
  const auto found = std::ranges::lower_bound(
      templates, taming_mob_id, {}, &TamingMobTemplate::taming_mob_id);
  return found != templates.end() && found->taming_mob_id == taming_mob_id
             ? &*found
             : nullptr;
}

// IsWildhunterJaguarVehicle 0x6EE7B0 (dword_1ADAF64)
constexpr auto kWildHunterJaguarVehicles =
    std::to_array<int32_t>({1932015, 1932030, 1932031, 1932032, 1932033,
                            1932036, 1932100, 1932149, 1932215});
// IsDslayerWing 0x14114D0, IsElfUnicorn 0x160FB30, IsPirateRiding 0x160FB90
// and IsPhantomRiding 0x160FBF0: these mounts take no saddle or dash bonus
constexpr auto kNoBonusVehicles = std::to_array<int32_t>(
    {1932051, 1932085, 1932086, 1932087, 1932103, 1932102, 1932106, 1932107});
// is_event_vehicle_type1 0xC6AC60
constexpr int32_t kEventVehicleType1First = 1932001;
constexpr int32_t kEventVehicleType1Last = 1932002;
// is_event_vehicle_type2 0xC77D80 lists these besides the skill vehicles
constexpr auto kEventVehicleType2 = std::to_array<int32_t>(
    {1932004, 1932005, 1932006, 1932007, 1932008, 1932009, 1932010, 1932011,
     1932012, 1932013, 1932014, 1932022, 1932023, 1932025, 1932026, 1932027,
     1932028, 1932034, 1932035, 1932041, 1932043, 1932044, 1932048, 1932049,
     1932050, 1932053, 1932054, 1932055, 1932056, 1932057, 1932084, 1932088,
     1932089, 1932090, 1932093, 1932094, 1932095, 1932096, 1932110, 1932113,
     1932114, 1932115, 1932116, 1932117, 1932118, 1932120, 1932121, 1932122,
     1932123, 1932124, 1932126, 1932127, 1932128, 1932129, 1932130, 1932131,
     1932132, 1932133, 1932134, 1932135, 1932136, 1932137, 1932138, 1932139,
     1932140, 1932141, 1932143, 1932144, 1932145, 1932146, 1932147, 1932148,
     1932152, 1932153, 1932154, 1932156, 1932157, 1932158, 1932159, 1932164,
     1932165, 1932167, 1932168, 1932169, 1932174, 1932199, 1932214, 1932279,
     1932297});
// CSkillInfo::LoadEventRidingConnection 0xCD8E80 reads roots 8000 and 8001
constexpr auto kEventRidingRoots = std::to_array<int32_t>({8000, 8001});

// The vehicleID of every event riding skill, sorted
std::vector<int32_t> LoadEventRidingVehicles() {
  std::vector<int32_t> vehicles;
  for (const wz::SkillEntry& skill : wz::SkillInfo::Get().skills()) {
    if (skill.vehicle_id() != 0 &&
        std::ranges::contains(kEventRidingRoots,
                              skill::GetSkillRoot(skill.skill_id()))) {
      vehicles.push_back(skill.vehicle_id());
    }
  }
  std::ranges::sort(vehicles);
  return vehicles;
}

// is_event_vehicle 0xC77EB0
bool IsEventVehicle(const int32_t vehicle_id) {
  static const std::vector<int32_t> skill_vehicles = LoadEventRidingVehicles();
  return (vehicle_id >= kEventVehicleType1First &&
          vehicle_id <= kEventVehicleType1Last) ||
         std::ranges::binary_search(skill_vehicles, vehicle_id) ||
         std::ranges::contains(kEventVehicleType2, vehicle_id);
}

// CalcPhysicsElementsSub 0x1610120: SSF's speed is 10 per slant, at most 40
constexpr int32_t kSsfSpeedPerSlant = 10;
constexpr int32_t kSsfMaxSlantSpeed = 40;

// What CalcPhysicsElementsSub 0x1610120 gives a rider
struct RidingPhysics {
  int32_t speed = 0;
  int32_t jump = 0;
  // Type 1: the vehicle's own bounds, else the on foot ones (type 4)
  bool own_bounds = false;
};

// CalcPhysicsElementsSub 0x16104FC reads 33110000 x, which v162.4 lacks
constexpr int32_t kJaguarBoostSkill = 33110000;
// CalcPhysicsElementsSub 0x1610524: the jaguar speed and jump start at -100
constexpr int32_t kJaguarRidingStatBase = 100;

// The x of a learned skill, 0 when it is not learned or absent
int32_t LearnedX(const character::CharacterData& character,
                 const int32_t skill_id) {
  const LearnedSkill learned = GetLearnedSkill(character, skill_id);
  return learned.learned() ? learned.data().x() : 0;
}

// CalcPhysicsElementsSub 0x16104FC, physics type 2: on foot bounds
std::optional<RidingPhysics> CalcJaguarRidingPhysics(
    const character::CharacterData& character, const SecondaryStat& secondary,
    const TemporaryStats& temporary, const PassiveSkillData& psd,
    const int32_t vehicle) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(vehicle);
  const TamingMobTemplate* mob =
      item != nullptr ? GetTamingMobTemplate(item->taming_mob()) : nullptr;
  if (mob == nullptr) {
    return std::nullopt;
  }
  const int32_t speed =
      secondary.GetSpeed(character, temporary, psd.psd_speed) -
      kJaguarRidingStatBase +
      LearnedX(character,
               skill::SkillIdValue(skill::SkillId::kWildHunterJaguarRider)) +
      LearnedX(character, kJaguarBoostSkill) + mob->speed;
  const int32_t jump = secondary.GetJump(temporary, psd.psd_jump) -
                       kJaguarRidingStatBase + mob->jump;
  return RidingPhysics{.speed = speed, .jump = jump, .own_bounds = false};
}

// CalcPhysicsElementsSub 0x1610120 on a vehicle. Morphs are not ported
std::optional<RidingPhysics> CalcRidingPhysics(
    const character::CharacterData& character, const SecondaryStat& secondary,
    const TemporaryStats& temporary, const PassiveSkillData& psd) {
  const int32_t vehicle = temporary.GetValue(Cts::kRideVehicle);
  if (!IsVehicle(vehicle) || IsMechanicVehicle(temporary)) {
    return std::nullopt;
  }
  if (IsRidingSkillVehicle(temporary) &&
      std::ranges::contains(kWildHunterJaguarVehicles, vehicle)) {
    return CalcJaguarRidingPhysics(character, secondary, temporary, psd,
                                   vehicle);
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(vehicle);
  const TamingMobTemplate* mob =
      item != nullptr ? GetTamingMobTemplate(item->taming_mob()) : nullptr;
  if (mob == nullptr) {
    return std::nullopt;
  }
  int32_t speed = 0;
  int32_t jump = 0;
  for (const item::BodyPart part :
       {item::BodyPart::kSaddle, item::BodyPart::kMobEquip}) {
    const item::ItemSlot* slot = GetEquippedItem(character, part, false);
    const wz::ItemTemplate* equip =
        slot != nullptr ? wz::ItemInfo::Get().GetItem(item::Base(*slot).item_id)
                        : nullptr;
    if (equip != nullptr) {
      speed += equip->inc_speed();
      jump += equip->inc_jump();
    }
  }
  if (IsRidingSkillVehicle(temporary) && IsEventVehicle(vehicle)) {
    speed += temporary.GetValue(Cts::kDashSpeed);
    jump += temporary.GetValue(Cts::kDashJump);
  }
  if (std::ranges::contains(kNoBonusVehicles, vehicle)) {
    speed = 0;
    jump = 0;
  }
  if (IsSsfShootingVehicle(temporary)) {
    jump = 0;
    speed = std::min(
                kSsfSpeedPerSlant * temporary.GetValue(Cts::kSSFShootingAttack),
                kSsfMaxSlantSpeed) +
            temporary.GetValue(Cts::kIndieSpeed);
  }
  RidingPhysics physics{.speed = speed + mob->speed,
                        .jump = jump + mob->jump,
                        .own_bounds = !mob->user_speed && !mob->user_jump};
  if (mob->user_speed) {
    physics.speed = secondary.GetSpeed(character, temporary, psd.psd_speed);
  }
  if (mob->user_jump) {
    physics.jump = secondary.GetJump(temporary, psd.psd_jump);
  }
  return physics;
}

// The stat window's reincarnation PDD rate, no source is tracked yet
constexpr int32_t kNoReincarnation = 0;
// What GetCurStatADMax 0x17013A0 passes when no bullet is chosen
constexpr int32_t kNoBullet = 0;
// CUserLocal::GetAttackActionSpeed 0x1530F50: a plain attack has no skill
constexpr int32_t kNoSkill = 0;
// CUserLocal::GetAttackActionSpeed 0x1530F50 ignores Frozen in PvP fields
constexpr int32_t kFieldTypePvpAttackSpeed = kFieldTypePvp;

}  // namespace

bool IsShieldEquipped(const character::CharacterData& character) {
  const item::ItemSlotEquip* equip =
      GetEquip(character, item::BodyPart::kShield, true);
  if (equip == nullptr) {
    equip = GetEquip(character, item::BodyPart::kShield, false);
  }
  return equip != nullptr &&
         equip->LookItemId() / kEquipCategoryDivisor ==
             static_cast<int32_t>(item::EquipCategory::kShield);
}

int32_t GetWeaponAttackSpeed(const character::CharacterData& character) {
  const item::ItemSlot* weapon =
      GetEquippedItem(character, item::BodyPart::kWeapon, false);
  if (weapon == nullptr) {
    return kNoWeaponAttackSpeed;
  }
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(item::Base(*weapon).item_id);
  if (item == nullptr ||
      !item->info_ints().Has(wz::ItemInfoInt::kAttackSpeed)) {
    return kNoWeaponAttackSpeed;
  }
  return item->attack_speed();
}

int32_t GetAttackSpeedDegree(const character::CharacterData& character,
                             const int32_t psd_action_speed,
                             const int32_t weapon_attack_speed,
                             const int32_t skill_id, int32_t booster,
                             int32_t party_booster, const int32_t aura_booster,
                             int32_t frozen, const int32_t indie_booster) {
  if (skill_id == skill::SkillIdValue(kFixedDegreeSkill)) {
    return kFixedAttackSpeedDegree;
  }
  int32_t weapon = weapon_attack_speed;
  if (ContainsSkill(kNoBoosterSkills, skill_id)) {
    booster = 0;
    party_booster = 0;
    frozen = 0;
  } else if (ContainsSkill(kLeopardReflexesSkills, skill_id)) {
    party_booster = 0;
    frozen = 0;
    const LearnedSkill reflexes =
        FindLearnedSkill(character, SkillId::kBeastTamer2LeopardReflexes);
    booster = reflexes.level > 0 && reflexes.entry != nullptr
                  ? ClientLevelData(*reflexes.entry, reflexes.level).speed()
                  : 0;
  }
  if (skill_id == skill::SkillIdValue(kFastStabSkill)) {
    weapon -= kFastStabDegrees;
  } else if (skill_id >= skill::SkillIdValue(kZeroDegreeSkillFirst) &&
             skill_id <= skill::SkillIdValue(kZeroDegreeSkillLast)) {
    return 0;
  }
  int32_t degree = indie_booster + aura_booster + party_booster + booster +
                   weapon + psd_action_speed;
  if (frozen != 0 && degree < kSlowestAttackSpeed) {
    degree += static_cast<int32_t>(
        static_cast<double>(frozen * (kSlowestAttackSpeed - degree)) /
        kPercentDouble);
  }
  if (skill_id == 0) {
    degree -= kPlainAttackDegrees;
  }
  if (indie_booster == 0) {
    return degree <= kFastestAttackSpeed
               ? kFastestAttackSpeed
               : std::min(degree, kSlowestAttackSpeed);
  }
  return degree > 0 ? std::min(degree, kSlowestAttackSpeed) : 0;
}

int32_t GetAttackActionSpeed(const character::CharacterData& character,
                             const TemporaryStats& temporary,
                             const int32_t psd_action_speed,
                             const int32_t weapon_attack_speed,
                             const int32_t skill_id, const int32_t field_type) {
  const int32_t frozen = field_type == kFieldTypePvpAttackSpeed
                             ? 0
                             : temporary.GetValue(Cts::kFrozen);
  const int32_t booster =
      temporary.GetValue(Cts::kBooster) + temporary.GetValue(Cts::kIncBooster);
  // CUser::GetAuraBooster needs auras, which are not built
  constexpr int32_t kNoAuraBooster = 0;
  return GetAttackSpeedDegree(
      character, psd_action_speed, weapon_attack_speed, skill_id, booster,
      temporary.GetValue(Cts::kPartyBooster), kNoAuraBooster, frozen,
      temporary.GetValue(Cts::kIndieBooster));
}

PhysicsStat CalcPhysicsElements(const character::CharacterData& character,
                                const SecondaryStat& secondary,
                                const TemporaryStats& temporary,
                                const PassiveSkillData& psd,
                                const ForcedStat& forced,
                                const int32_t field_id) {
  const std::optional<RidingPhysics> riding =
      CalcRidingPhysics(character, secondary, temporary, psd);
  const bool riding_bounds = riding.has_value() && riding->own_bounds;
  int32_t max_speed =
      (riding_bounds ? kMaxRidingSpeed : kMaxSpeed) + psd.psd_speed_max;
  if (forced.speed_max != 0) {
    max_speed = forced.speed_max;
  }
  const int32_t raw_speed =
      riding.has_value()
          ? riding->speed
          : secondary.GetSpeed(character, temporary, psd.psd_speed);
  const int32_t raw_jump = riding.has_value()
                               ? riding->jump
                               : secondary.GetJump(temporary, psd.psd_jump);
  const int32_t speed = std::min(
      std::max(raw_speed, riding_bounds ? kMinSpeed : MinSpeed(field_id)),
      max_speed);
  const int32_t jump = std::min(std::max(raw_jump, kMinJump), kMaxJump);
  return {.speed = SecondaryStat::GetDecreasedSpeed(temporary, speed) +
                   kPhysicsSpeedOffset,
          .jump = jump};
}

StatWindow MakeStatWindow(const character::CharacterData& character,
                          const BasicStat& basic,
                          const SecondaryStat& secondary,
                          const PassiveSkillData& psd, const ForcedStat& forced,
                          const TemporaryStats& temporary,
                          const int32_t dragon_fury,
                          const wz::FieldTemplate* field) {
  const int32_t field_id = field != nullptr ? field->field_id() : 0;
  const int32_t field_type = field != nullptr ? field->field_type() : 0;
  const bool shield = IsShieldEquipped(character);
  const int32_t base_pdd = CalcBasePdd(basic);
  const int32_t base_mdd = CalcBaseMdd(basic);
  StatWindow window;
  window.pad = secondary.GetPad(
      character, temporary, kNoBullet, psd.pad_x, psd.pad_r, psd.lv2pad,
      temporary.GetValue(Cts::kBlessingArmorIncPAD), shield);
  window.mad = secondary.GetMad(character, temporary, psd.mad_x, psd.mad_r,
                                psd.lv2mad, dragon_fury);
  const int32_t mdd_to_pdd =
      psd.mdd2pdd *
      secondary.GetBasicMdd(base_mdd, character, temporary, psd.mdd_r,
                            psd.mdd_x) /
      kPercent;
  window.pdd =
      secondary.GetPdd(base_pdd, character, temporary, psd.pdd_r, psd.pdd_x,
                       shield, kNoReincarnation, mdd_to_pdd);
  const int32_t pdd_to_mdd =
      psd.pdd2mdd *
      secondary.GetBasicPdd(base_pdd, character, temporary, psd.pdd_r,
                            psd.pdd_x) /
      kPercent;
  window.mdd = secondary.GetMdd(base_mdd, character, temporary, psd.mdd_r,
                                psd.mdd_x, shield, pdd_to_mdd);
  const auto with_accuracy_rate = [&psd](const int32_t acc) {
    return acc + std::max(0, acc * psd.ar / kPercent);
  };
  window.acc = with_accuracy_rate(secondary.GetAcc(
      character, temporary, psd.acc_r, psd.acc_x, CalcBasePacc(basic)));
  window.magic_acc = with_accuracy_rate(secondary.GetAcc(
      character, temporary, psd.acc_r, psd.acc_x, CalcBaseMacc(basic)));
  window.eva = secondary.GetEva(character, temporary, psd.eva_r, psd.eva_x,
                                CalcBasePeva(basic));
  window.magic_eva = secondary.GetEva(character, temporary, psd.eva_r,
                                      psd.eva_x, CalcBaseMeva(basic));
  PhysicsStat physics = CalcPhysicsElements(character, secondary, temporary,
                                            psd, forced, field_id);
  // CField::GetForceSpeed 0x790D60 and GetForceJump 0x781310, range checked
  if (field != nullptr) {
    const int32_t force_speed = field->force_speed();
    if (force_speed >= MinSpeed(field_id) && force_speed <= kMaxSpeed) {
      physics.speed = force_speed + kPhysicsSpeedOffset;
    }
    const int32_t force_jump = field->force_jump();
    if (force_jump >= kMinJump && force_jump <= kMaxJump) {
      physics.jump = force_jump;
    }
  }
  window.speed = physics.speed - kPhysicsSpeedOffset;
  window.jump = physics.jump;
  window.attack_speed = GetAttackActionSpeed(
      character, temporary, psd.action_speed, GetWeaponAttackSpeed(character),
      kNoSkill, field_type);
  // CUIStat::Draw 0x12D2820 draws the range only for a weapon type
  const combat::MaxDamageArgs range_args = combat::MakeMaxDamageArgs(
      character, psd, secondary, field_id, field_type, dragon_fury);
  if (character::GetWeaponType(range_args.weapon_item_id) !=
      item::WeaponType::kNone) {
    const combat::DamageRange range = combat::GetMaxDamage(
        character, basic, secondary, psd, temporary, range_args);
    window.damage_shown = true;
    window.damage_min = range.min;
    window.damage_max = range.max;
  }
  return window;
}

int32_t GetViperChargeSkill(const character::CharacterData& character) {
  int32_t charge_skill = 0;
  for (const SkillId skill_id : kViperChargeSkills) {
    if (FindLearnedSkill(character, skill_id).level > 0) {
      charge_skill = skill::SkillIdValue(skill_id);
    }
  }
  return charge_skill;
}

}  // namespace lonems::game::stat

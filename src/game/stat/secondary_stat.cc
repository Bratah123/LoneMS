#include "game/stat/secondary_stat.h"

#include <algorithm>
#include <array>
#include <cstdint>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/skill_info.h"

namespace lonems::game::stat {

namespace {

// SecondaryStat::SetFrom 0xD1F470 starts speed and jump here
constexpr int32_t kBaseSpeedJump = 100;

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

// sub_CDF930: the bowman (job / 100 == 3) or Jett skill whose speed adds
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
  const wz::SkillEntry* entry = nullptr;
  const int32_t level =
      GetSkillLevel(character, skill::SkillIdValue(skill_id), &entry);
  if (entry == nullptr || level <= 0) {
    return {};
  }
  return entry->GetLevelData(level);
}

// sub_CDF930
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

// Taming mob, saddle and mob equip count only while riding a 190xxxx mount
bool IsTamingMobPart(const int16_t part) {
  return part == static_cast<int16_t>(item::BodyPart::kTamingMob) ||
         part == static_cast<int16_t>(item::BodyPart::kSaddle) ||
         part == static_cast<int16_t>(item::BodyPart::kMobEquip);
}

}  // namespace

void StopForceAtom::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(idx));
  packet.Encode4(static_cast<uint32_t>(count));
  packet.Encode4(static_cast<uint32_t>(weapon_id));
  packet.Encode4(static_cast<uint32_t>(angle_info.size()));
  for (const int32_t angle : angle_info) {
    packet.Encode4(static_cast<uint32_t>(angle));
  }
}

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
  packet.Encode1(defense_att_);
  packet.Encode1(defense_state_);
  packet.Encode1(pvp_damage_);
  temporary.EncodeForRemote(packet, temporary_flags, RemotePart::kAfterDefense);
  stop_force_atom_.Encode(packet);
  packet.Encode4(static_cast<uint32_t>(viper_energy_charge_));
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
  packet.Encode1(defense_att_);
  packet.Encode1(defense_state_);
  packet.Encode1(pvp_damage_);
  temporary.EncodeForLocal(packet, flag, LocalPart::kAfterDefense, now);
  packet.Encode4(static_cast<uint32_t>(viper_energy_charge_));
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
    if (!worn.cash && IsTamingMobPart(worn.part)) {
      continue;
    }
    if (IsNoPotentialFieldtype(worn.item, options.field_type) ||
        worn.zero_beta_hidden) {
      continue;
    }
    const item::ItemSlotEquipBase& equip = worn.equip->item;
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
  // SecondaryStat::ApplyCoreAura 0xD0AA50
  const character::CoreAura& aura = character.ex().core_aura;
  pad_ += aura.pad;
  mad_ += aura.mad;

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
  const wz::SkillEntry* first_entry = nullptr;
  const wz::SkillEntry* second_entry = nullptr;
  const int32_t first = GetSkillLevel(
      character, novice_root * skill::kSkillsPerRoot + kNoviceStatSkill1,
      &first_entry);
  const int32_t second = GetSkillLevel(
      character, novice_root * skill::kSkillsPerRoot + kNoviceStatSkill2,
      &second_entry);
  if (const int32_t novice_level = std::max(first, second); novice_level > 0) {
    const wz::SkillEntry* entry = first <= second ? second_entry : first_entry;
    const wz::SkillLevelData data = entry->GetLevelData(novice_level);
    pad_ += data.x();
    mad_ += data.y();
    acc_ += data.z();
    eva_ += data.z();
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
}

}  // namespace lonems::game::stat

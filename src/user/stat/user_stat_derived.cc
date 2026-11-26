#include <algorithm>
#include <array>
#include <cassert>
#include <format>
#include <memory>
#include <span>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/combat/calc_damage/set_damaged.h"
#include "game/donor/donor.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/soul_weapon.h"
#include "game/job/job.h"
#include "game/skill/item_skill/item_skill.h"
#include "game/skill/skill.h"
#include "game/skill/skill_level.h"
#include "game/stat/stat_bonus.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/social/user_guild.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/scope_exit.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"

namespace lonems::user {

namespace {

// Set skills the worn sets grant at once, and a sync's adds and removes
constexpr size_t kMaxSetItemSkills = 64;

constexpr size_t kMaxSetItemSkillChanges = 128;

// Decent records one sync adds or takes back
constexpr size_t kMaxDecentSkillChanges = 32;

using game::skill::kRemovedSkillRecordLevel;

// No StringPool 9110 / 9111 chat line for a set skill (0x16FF570 byte 1)
constexpr bool kShowSetItemSkillChatLog = false;

constexpr uint16_t kEventNameTagQuestId = 14'489;
constexpr int64_t kMillisPerDay = 86'400'000;
constexpr int16_t kStarForceChucLastPosition = -64;

uint64_t MixHash(uint64_t seed, const uint64_t value) {
  seed ^= value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
  return seed;
}

uint64_t HashSkillValues(const game::skill::SkillValues& values) {
  uint64_t hash = values.size();
  values.ForEachSkill([&](const int32_t skill_id) {
    hash =
        MixHash(hash, static_cast<uint64_t>(static_cast<uint32_t>(skill_id)));
    for (size_t i = 0; i < game::skill::kSkillValueCount; ++i) {
      hash = MixHash(hash, static_cast<uint64_t>(values.Get(skill_id, i)));
    }
  });
  return hash;
}

uint64_t HashApplySkills(const std::span<const game::stat::ApplySkill> skills) {
  uint64_t hash = skills.size();
  for (const game::stat::ApplySkill& skill : skills) {
    hash = MixHash(
        hash,
        (static_cast<uint64_t>(static_cast<uint32_t>(skill.skill_id)) << 32) |
            static_cast<uint32_t>(skill.level));
  }
  return hash;
}

bool SameEquippedSetItems(const game::stat::EquippedSetItems& a,
                          const game::stat::EquippedSetItems& b) {
  if (a.count != b.count) {
    return false;
  }
  for (size_t i = 0; i < a.count; ++i) {
    if (a.sets[i].info != b.sets[i].info ||
        a.sets[i].count != b.sets[i].count) {
      return false;
    }
  }
  return true;
}

bool SameRealEquipSkillBonus(const game::skill::RealEquipSkillBonus& a,
                             const game::skill::RealEquipSkillBonus& b) {
  if (a.all_skill != b.all_skill || a.soul_skill != b.soul_skill ||
      a.epic_skill_count != b.epic_skill_count ||
      a.decent_levels != b.decent_levels) {
    return false;
  }
  for (size_t i = 0; i < a.epic_skill_count; ++i) {
    if (a.epic_skills[i].skill_id != b.epic_skills[i].skill_id ||
        a.epic_skills[i].level != b.epic_skills[i].level) {
      return false;
    }
  }
  return std::ranges::equal(a.growth_abilities_view(),
                            b.growth_abilities_view()) &&
         std::ranges::equal(a.fix_level_abilities_view(),
                            b.fix_level_abilities_view());
}

bool SameApplySkill(const game::stat::ApplySkill& a,
                    const game::stat::ApplySkill& b) {
  return a.skill_id == b.skill_id && a.level == b.level;
}

int64_t NextCashOptionExpiry(const game::stat::EquippedItems& equipped,
                             const int64_t now) {
  int64_t next = 0;
  const auto consider = [&](const game::item::ItemSlotEquip* const equip) {
    if (equip == nullptr || !equip->base.IsCashItem() ||
        !equip->cash_item_option.IsActive(now)) {
      return;
    }
    const int64_t expire = equip->cash_item_option.expire_date;
    if (next == 0 || expire < next) {
      next = expire;
    }
  };
  for (const game::stat::EquippedItem& worn : equipped.view()) {
    consider(worn.equip);
  }
  for (const game::stat::NonBpEquippedItem& worn : equipped.non_bp()) {
    consider(worn.worn.equip);
  }
  return next;
}

}  // namespace

bool UserStat::ValidateSnapshot::SamePassiveInputs(
    const ValidateSnapshot& other) const {
  return !has_event_name_tag && !other.has_event_name_tag && job == other.job &&
         level == other.level && zero_beta == other.zero_beta &&
         zero_link_cash_part == other.zero_link_cash_part &&
         active_pet_items == other.active_pet_items &&
         active_nick_item == other.active_nick_item &&
         farm_potential_time == other.farm_potential_time &&
         skill_record_count == other.skill_record_count &&
         account_skill_count == other.account_skill_count &&
         equip_count == other.equip_count &&
         potential_count == other.potential_count &&
         potentials == other.potentials &&
         skill_values_hash == other.skill_values_hash &&
         guild_skills_hash == other.guild_skills_hash &&
         combat_orders == other.combat_orders &&
         indie_all_skill == other.indie_all_skill &&
         reshuffle_reason == other.reshuffle_reason &&
         smash_stack == other.smash_stack && smash_extra == other.smash_extra &&
         surplus_supply == other.surplus_supply &&
         beast_mode == other.beast_mode && ride_vehicle == other.ride_vehicle &&
         ride_vehicle_reason == other.ride_vehicle_reason &&
         dice == other.dice && dice_info == other.dice_info &&
         jaguar_count == other.jaguar_count;
}

UserStat::ValidateSnapshot UserStat::CaptureValidateSnapshot(
    const int64_t now) const {
  using CTS = game::stat::CharacterTemporaryStat;
  const game::character::CharacterData& character = user_.character_data();
  const game::character::CharacterStat& stat = character.character_stat();
  const game::stat::TemporaryStats& temporary = user_.buffs().temporary_stats();
  ValidateSnapshot snap;
  snap.valid = true;
  snap.has_event_name_tag =
      !character.GetQuestExValue(kEventNameTagQuestId).empty();
  snap.job = stat.job;
  snap.level = stat.level;
  snap.str = stat.str;
  snap.dex = stat.dex;
  snap.int_ = stat.int_;
  snap.luk = stat.luk;
  snap.pop = stat.pop;
  snap.max_hp = stat.max_hp;
  snap.max_mp = stat.max_mp;
  snap.craft_exp = stat.craft_exp;
  snap.will_exp = stat.will_exp;
  snap.sense_exp = stat.sense_exp;
  snap.zero_beta =
      game::job::IsZeroJob(stat.job) && character.zero_info().is_beta;
  snap.zero_link_cash_part = character.zero_info().zero_link_cash_part;
  for (size_t index = 0; index < snap.active_pet_items.size(); ++index) {
    const game::item::ItemSlotPet* pet =
        game::inventory::FindActivePet(character, static_cast<int32_t>(index));
    snap.active_pet_items[index] = pet != nullptr ? pet->base.item_id : 0;
  }
  snap.pendant_expired = character.ex().equip_ext_expire < now;
  snap.day_of_week = static_cast<int32_t>(now / kMillisPerDay);
  snap.field_type = user_.field() != nullptr
                        ? user_.field()->field_template().field_type()
                        : 0;
  snap.active_nick_item = game::item::GetActiveNickItem(character);
  snap.farm_potential_time = farm_potential_time_;
  snap.purchased_skill_expiry = user_.donor().purchased_skill_expiry;
  snap.skill_record_count = character.skill_records().size();
  snap.account_skill_count = character.account_skill_records().size();
  snap.equip_count =
      character.inventory(game::inventory::InventoryType::kEquip).size();
  const auto& potentials = character.records().character_potential_skills;
  snap.potential_count = std::min(potentials.size(), snap.potentials.size());
  for (size_t i = 0; i < snap.potential_count; ++i) {
    snap.potentials[i] = {.pos = potentials[i].pos,
                          .skill_id = potentials[i].skill_id,
                          .skill_level = potentials[i].skill_level};
  }
  snap.skill_values_hash = HashSkillValues(user_.skills().skill_values());
  snap.guild_skills_hash =
      HashApplySkills(user_.guild().guild_membership().skill_view());
  snap.combat_orders = temporary.GetValue(CTS::kCombatOrders);
  snap.indie_all_skill = temporary.GetValue(CTS::kIndieAllSkill);
  snap.reshuffle_reason = temporary.GetReason(CTS::kReshuffleSwitch);
  snap.smash_stack = temporary.GetValue(CTS::kSmashStack);
  snap.smash_extra = temporary.GetExtra(CTS::kSmashStack, 0);
  snap.surplus_supply = temporary.GetValue(CTS::kSurplusSupply);
  snap.beast_mode = temporary.GetValue(CTS::kBeastMode);
  snap.ride_vehicle = temporary.GetValue(CTS::kRideVehicle);
  snap.ride_vehicle_reason = temporary.GetReason(CTS::kRideVehicle);
  snap.dice = temporary.GetValue(CTS::kDice);
  if (snap.dice > 1) {
    snap.dice_info = temporary.dice_info();
  }
  snap.jaguar_count = temporary.GetValue(CTS::kJaguarCount);
  snap.dispel_item_option = temporary.GetValue(CTS::kDispelItemOption);
  snap.dispel_item_option_by_field =
      temporary.GetValue(CTS::kDispelItemOptionByField);
  snap.cts_str = temporary.GetValue(CTS::kSTR);
  snap.cts_dex = temporary.GetValue(CTS::kDEX);
  snap.cts_int = temporary.GetValue(CTS::kINT);
  snap.cts_luk = temporary.GetValue(CTS::kLUK);
  snap.basic_stat_up = temporary.GetValue(CTS::kBasicStatUp);
  snap.indie_all_stat = temporary.GetValue(CTS::kIndieAllStat);
  snap.indie_str = temporary.GetValue(CTS::kIndieSTR);
  snap.indie_dex = temporary.GetValue(CTS::kIndieDEX);
  snap.indie_int = temporary.GetValue(CTS::kIndieINT);
  snap.indie_luk = temporary.GetValue(CTS::kIndieLUK);
  snap.craft = temporary.GetValue(CTS::kCraft);
  snap.dex_r = temporary.GetValue(CTS::kDEXR);
  snap.spirit_link = temporary.GetValue(CTS::kSpiritLink);
  snap.spirit_link_reason = temporary.GetReason(CTS::kSpiritLink);
  snap.pvp_damage = temporary.GetValue(CTS::kPVPDamage);
  snap.pvp_damage_skill = temporary.GetValue(CTS::kPVPDamageSkill);
  snap.indie_stat_r = temporary.GetValue(CTS::kIndieStatR);
  snap.emhp = temporary.GetValue(CTS::kEMHP);
  snap.inc_max_hp = temporary.GetValue(CTS::kIncMaxHP);
  snap.indie_mhp = temporary.GetValue(CTS::kIndieMHP);
  snap.max_hp_buff = temporary.GetValue(CTS::kMaxHP);
  snap.conversion = temporary.GetValue(CTS::kConversion);
  snap.beast_form_mhp = temporary.GetValue(CTS::kBeastFormMaxHP);
  snap.inc_max_hpr = temporary.GetValue(CTS::kIncMaxHPR);
  snap.indie_mhpr = temporary.GetValue(CTS::kIndieMHPR);
  snap.mhp_cut_r = temporary.GetValue(CTS::kMHPCutR);
  snap.emmp = temporary.GetValue(CTS::kEMMP);
  snap.inc_max_mp = temporary.GetValue(CTS::kIncMaxMP);
  snap.indie_mmp = temporary.GetValue(CTS::kIndieMMP);
  snap.inc_max_mpr = temporary.GetValue(CTS::kIncMaxMPR);
  snap.indie_mmpr = temporary.GetValue(CTS::kIndieMMPR);
  snap.howling_mmp = temporary.GetValue(CTS::kHowlingMaxMP);
  snap.max_mp_buff = temporary.GetValue(CTS::kMaxMP);
  snap.mmp_cut_r = temporary.GetValue(CTS::kMMPCutR);
  snap.indie_mdf = temporary.GetValue(CTS::kIndieMDF);
  snap.limit_mp = temporary.GetValue(CTS::kLimitMP);
  snap.acc = temporary.GetValue(CTS::kACC);
  snap.indie_acc = temporary.GetValue(CTS::kIndieACC);
  snap.eva = temporary.GetValue(CTS::kEVA);
  snap.indie_eva = temporary.GetValue(CTS::kIndieEVA);
  snap.bless = temporary.GetValue(CTS::kBless);
  snap.adv_bless = temporary.GetValue(CTS::kAdvancedBless);
  snap.useful_adv_bless = temporary.GetValue(CTS::kUsefulAdvancedBless);
  snap.viper_energy_charge = temporary.viper_energy_charge();
  return snap;
}

void UserStat::UpdateTotalChuc() {
  const game::character::CharacterData& character = user_.character_data();
  total_chuc_ = game::stat::GetTotalChuc(
      character, game::stat::kUserLocalLastChucPosition);
  star_force_total_chuc_ =
      game::stat::GetTotalChuc(character, kStarForceChucLastPosition);
}

void UserStat::SetForcedStat(const game::stat::ForcedStat& stat) {
  forced_stat_ = stat;
  RecalcStats(game::stat::StatLayer::kBasic);
  user_.socket().SendPacket(
      net::packets::wvs_context::ForcedStatSet(forced_stat_));
}

void UserStat::ResetForcedStat() {
  if (!forced_stat_.IsForced()) {
    return;
  }
  forced_stat_ = {};
  RecalcStats(game::stat::StatLayer::kBasic);
  user_.socket().SendPacket(net::packets::wvs_context::ForcedStatReset());
}

// The end of CWvsContext::OnTemporaryStatSet 0x16F0B50 and Reset 0x16D3660
void UserStat::ValidateStat() {
  if (!user_.has_character_data()) {
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const ValidateSnapshot current = CaptureValidateSnapshot(now);
  if (validate_snapshot_.valid && !basic_stat_lagging_ &&
      !passive_stat_lagging_ && !current.has_event_name_tag &&
      current == validate_snapshot_ &&
      (current.purchased_skill_expiry == 0 ||
       now < current.purchased_skill_expiry) &&
      (next_cash_option_expiry_ == 0 || now < next_cash_option_expiry_)) {
    user_.skills().mutable_skill_events().Rebuild(
        user_.character_data(), user_.buffs().mutable_temporary_stats(),
        user_.skills().mutable_skill_values());
    if (const uint64_t clamped = ClampHpMpToMax(); clamped != 0) {
      SendStatChanged(clamped);
    }
    return;
  }
  const game::stat::StatLayer layer =
      validate_snapshot_.valid && !passive_stat_lagging_ &&
              current.SamePassiveInputs(validate_snapshot_)
          ? game::stat::StatLayer::kBasic
          : game::stat::StatLayer::kPassiveSkill;
  RecalcStats(layer);
  if (const uint64_t clamped = ClampHpMpToMax(); clamped != 0) {
    SendStatChanged(clamped);
  }
}

void UserStat::RecalcStats(const game::stat::StatLayer from) {
  if (!user_.has_character_data()) {
    return;
  }
  const game::character::CharacterData& character = user_.character_data();
  const int64_t now = util::NowUnixMillis();
  if (from == game::stat::StatLayer::kPassiveSkill) {
    // UpdatePassiveSkillData 0x152C360 reads the last ValidateStat's gear
    game::skill::BuildSkillLevelBonus(
        character, real_equip_skill_bonus_, equipped_set_items_,
        user_.buffs().mutable_temporary_stats(), skill_level_bonus_scratch());
    std::swap(user_.mutable_character_data().mutable_skill_level_bonus(),
              skill_level_bonus_scratch());
    game::stat::PassiveSkillContext context{
        .guild_skills = user_.guild().mutable_guild_membership().skill_view(),
        .farm_potential_time = farm_potential_time_,
        .skill_values = &user_.skills().mutable_skill_values(),
        .ps_enchant_skill = real_equip_ps_enchant_skill_,
        .now = now};
    passive_skill_data_.Update(
        character, user_.buffs().mutable_temporary_stats(), context);
    if (game::job::IsZeroJob(character.character_stat().job)) {
      if (zero_sub_passive_skill_data_ == nullptr) {
        zero_sub_passive_skill_data_ =
            std::make_unique<game::stat::PassiveSkillData>();
      }
      context.zero_sub = true;
      zero_sub_passive_skill_data_->Update(
          character, user_.buffs().mutable_temporary_stats(), context);
    } else {
      zero_sub_passive_skill_data_.reset();
    }
  }
  // ValidateStat 0x16A2CF0: the Additional block, the real equip, the sets
  additional_item_effect_ =
      game::stat::ValidateAdditionalItemEffect(character, now);
  const game::stat::ItemOptionContext options = MakeItemOptionContext(now);
  const game::stat::EquippedItems equipped =
      game::stat::GetRealEquip(game::stat::RealEquipInput{
          .character = character,
          .temporary = &user_.buffs().mutable_temporary_stats(),
          .psd = &passive_skill_data_,
          .additional = &additional_item_effect_,
          .options = options});
  const game::stat::EquippedSetItems next_sets =
      game::stat::CheckEquippedSetItem(character, equipped);
  const auto skill_bonus = game::skill::GetRealEquipSkillBonus(equipped);
  const game::stat::ApplySkill next_ps_enchant =
      game::stat::GetPsEnchantApplySkill(equipped);
  const bool gear_passive_inputs_changed =
      !SameEquippedSetItems(equipped_set_items_, next_sets) ||
      !SameRealEquipSkillBonus(real_equip_skill_bonus_, skill_bonus) ||
      !SameApplySkill(real_equip_ps_enchant_skill_, next_ps_enchant);
  equipped_set_items_ = next_sets;
  if (!std::ranges::equal(real_equip_skill_bonus_.fix_level_abilities_view(),
                          skill_bonus.fix_level_abilities_view())) {
    game::skill::ValidateEquipmentSkill(
        skill_bonus,
        user_.mutable_character_data().mutable_skill_level_bonus());
  }
  real_equip_skill_bonus_ = skill_bonus;
  real_equip_ps_enchant_skill_ = next_ps_enchant;
  next_cash_option_expiry_ = NextCashOptionExpiry(equipped, now);
  user_.item_upgrade().mutable_worn_soul_weapon() =
      game::item::FindWornSoulWeapon(equipped);
  mutable_defense_options() =
      game::combat::MakeDefenseOptions(equipped, options.field_type);
  const int32_t old_max_hp = basic_stat_.mhp;
  const int32_t prev_eva = secondary_stat_.eva();
  const int32_t prev_eva_r = secondary_stat_.item_eva_r();
  const int32_t prev_acc = secondary_stat_.acc();
  const int32_t prev_acc_r = secondary_stat_.item_acc_r();
  if (from <= game::stat::StatLayer::kBasic) {
    basic_stat_pendant_expired_ = equipped.pendant_expired;
    // ValidateStat 0x16A2CF0 hands BasicStat the SecondaryStat of the last pass
    basic_stat_.SetFrom(character, equipped, equipped_set_items_, forced_stat_,
                        user_.buffs().mutable_temporary_stats(),
                        passive_skill_data_, secondary_stat_, options);
    if (basic_stat_.mhp != old_max_hp) {
      user_.party().SendPartyHP();
    }
  }
  secondary_stat_.SetFrom(character, basic_stat_, equipped, equipped_set_items_,
                          forced_stat_, options);
  basic_stat_lagging_ = (passive_skill_data_.eva2hp != 0 &&
                         (secondary_stat_.eva() != prev_eva ||
                          secondary_stat_.item_eva_r() != prev_eva_r)) ||
                        (passive_skill_data_.acc2mp != 0 &&
                         (secondary_stat_.acc() != prev_acc ||
                          secondary_stat_.item_acc_r() != prev_acc_r));
  passive_stat_lagging_ = (from != game::stat::StatLayer::kPassiveSkill) ||
                          gear_passive_inputs_changed;
  UpdateTotalChuc();
  user_.skills().mutable_skill_events().Rebuild(
      character, user_.buffs().mutable_temporary_stats(),
      user_.skills().mutable_skill_values());
  SyncSetItemSkills();
  SyncDecentAndPurchasedSkills();
  SyncSoulSkill();
  user_.item_upgrade().SyncSoulWeapon();
  validate_snapshot_ = CaptureValidateSnapshot(util::NowUnixMillis());
  if (basic_stat_.mhp != old_max_hp && user_.field() != nullptr &&
      !user_.entering_field()) {
    game::skill::SkillEventData changed;
    changed.max_hp_changed = {.old_max_hp = old_max_hp,
                              .new_max_hp = basic_stat_.mhp};
    game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kMaxHpChanged,
                                changed);
  }
}

void UserStat::UpdateEquipExt(const int64_t now) {
  if (basic_stat_pendant_expired_ ==
      (user_.character_data().ex().equip_ext_expire < now)) {
    return;
  }
  RecalcStats(game::stat::StatLayer::kBasic);
  if (const uint64_t clamped = ClampHpMpToMax(); clamped != 0) {
    SendStatChanged(clamped);
  }
}

void UserStat::OnRequestSetHpBaseDamage() const {
  if (user_.field() == nullptr) {
    return;
  }
  game::skill::SkillEventData requested;
  requested.max_hp_changed = {.old_max_hp = basic_stat_.mhp,
                              .new_max_hp = basic_stat_.mhp};
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kMaxHpChanged,
                              requested);
}

void UserStat::SyncSetItemSkills() {
  if (syncing_set_item_skills_ || !user_.has_character_data()) {
    return;
  }
  using game::character::SkillRecord;
  std::array<SkillRecord, kMaxSetItemSkills> desired{};
  size_t desired_count = 0;
  game::stat::ForEachActiveSetEffect(
      equipped_set_items_, [&](const game::stat::EquippedSetItem& set,
                               const wz::SetItemEffect& effect) {
        for (const wz::SetItemActiveSkill& skill : effect.active_skills) {
          const std::span<SkillRecord> wanted =
              std::span(desired).first(desired_count);
          if (const auto found =
                  std::ranges::find(wanted, skill.id, &SkillRecord::skill_id);
              found != wanted.end()) {
            found->level = std::max(found->level, skill.level);
            continue;
          }
          if (desired_count == desired.size()) {
            util::LogError("[User] {} set {} skill {} dropped: too many",
                           user_.character_id(), set.info->set_item_id,
                           skill.id);
            continue;
          }
          desired[desired_count++] = SkillRecord{.skill_id = skill.id,
                                                 .level = skill.level,
                                                 .master_level = 0,
                                                 .date_expire = 0};
        }
      });
  const std::span<const SkillRecord> wanted =
      std::span(desired).first(desired_count);
  const std::span<const int32_t> set_skill_ids =
      wz::ItemInfo::Get().set_item_active_skill_ids();
  std::array<SkillRecord, kMaxSetItemSkillChanges> changes{};
  size_t change_count = 0;
  const auto add_change = [&](const SkillRecord& change) {
    if (change_count == changes.size()) {
      util::LogError("[User] {} set skill {} change dropped: too many",
                     user_.character_id(), change.skill_id);
      return;
    }
    changes[change_count++] = change;
  };
  const std::span<const SkillRecord> records =
      user_.character_data().skill_records();
  for (const SkillRecord& record : records) {
    if (std::ranges::binary_search(set_skill_ids, record.skill_id) &&
        !std::ranges::contains(wanted, record.skill_id,
                               &SkillRecord::skill_id)) {
      add_change(SkillRecord{.skill_id = record.skill_id,
                             .level = kRemovedSkillRecordLevel,
                             .master_level = 0,
                             .date_expire = 0});
    }
  }
  for (const SkillRecord& skill : wanted) {
    const auto found = std::ranges::lower_bound(records, skill.skill_id, {},
                                                &SkillRecord::skill_id);
    if (found == records.end() || found->skill_id != skill.skill_id ||
        found->level != skill.level || found->master_level != 0 ||
        found->date_expire != 0) {
      add_change(skill);
    }
  }
  if (change_count == 0) {
    return;
  }
  const std::span<const SkillRecord> applied =
      std::span(changes).first(change_count);
  for (const SkillRecord& change : applied) {
    if (change.level == kRemovedSkillRecordLevel) {
      user_.mutable_character_data().RemoveSkillRecord(change.skill_id);
    } else {
      user_.mutable_character_data().SetSkillRecord(change);
    }
  }
  user_.MarkDirty();
  if (user_.field() != nullptr && user_.has_socket()) {
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), applied, false, kShowSetItemSkillChatLog));
  }
  // OnChangeSkillRecordResult 0x16FF570 rebuilds the passives once more
  const util::ScopedFlag syncing(syncing_set_item_skills_);
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
}

void UserStat::SyncDecentAndPurchasedSkills() {
  if (syncing_decent_skills_ || !user_.has_character_data()) {
    return;
  }
  using game::character::SkillRecord;
  using game::donor::PurchasedSkill;
  using game::skill::DecentSkill;
  const int32_t job = user_.character_data().character_stat().job;
  std::array<SkillRecord, game::skill::kDecentSkillCount + 3> desired{};
  size_t desired_count = 0;
  for (size_t index = 0; index < game::skill::kDecentSkillCount; ++index) {
    const auto decent = static_cast<DecentSkill>(index);
    const int32_t level = EquippedDecentLevel(decent);
    const int32_t skill_id = game::skill::GetDecentSkillOfJob(job, decent);
    if (level > 0 && skill_id != 0) {
      desired[desired_count++] = SkillRecord{.skill_id = skill_id,
                                             .level = level,
                                             .master_level = 0,
                                             .date_expire = 0};
    }
  }
  auto& skill_expiry = user_.donor().purchased_skill_expiry;
  skill_expiry = 0;
  for (const auto offer : {PurchasedSkill::kBless, PurchasedSkill::kTeleport,
                           PurchasedSkill::kHyperBody}) {
    if (!game::donor::OwnsPurchasedSkill(user_, offer)) {
      continue;
    }
    const int32_t skill_id = game::donor::PurchasedSkillId(offer);
    const auto* record = user_.character_data().GetSkillRecord(skill_id);
    if (record != nullptr && record->level > 1 && record->date_expire != 0 &&
        record->date_expire > util::NowUnixMillis()) {
      if (skill_expiry == 0 || skill_expiry > record->date_expire) {
        skill_expiry = record->date_expire;
      }
    } else if (record == nullptr || record->level <= 0 ||
               record->date_expire != 0) {
      desired[desired_count++] = SkillRecord{
          .skill_id = skill_id,
          .level = 1,
          .master_level = record != nullptr && record->date_expire == 0
                              ? record->master_level
                              : 0};
    }
  }
  const std::span<const SkillRecord> wanted =
      std::span(desired).first(desired_count);
  std::array<SkillRecord, kMaxDecentSkillChanges> changes{};
  size_t change_count = 0;
  const auto add_change = [&](const SkillRecord& change) {
    if (change_count == changes.size()) {
      util::LogError("[User] {} skill {} grant update dropped: too many",
                     user_.character_id(), change.skill_id);
      return;
    }
    changes[change_count++] = change;
  };
  const auto independent_decent = [&](const SkillRecord& record) {
    if (record.level <= 1 && record.master_level == 0 &&
        record.date_expire == 0) {
      return false;
    }
    const auto decent = game::skill::GetDecentSkill(record.skill_id);
    return (decent == DecentSkill::kHyperBody &&
            game::donor::OwnsPurchasedSkill(user_,
                                            PurchasedSkill::kHyperBody)) ||
           (decent == DecentSkill::kAdvancedBlessing &&
            game::donor::OwnsPurchasedSkill(user_, PurchasedSkill::kBless));
  };
  for (const SkillRecord& record : user_.character_data().skill_records()) {
    if (game::skill::GetDecentSkill(record.skill_id) &&
        !independent_decent(record) &&
        !std::ranges::contains(wanted, record.skill_id,
                               &SkillRecord::skill_id)) {
      add_change(SkillRecord{.skill_id = record.skill_id,
                             .level = kRemovedSkillRecordLevel,
                             .master_level = 0,
                             .date_expire = 0});
    }
  }
  for (const SkillRecord& skill : wanted) {
    const SkillRecord* record =
        user_.character_data().GetSkillRecord(skill.skill_id);
    if (record != nullptr && independent_decent(*record) &&
        (record->date_expire == 0 ||
         record->date_expire > util::NowUnixMillis())) {
      continue;
    }
    if (record == nullptr || record->level != skill.level ||
        record->master_level != skill.master_level ||
        record->date_expire != 0) {
      add_change(skill);
    }
  }
  if (change_count == 0) {
    return;
  }
  const std::span<const SkillRecord> applied =
      std::span(changes).first(change_count);
  for (const SkillRecord& change : applied) {
    if (change.level == kRemovedSkillRecordLevel) {
      user_.mutable_character_data().RemoveSkillRecord(change.skill_id);
    } else {
      user_.mutable_character_data().SetSkillRecord(change);
    }
  }
  user_.MarkDirty();
  util::LogDebug("[User] {} equipped and purchased skills: {} record changes",
                 user_.character_id(), change_count);
  if (user_.field() != nullptr && user_.has_socket() &&
      user_.field()->user_pool().Find(user_.character_id()) == &user_) {
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), applied, false, kShowSetItemSkillChatLog));
  }
  const util::ScopedFlag syncing(syncing_decent_skills_);
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
}

game::stat::ItemOptionContext UserStat::MakeItemOptionContext(
    const int64_t now) const {
  using game::stat::CharacterTemporaryStat;
  return game::stat::ItemOptionContext{
      .now = now,
      .field_type = user_.field() != nullptr
                        ? user_.field()->field_template().field_type()
                        : 0,
      .dispel_item_option = user_.buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kDispelItemOption),
      .dispel_item_option_by_field = user_.buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kDispelItemOptionByField),
      .ride_vehicle_id = user_.buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kRideVehicle),
  };
}

namespace {

// The Soul Weapon records SyncSoulSkill changes at once, removals included
constexpr size_t kMaxSoulSkillChanges = 8;

// The soul skill's record level, the collection's +1 comes on top of it
constexpr int32_t kSoulSkillRecordLevel = 1;

}  // namespace

void UserStat::SyncSoulSkill() {
  if (syncing_soul_skill_ || !user_.has_character_data()) {
    return;
  }
  using game::character::SkillRecord;
  const int32_t wanted =
      user_.item_upgrade().mutable_worn_soul_weapon().skill_id;
  const std::span<const int32_t> soul_skill_ids =
      wz::ItemOptionInfo::Get().soul_skill_ids();
  std::array<SkillRecord, kMaxSoulSkillChanges> changes{};
  size_t change_count = 0;
  const auto add_change = [&](const SkillRecord& change) {
    if (change_count == changes.size()) {
      util::LogError("[Soul] {} soul skill {} change dropped: too many",
                     user_.character_id(), change.skill_id);
      return;
    }
    changes[change_count++] = change;
  };
  for (const SkillRecord& record : user_.character_data().skill_records()) {
    if (record.skill_id != wanted &&
        std::ranges::binary_search(soul_skill_ids, record.skill_id)) {
      add_change(SkillRecord{.skill_id = record.skill_id,
                             .level = kRemovedSkillRecordLevel,
                             .master_level = 0,
                             .date_expire = 0});
    }
  }
  if (wanted != 0) {
    const SkillRecord* record = user_.character_data().GetSkillRecord(wanted);
    if (record == nullptr || record->level != kSoulSkillRecordLevel) {
      add_change(SkillRecord{.skill_id = wanted,
                             .level = kSoulSkillRecordLevel,
                             .master_level = 0,
                             .date_expire = 0});
    }
  }
  if (change_count == 0) {
    return;
  }
  const std::span<const SkillRecord> applied =
      std::span(changes).first(change_count);
  for (const SkillRecord& change : applied) {
    if (change.level == kRemovedSkillRecordLevel) {
      user_.mutable_character_data().RemoveSkillRecord(change.skill_id);
    } else {
      user_.mutable_character_data().SetSkillRecord(change);
    }
  }
  user_.MarkDirty();
  util::LogDebug("[Soul] {} soul skill now {} ({} record changes)",
                 user_.character_id(), wanted, change_count);
  if (user_.field() != nullptr && user_.has_socket() &&
      user_.field()->user_pool().Find(user_.character_id()) == &user_) {
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), applied, false, kShowSetItemSkillChatLog));
  }
  const util::ScopedFlag syncing(syncing_soul_skill_);
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
}

}  // namespace lonems::user

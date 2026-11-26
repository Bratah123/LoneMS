#ifndef LONEMS_USER_STAT_USER_STAT_H_
#define LONEMS_USER_STAT_USER_STAT_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>

#include "game/alba/alba.h"
#include "game/constants/companion/pet_constants.h"
#include "game/skill/item_skill/item_skill.h"
#include "game/skill/skill_level.h"
#include "game/stat/secondary_stat.h"
#include "user/user.h"

namespace lonems::game::character {
struct SkillLevelBonus;
struct ZeroInfo;
}  // namespace lonems::game::character

namespace lonems::game::combat {
struct DefenseOptions;
}  // namespace lonems::game::combat

namespace lonems::game::item {
class ExpCouponCache;
}  // namespace lonems::game::item

namespace lonems::net::packets::message {
struct IncExpMessage;
}  // namespace lonems::net::packets::message

namespace lonems::user {

// CUserLocal::UpdatePassiveSkillData 0x152C360, the last CP 530 sent
struct PassiveSkillInfoUpdate {
  uint32_t update_time = 0;
  bool character_potential_psd_lock_free = false;
  bool temporary_stat_psd_lock_free = false;
};

enum class DeathHpSend : uint8_t {
  kAfterDeathCounted,
  kClientAlreadyKnows,
};

enum class HpRecoveryKind : uint8_t {
  kRecovery,
  kHealSkill,
};

class UserStat {
 public:
  explicit UserStat(User& user);
  UserStat(const UserStat&) = delete;
  UserStat& operator=(const UserStat&) = delete;
  UserStat(UserStat&&) = delete;
  UserStat& operator=(UserStat&&) = delete;
  ~UserStat();
  [[nodiscard]] const game::stat::SecondaryStat& secondary_stat() const {
    return secondary_stat_;
  }
  [[nodiscard]] const game::stat::BasicStat& basic_stat() const {
    return basic_stat_;
  }
  [[nodiscard]] const game::stat::ForcedStat& forced_stat() const {
    return forced_stat_;
  }
  [[nodiscard]] const game::stat::PassiveSkillData& passive_skill_data() const {
    return passive_skill_data_;
  }
  // CharacterData +3367 .. +3523 of the client, rebuilt with the stats
  [[nodiscard]] const game::stat::AdditionalItemEffect& additional_item_effect()
      const {
    return additional_item_effect_;
  }
  // CharacterData +2010 of the client, rebuilt with the stats
  [[nodiscard]] const game::stat::EquippedSetItems& equipped_set_items() const {
    return equipped_set_items_;
  }
  [[nodiscard]] int32_t EquippedDecentLevel(
      const game::skill::DecentSkill skill) const {
    return real_equip_skill_bonus_.decent_levels.at(std::to_underlying(skill));
  }
  [[nodiscard]] int32_t total_chuc() const { return total_chuc_; }
  [[nodiscard]] int32_t star_force_total_chuc() const {
    return star_force_total_chuc_;
  }
  // Rebuilds the derived stats from this layer down after an input changed
  void RecalcStats(
      game::stat::StatLayer from = game::stat::StatLayer::kPassiveSkill);
  void UpdateEquipExt(int64_t now);
  [[nodiscard]] const std::optional<PassiveSkillInfoUpdate>&
  passive_skill_info_update() const {
    return passive_skill_info_update_;
  }
  void set_passive_skill_info_update(const PassiveSkillInfoUpdate& update) {
    passive_skill_info_update_ = update;
  }
  // LP 47 with the stats a field forces, which BasicStat then uses
  void SetForcedStat(const game::stat::ForcedStat& stat);
  // LP 48 when any stat is forced, run on every field leave
  void ResetForcedStat();

  // The one StatChanged path every CharacterStat mutator ends in
  void SendStatChanged(uint64_t flags);
  // Sets the level, clears EXP and shows a level up. False out of range
  [[nodiscard]] bool SetLevel(uint8_t level);
  // Levels up while the EXP reaches get_next_level_exp. EXP never goes below 0
  [[nodiscard]] bool IncExp(int64_t delta, bool show_message);
  // The same, with the message's EXP line set from delta minus its bonuses
  [[nodiscard]] bool IncExp(
      int64_t delta, const net::packets::message::IncExpMessage& message);
  // A mob kill's share, its party bonus and this user's buff and item bonuses
  [[nodiscard]] bool GainMobExp(int64_t share, int64_t party_bonus,
                                bool is_last_hit);
  // Each trait stops at 0 and at the level table's end. One LP 44, then LP 58
  [[nodiscard]] bool IncNonCombatStatExp(
      const game::character::NonCombatStatExp& delta, bool show_message);
  [[nodiscard]] bool IncPop(int32_t delta, bool show_message);
  void IncHp(int32_t delta, HpRecoveryKind kind = HpRecoveryKind::kRecovery);
  void IncMp(int32_t delta);
  [[nodiscard]] bool IncMaxHp(int32_t delta);
  [[nodiscard]] bool IncMaxMp(int32_t delta);
  // The base nMMP of a job whose MP is a server resource, one LP 44
  void SetBaseMaxMp(int32_t max_mp);
  // HP and MP the client already applied itself, clamped, with no LP 44
  void ApplyClientHpMp(int32_t hp, int32_t mp);
  // Replaces ZeroInfo. Nonzero fields send LP 192 with those zero_info flags
  void SetZeroInfo(const game::character::ZeroInfo& zero_info,
                   uint16_t send_fields);
  void SetAlba(const game::alba::AlbaState& alba);
  // False when WP would leave [0, int32 max]. LP 193 on a change
  [[nodiscard]] bool IncWp(int32_t delta);
  [[nodiscard]] bool IncAp(int32_t delta);
  // SP of the current job level (ExtendSP book) or the single SP
  [[nodiscard]] bool IncSp(int32_t delta, bool show_message);
  // flag is one of cs::kStr, kDex, kInt and kLuk
  [[nodiscard]] bool IncBasicStat(uint64_t flag, int32_t delta);
  // Moves the other basic stats above 4 into flag. False when none moves
  [[nodiscard]] bool ResetAp(uint64_t flag);
  [[nodiscard]] bool SetJob(int16_t job);
  // One level gained: AP, SP, max HP and MP from GetLevelUpGain
  [[nodiscard]] uint64_t OnLevelUp();
  // CUIStat::Draw covers a low level beginner's AP, so the server spends it
  [[nodiscard]] uint64_t AutoAssignBeginnerAp() const;
  // Lowers HP and MP to the computed max and returns the flags it changed
  [[nodiscard]] uint64_t ClampHpMpToMax();
  // Rebuilds from the passive layer when the link level up tier changed
  void RecalcStatsForLevelChange(uint8_t old_level);

  // CP 222 / 223 / 225. The first two always answer to unlock the client
  void OnAbilityUpRequest(uint64_t flag);
  void OnAbilityMassUpRequest(
      std::span<const std::pair<uint64_t, int32_t>> ups);
  void OnStatChangeRequest(int32_t hp, int32_t mp, uint8_t option,
                           std::chrono::steady_clock::time_point now);
  // CP 385 from CStage::OnSetField 0xCF7E87, which expects no answer itself
  void OnRequestSetHpBaseDamage() const;
  // Null target: not in this field. Answers with LP 57
  void OnGivePopularityRequest(User* target, bool raise,
                               std::chrono::steady_clock::time_point now);
  [[nodiscard]] game::stat::ItemOptionContext MakeItemOptionContext(
      int64_t now) const;
  [[nodiscard]] bool IncExp(
      int64_t delta, const net::packets::message::IncExpMessage* message);
  // Rebuilds every stat layer after a buff change and lowers HP / MP above it
  void ValidateStat();
  // IncHp and the HP regen effect to the user and the field
  void HealOverTime(int64_t heal);
  [[nodiscard]] bool IsVampDeath(
      std::chrono::steady_clock::time_point now) const;
  // kStatChanged after an LP 44 with a nonzero mask
  void RunStatChangedEvents(uint64_t flags);
  // The plain resets of User::OnEnterField, for the new CUserLocal
  void OnEnterField();

  [[nodiscard]] game::stat::AdditionalItemEffect&
  mutable_additional_item_effect() {
    return additional_item_effect_;
  }
  [[nodiscard]] game::stat::BasicStat& mutable_basic_stat() {
    return basic_stat_;
  }
  [[nodiscard]] game::combat::DefenseOptions& mutable_defense_options();
  [[nodiscard]] game::stat::EquippedSetItems& mutable_equipped_set_items() {
    return equipped_set_items_;
  }
  [[nodiscard]] game::item::ExpCouponCache& mutable_exp_coupon();
  [[nodiscard]] game::stat::ForcedStat& mutable_forced_stat() {
    return forced_stat_;
  }
  [[nodiscard]] game::stat::PassiveSkillData& mutable_passive_skill_data() {
    return passive_skill_data_;
  }
  [[nodiscard]] game::stat::SecondaryStat& mutable_secondary_stat() {
    return secondary_stat_;
  }
  [[nodiscard]] const std::unique_ptr<game::stat::PassiveSkillData>&
  zero_sub_passive_skill_data() const {
    return zero_sub_passive_skill_data_;
  }

 private:
  struct PotentialEntry {
    uint8_t pos = 0;
    int32_t skill_id = 0;
    uint8_t skill_level = 0;

    friend bool operator==(const PotentialEntry&,
                           const PotentialEntry&) = default;
  };
  struct ValidateSnapshot {
    bool valid = false;
    bool has_event_name_tag = false;
    int32_t job = 0;
    int32_t level = 0;
    int32_t str = 0;
    int32_t dex = 0;
    int32_t int_ = 0;
    int32_t luk = 0;
    int32_t pop = 0;
    int32_t max_hp = 0;
    int32_t max_mp = 0;
    int32_t craft_exp = 0;
    int32_t will_exp = 0;
    int32_t sense_exp = 0;
    bool zero_beta = false;
    uint32_t zero_link_cash_part = 0;
    std::array<int32_t, game::constants::kPetSlotCount> active_pet_items{};
    bool pendant_expired = true;
    int32_t day_of_week = -1;
    int32_t field_type = 0;
    int32_t active_nick_item = 0;
    int64_t farm_potential_time = 0;
    int64_t purchased_skill_expiry = 0;
    size_t skill_record_count = 0;
    size_t account_skill_count = 0;
    size_t equip_count = 0;
    std::array<PotentialEntry, 3> potentials{};
    size_t potential_count = 0;
    uint64_t skill_values_hash = 0;
    uint64_t guild_skills_hash = 0;
    int32_t combat_orders = 0;
    int32_t indie_all_skill = 0;
    int32_t reshuffle_reason = 0;
    int32_t smash_stack = 0;
    int32_t smash_extra = 0;
    int32_t surplus_supply = 0;
    int32_t beast_mode = 0;
    int32_t ride_vehicle = 0;
    int32_t ride_vehicle_reason = 0;
    int32_t dice = 0;
    game::stat::DiceInfo dice_info{};
    int32_t jaguar_count = 0;
    int32_t dispel_item_option = 0;
    int32_t dispel_item_option_by_field = 0;
    int32_t cts_str = 0;
    int32_t cts_dex = 0;
    int32_t cts_int = 0;
    int32_t cts_luk = 0;
    int32_t basic_stat_up = 0;
    int32_t indie_all_stat = 0;
    int32_t indie_str = 0;
    int32_t indie_dex = 0;
    int32_t indie_int = 0;
    int32_t indie_luk = 0;
    int32_t craft = 0;
    int32_t dex_r = 0;
    int32_t spirit_link = 0;
    int32_t spirit_link_reason = 0;
    int32_t pvp_damage = 0;
    int32_t pvp_damage_skill = 0;
    int32_t indie_stat_r = 0;
    int32_t emhp = 0;
    int32_t inc_max_hp = 0;
    int32_t indie_mhp = 0;
    int32_t max_hp_buff = 0;
    int32_t conversion = 0;
    int32_t beast_form_mhp = 0;
    int32_t inc_max_hpr = 0;
    int32_t indie_mhpr = 0;
    int32_t mhp_cut_r = 0;
    int32_t emmp = 0;
    int32_t inc_max_mp = 0;
    int32_t indie_mmp = 0;
    int32_t inc_max_mpr = 0;
    int32_t indie_mmpr = 0;
    int32_t howling_mmp = 0;
    int32_t max_mp_buff = 0;
    int32_t mmp_cut_r = 0;
    int32_t indie_mdf = 0;
    int32_t limit_mp = 0;
    int32_t acc = 0;
    int32_t indie_acc = 0;
    int32_t eva = 0;
    int32_t indie_eva = 0;
    int32_t bless = 0;
    int32_t adv_bless = 0;
    int32_t useful_adv_bless = 0;
    int32_t viper_energy_charge = 0;

    [[nodiscard]] bool SamePassiveInputs(const ValidateSnapshot& other) const;
    friend bool operator==(const ValidateSnapshot&,
                           const ValidateSnapshot&) = default;
  };

  User& user_;
  [[nodiscard]] ValidateSnapshot CaptureValidateSnapshot(int64_t now) const;
  void UpdateTotalChuc();
  // Gives the SP and AP of every job level a job change reaches, LP 58
  [[nodiscard]] uint64_t GrantJobAdvance(int32_t old_job);
  // Grants and takes back the set skill records the worn sets decide, LP 49
  void SyncSetItemSkills();
  void SyncDecentAndPurchasedSkills();
  // Grants the worn soul's skill at level 1 and takes back any other, LP 49
  void SyncSoulSkill();
  // The request rule over GetSkillLevel, logging a mismatch now and then
  void ReportExpGained(int64_t exp);
  [[nodiscard]] bool ChangeHp(int32_t delta);
  [[nodiscard]] int32_t UndeadHpDelta(int32_t heal, HpRecoveryKind kind) const;
  void ShowUndeadHeal(int32_t delta);
  [[nodiscard]] game::character::SkillLevelBonus& skill_level_bonus_scratch();
  game::stat::SecondaryStat secondary_stat_;
  // What the stats derive from the character, whose types this header names
  struct Derived;
  std::unique_ptr<Derived> derived_;
  game::stat::BasicStat basic_stat_;
  bool basic_stat_pendant_expired_ = true;
  bool basic_stat_lagging_ = false;
  bool passive_stat_lagging_ = false;
  int64_t next_cash_option_expiry_ = 0;
  int32_t total_chuc_ = 0;
  int32_t star_force_total_chuc_ = 0;
  ValidateSnapshot validate_snapshot_;
  game::stat::ForcedStat forced_stat_;
  game::stat::PassiveSkillData passive_skill_data_;
  // GetPassiveSkillData 0x1492DD0 bSub: the standby Zero form's, else null
  std::unique_ptr<game::stat::PassiveSkillData> zero_sub_passive_skill_data_;
  game::stat::AdditionalItemEffect additional_item_effect_;
  game::stat::EquippedSetItems equipped_set_items_;
  // The last real equip's skill level inputs, read by the next level rebuild
  game::skill::RealEquipSkillBonus real_equip_skill_bonus_;
  // The last real equip weapon's PS enchant skill, read by the next PSD rebuild
  game::stat::ApplySkill real_equip_ps_enchant_skill_;
  // Set while SyncSetItemSkills reruns the stats
  bool syncing_set_item_skills_ = false;
  bool syncing_decent_skills_ = false;
  bool syncing_soul_skill_ = false;
  // CUserLocal ctor 0x1505A00 call: when SetFarmPassiveSkill read the farm
  int64_t farm_potential_time_ = 0;
  std::chrono::steady_clock::time_point hp_recovery_ready_;
  std::chrono::steady_clock::time_point mp_recovery_ready_;
  std::chrono::steady_clock::time_point last_give_popularity_;
  std::optional<PassiveSkillInfoUpdate> passive_skill_info_update_;
};

}  // namespace lonems::user

namespace lonems::game::alba {

[[nodiscard]] AlbaRewardRoll PreviewAlbaReward(const user::User& user,
                                               const AlbaRewardTable& table);
[[nodiscard]] AlbaClaimResult ClaimAlbaReward(user::User& user,
                                              const AlbaRewardTable& table);

}  // namespace lonems::game::alba

#endif  // LONEMS_USER_STAT_USER_STAT_H_

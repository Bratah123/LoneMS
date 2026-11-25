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

}  // namespace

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
  RecalcStats(game::stat::StatLayer::kPassiveSkill);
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
  equipped_set_items_ = game::stat::CheckEquippedSetItem(character, equipped);
  const auto skill_bonus = game::skill::GetRealEquipSkillBonus(equipped);
  if (!std::ranges::equal(real_equip_skill_bonus_.fix_level_abilities_view(),
                          skill_bonus.fix_level_abilities_view())) {
    game::skill::ValidateEquipmentSkill(
        skill_bonus,
        user_.mutable_character_data().mutable_skill_level_bonus());
  }
  real_equip_skill_bonus_ = skill_bonus;
  real_equip_ps_enchant_skill_ = game::stat::GetPsEnchantApplySkill(equipped);
  user_.item_upgrade().mutable_worn_soul_weapon() =
      game::item::FindWornSoulWeapon(equipped);
  mutable_defense_options() =
      game::combat::MakeDefenseOptions(equipped, options.field_type);
  const int32_t old_max_hp = basic_stat_.mhp;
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
  user_.skills().mutable_skill_events().Rebuild(
      character, user_.buffs().mutable_temporary_stats(),
      user_.skills().mutable_skill_values());
  SyncSetItemSkills();
  SyncDecentAndPurchasedSkills();
  SyncSoulSkill();
  user_.item_upgrade().SyncSoulWeapon();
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

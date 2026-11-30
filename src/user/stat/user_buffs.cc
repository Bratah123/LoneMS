#include "user/stat/user_buffs.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/character_stat.h"
#include "game/constants/boss/boss_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/summoned_pool.h"
#include "game/item/item_use.h"
#include "game/mob/mob_skill.h"
#include "game/skill/party_aura.h"
#include "game/skill/skill.h"
#include "game/skill/vehicle_only_skill.h"
#include "net/client_socket.h"
#include "net/packets/user/temporary_stat_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/script/user_conversation.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/scope_exit.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::user {

namespace {

namespace cs = game::character::cs;

bool IsRidingFieldVehicleSkillGated(const int32_t riding_field_skill) {
  const wz::SkillEntry* skill =
      wz::SkillInfo::Get().GetSkill(riding_field_skill);
  return skill != nullptr &&
         game::skill::IsVehicleRequiredBySkill(skill->vehicle_id());
}

}  // namespace

void UserBuffs::OnDotHealRequest(
    const uint64_t flag, const uint32_t units,
    const std::chrono::steady_clock::time_point now) {
  const game::stat::TemporaryStatEntry* heal = temporary_stats_.Get(
      game::stat::CharacterTemporaryStat::kDotHealHPPerSecond);
  if (flag != cs::kHp || heal == nullptr || units == 0 || user_.dead() ||
      user_.field() == nullptr) {
    util::LogDebug("[User] {} dot heal of {} units dropped: no heal held",
                   user_.character_id(), units);
    return;
  }
  if (dot_heal_paid_.start != heal->start) {
    dot_heal_paid_ =
        DotHealPaid{.start = heal->start,
                    .floor = std::max(heal->start, dot_heal_floor_),
                    .units = 0};
  }
  const int64_t elapsed =
      std::chrono::duration_cast<std::chrono::seconds>(
          std::min(now, heal->expire) - dot_heal_paid_.floor)
          .count() +
      game::constants::kDotHealUnitSlack;
  const int64_t total = heal->duration_ms / util::kMillisPerSecond;
  const int64_t due =
      std::max<int64_t>(std::min(elapsed, total) - dot_heal_paid_.units, 0);
  const int64_t paid = std::min<int64_t>(units, due);
  if (std::cmp_less(paid, units)) {
    util::LogDebug("[User] {} dot heal asked {} units, {} due",
                   user_.character_id(), units, due);
  }
  if (paid <= 0) {
    return;
  }
  dot_heal_paid_.units += paid;
  user_.stat().HealOverTime(paid * heal->value *
                            user_.stat().mutable_basic_stat().mhp /
                            util::kPercent);
}

void UserBuffs::ForgetEndedMobSkillVictimStates() {
  using game::stat::CharacterTemporaryStat;
  const game::stat::TemporaryStats& temporary = temporary_stats();
  if (lapidification().has_value() &&
      temporary.Get(CharacterTemporaryStat::kLapidification) == nullptr) {
    set_lapidification(std::nullopt);
  }
  if (venom_snake().has_value() &&
      temporary.Get(CharacterTemporaryStat::kVenomSnake) == nullptr) {
    set_venom_snake(std::nullopt);
  }
  if (const game::stat::TemporaryStatEntry* bomb =
          temporary.Get(CharacterTemporaryStat::kExplosion);
      user_bomb().has_value() &&
      (bomb == nullptr ||
       !game::mob::IsMobSkillReason(bomb->reason,
                                    game::mob::MobSkillId::kUserBomb))) {
    set_user_bomb(std::nullopt);
  }
}

void UserBuffs::OnCalcDamageStatSetRequest() {
  user_.combat().mutable_client_calc_damage_values().Acknowledge();
  user_.skills().SyncPassiveEffects();
}

void UserBuffs::RunSetFieldStatEvents() {
  user_.combat().mutable_client_calc_damage_values().ClearPending();
  user_.combat().mutable_guided_bullet_step() = {};
  if (pending_temporary_stat_expiry_ != nullptr) {
    const auto& flag = pending_temporary_stat_expiry_->flag;
    user_.socket().SendPacket(net::packets::wvs_context::TemporaryStatReset(
        temporary_stats_, flag, game::stat::TemporaryStatClock::now()));
    ExpectCalcDamageStatSet(flag);
  }
  {
    const util::ScopedFlag running(in_set_field_stat_events_);
    game::skill::SkillEventData data;
    data.stat_changed.set_field = true;
    game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kStatChanged,
                                data);
  }
  if (pending_temporary_stat_expiry_ != nullptr) {
    user_.stat().SendStatChanged(cs::kHp | cs::kMp);
  }
}

void UserBuffs::FinishTemporaryStatExpiry() {
  if (pending_temporary_stat_expiry_ == nullptr) {
    return;
  }
  const auto expired = std::move(pending_temporary_stat_expiry_);
  expired->ended.Fire(user_, game::skill::TemporaryStatEndReason::kExpired);
}

namespace {

void ArmLapidificationFromStat(User& user,
                               const game::stat::TemporaryStatEntry& entry,
                               const MobSkillVictimClock::time_point now) {
  const std::optional<LapidificationState>& held =
      user.buffs().lapidification();
  user.buffs().set_lapidification(
      LapidificationState{.level = game::mob::MobSkillReasonLevel(entry.reason),
                          .phase = entry.value,
                          .started = held.has_value() ? held->started : now,
                          .expire = entry.expire});
}

void ArmVenomSnakeFromStat(User& user,
                           const game::stat::TemporaryStatEntry& entry,
                           const MobSkillVictimClock::time_point now) {
  const int32_t level = game::mob::MobSkillReasonLevel(entry.reason);
  const wz::MobSkillLevelData* data = wz::SkillInfo::Get().GetMobSkillLevelData(
      game::mob::MobSkillIdValue(game::mob::MobSkillId::kVenomSnake), level);
  if (data == nullptr || data->y <= 0) {
    user.buffs().set_venom_snake(std::nullopt);
    return;
  }
  const std::optional<VenomSnakeState>& held = user.buffs().venom_snake();
  user.buffs().set_venom_snake(VenomSnakeState{
      .level = level,
      .next_tick = held.has_value() ? held->next_tick
                                    : now + std::chrono::seconds(data->y),
      .expire = entry.expire});
}

void NoteMobSkillVictimStatSet(
    User& user, const game::stat::CharacterTemporaryStatFlag& flag,
    const MobSkillVictimClock::time_point now) {
  using game::mob::MobSkillId;
  using game::stat::CharacterTemporaryStat;
  const game::stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (flag.Test(CharacterTemporaryStat::kLapidification)) {
    const game::stat::TemporaryStatEntry* entry =
        temporary.Get(CharacterTemporaryStat::kLapidification);
    if (entry != nullptr && game::mob::IsMobSkillReason(
                                entry->reason, MobSkillId::kLapidification)) {
      ArmLapidificationFromStat(user, *entry, now);
    }
  }
  if (flag.Test(CharacterTemporaryStat::kVenomSnake)) {
    const game::stat::TemporaryStatEntry* entry =
        temporary.Get(CharacterTemporaryStat::kVenomSnake);
    if (entry != nullptr &&
        game::mob::IsMobSkillReason(entry->reason, MobSkillId::kVenomSnake)) {
      ArmVenomSnakeFromStat(user, *entry, now);
    }
  }
  if (flag.Test(CharacterTemporaryStat::kExplosion)) {
    const game::stat::TemporaryStatEntry* entry =
        temporary.Get(CharacterTemporaryStat::kExplosion);
    if (entry != nullptr &&
        game::mob::IsMobSkillReason(entry->reason, MobSkillId::kUserBomb)) {
      user.buffs().set_user_bomb(
          UserBombState{.level = game::mob::MobSkillReasonLevel(entry->reason),
                        .explode_at = entry->expire});
    }
  }
}

void KillOnLapidificationExpiry(User& user, const LapidificationState& ended,
                                const MobSkillVictimClock::time_point now) {
  game::field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  util::LogInfo("[Field {}] {} stayed petrified to the end of 174/{}, killed",
                field->field_id(), user.character_id(), ended.level);
  field->ForceUserDeath(user, game::constants::kSetDeadPlainEffect, now);
}

}  // namespace

void UserBuffs::SetTemporaryStat(
    const std::span<const game::stat::TemporaryStatEntry> stats) {
  if (user_.combat().invulnerable() &&
      std::ranges::any_of(stats, game::mob::IsMobDiseaseEntry)) {
    std::vector<game::stat::TemporaryStatEntry> kept;
    std::ranges::remove_copy_if(stats, std::back_inserter(kept),
                                game::mob::IsMobDiseaseEntry);
    if (!kept.empty()) {
      SetTemporaryStat(kept);
    }
    return;
  }
  // The client reads no nBuffTimeR, so the server lengthens its own casts
  const game::stat::DurationRate rate{
      .reason = user_.skills().mutable_casting_skill_id(),
      .percent =
          user_.skills().mutable_casting_skill_id() != 0
              ? user_.stat().mutable_passive_skill_data().buff_time_r +
                    (user_.donor().Has(game::donor::Perk::kBuffTime) ? 16 : 0)
              : 0};
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.Set(stats, rate);
  using game::stat::CharacterTemporaryStat;
  if (user_.donor().clone_id != 0 && user_.field() != nullptr &&
      (flag.Test(CharacterTemporaryStat::kShadowPartner) ||
       flag.Test(CharacterTemporaryStat::kShadowServant) ||
       flag.Test(CharacterTemporaryStat::kShadowIllusion))) {
    user_.field()->summoned_pool().SetDonorClone(user_, false);
  }
  SendTemporaryStatSet(flag, true);
}

void UserBuffs::SetTemporaryStatLocal(
    const std::span<const game::stat::TemporaryStatEntry> stats) {
  SendTemporaryStatSet(temporary_stats_.Set(stats), false);
}

void UserBuffs::MirrorTemporaryStat(
    const std::span<const game::stat::TemporaryStatEntry> stats) {
  std::ignore = temporary_stats_.Set(stats);
}

void UserBuffs::SendTemporaryStatSet(
    const game::stat::CharacterTemporaryStatFlag& flag, const bool to_field,
    const bool validate) {
  if (flag.IsEmpty()) {
    return;
  }
  user_.socket().SendPacket(net::packets::wvs_context::TemporaryStatSet(
      user_.stat().mutable_secondary_stat(), temporary_stats_, flag,
      game::stat::TemporaryStatClock::now()));
  ExpectCalcDamageStatSet(flag);
  if (to_field && user_.field() != nullptr &&
      !game::stat::RemoteTemporaryStatFlag(flag).IsEmpty()) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user_remote::UserTemporaryStatSet(
            user_.character_id(), user_.stat().mutable_secondary_stat(),
            temporary_stats_),
        &user_);
  }
  NoteMobSkillVictimStatSet(user_, flag, game::stat::TemporaryStatClock::now());
  if (user_.field() != nullptr &&
      flag.Test(game::stat::CharacterTemporaryStat::kRideVehicle)) {
    user_.field()->OnRideVehicleSet(user_, game::field::FieldClock::now());
  }
  if (validate) {
    user_.stat().ValidateStat();
  }
  game::skill::SkillEventData data;
  data.temporary_stat_set.flag = flag;
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kTemporaryStatSet,
                              data);
}

void UserBuffs::SendTemporaryStatReset(
    const game::stat::CharacterTemporaryStatFlag& flag) {
  ForgetEndedMobSkillVictimStates();
  if (user_.field() != nullptr &&
      flag.Test(game::stat::CharacterTemporaryStat::kRideVehicle)) {
    user_.field()->OnRideVehicleReset(user_);
  }
  user_.socket().SendPacket(net::packets::wvs_context::TemporaryStatReset(
      temporary_stats_, flag, game::stat::TemporaryStatClock::now()));
  ExpectCalcDamageStatSet(flag);
  const game::stat::CharacterTemporaryStatFlag remote =
      game::stat::RemoteTemporaryStatFlag(flag);
  if (user_.field() != nullptr && !remote.IsEmpty()) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user_remote::UserTemporaryStatReset(user_.character_id(),
                                                          remote),
        &user_);
  }
  user_.stat().ValidateStat();
}

// OnTemporaryStatSet 0x16F0B50 / Reset 0x16D3660, only with a CUserLocal
void UserBuffs::ExpectCalcDamageStatSet(
    const game::stat::CharacterTemporaryStatFlag& flag) {
  const game::stat::TemporaryStatChanges changes =
      temporary_stats_.TakeChanges();
  user_.combat().NoteGuidedBulletStep(changes);
  if (!user_.character_data_sent() || !game::stat::IsCalcDamageStat(flag)) {
    return;
  }
  // Changes another packet left behind do not describe this one
  if (changes.overflow ||
      changes.flag() != game::stat::WatchedTemporaryStatFlag(flag)) {
    user_.combat().mutable_client_calc_damage_values().ExpectAcknowledgement();
    return;
  }
  user_.combat().mutable_client_calc_damage_values().ExpectAcknowledgement(
      changes, std::chrono::steady_clock::now());
}

void UserBuffs::ResetTemporaryStat(const int32_t reason) {
  const game::skill::TemporaryStatEndWatch ended(
      user_.skills().mutable_skill_events(), temporary_stats_);
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.ResetByReason(reason);
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(user_, game::skill::TemporaryStatEndReason::kCancelled);
}

void UserBuffs::ApplyRidingField(const int32_t skill_id) {
  if (riding_field_skill_ == skill_id) {
    return;
  }
  ClearRidingField();
  riding_field_skill_ = skill_id;
  if (temporary_stats_.GetValue(
          game::stat::CharacterTemporaryStat::kRideVehicle) != 0) {
    const int32_t own_vehicle_reason = temporary_stats_.GetReason(
        game::stat::CharacterTemporaryStat::kRideVehicle);
    if (!IsRidingFieldVehicleSkillGated(skill_id)) {
      util::LogInfo("[Field] {} keeps vehicle {} over riding field skill {}",
                    user_.character_id(), own_vehicle_reason, skill_id);
      return;
    }
    util::LogInfo("[Field] {} leaves vehicle {} for riding field skill {}",
                  user_.character_id(), own_vehicle_reason, skill_id);
    if (own_vehicle_reason != 0) {
      ResetTemporaryStat(own_vehicle_reason);
    } else {
      ResetTemporaryStatByStat(
          game::stat::CharacterTemporaryStat::kRideVehicle);
    }
  }
  MountRidingField();
}

void UserBuffs::MountRidingField() {
  // A ridingField skill has one level, level/1 with its vehicleID
  constexpr int32_t kRidingFieldSkillLevel = 1;
  const int32_t skill_id = riding_field_skill_;
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  const std::optional<game::skill::BuffPlan> plan =
      skill != nullptr
          ? game::skill::PlanGenericBuff(*skill, kRidingFieldSkillLevel,
                                         game::stat::TemporaryStatClock::now())
          : std::nullopt;
  if (!plan) {
    util::LogWarn("[Field] riding field skill {} mounts no vehicle", skill_id);
    return;
  }
  riding_field_mounted_ = true;
  SetTemporaryStat(plan->entries());
}

void UserBuffs::ClearRidingField() {
  if (riding_field_skill_ == 0) {
    return;
  }
  const int32_t skill_id = riding_field_skill_;
  riding_field_skill_ = 0;
  if (std::exchange(riding_field_mounted_, false)) {
    ResetTemporaryStat(skill_id);
  }
}

void UserBuffs::ResetTemporaryStatByStat(
    const game::stat::CharacterTemporaryStat stat) {
  const game::skill::TemporaryStatEndWatch ended(
      user_.skills().mutable_skill_events(), temporary_stats_);
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.ResetStat(stat);
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(user_, game::skill::TemporaryStatEndReason::kCancelled);
}

size_t UserBuffs::ResetPlayerSkillTemporaryStats() {
  const game::skill::TemporaryStatEndWatch ended(
      user_.skills().mutable_skill_events(), temporary_stats_);
  game::stat::CharacterTemporaryStatFlag flag;
  size_t reasons = 0;
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  while (true) {
    const auto entries = temporary_stats_.entries();
    const auto found = std::ranges::find_if(
        entries, [&](const game::stat::TemporaryStatEntry& entry) {
          const wz::SkillEntry* skill =
              entry.reason > 0 &&
                      !game::stat::IsSoulGaugeTemporaryStat(entry.stat)
                  ? skills.GetSkill(entry.reason)
                  : nullptr;
          return skill != nullptr && !skill->not_removed_by_dispel();
        });
    if (found == entries.end()) {
      break;
    }
    flag |= temporary_stats_.ResetByReason(found->reason);
    ++reasons;
  }
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(user_, game::skill::TemporaryStatEndReason::kCancelled);
  return reasons;
}

void UserBuffs::SetLarknessState(const game::stat::LarknessState& state) {
  temporary_stats_.SetLarknessState(state);
  user_.socket().SendPacket(net::packets::user::ChangeLarknessStack(state));
}

void UserBuffs::SetMobZoneState(const uint32_t mob_id, const bool in) {
  using game::stat::CharacterTemporaryStat;
  if (!temporary_stats_.SetMobZoneStateMob(mob_id, in)) {
    return;
  }
  if (temporary_stats_.mob_zone_state().empty()) {
    const game::stat::CharacterTemporaryStatFlag flag =
        temporary_stats_.ResetStat(CharacterTemporaryStat::kMobZoneState);
    if (!flag.IsEmpty()) {
      SendTemporaryStatReset(flag);
    }
    return;
  }
  if (temporary_stats_.IsSet(CharacterTemporaryStat::kMobZoneState)) {
    // A changed set needs the whole list again, so resend the same entry
    const game::stat::TemporaryStatEntry held =
        *temporary_stats_.Get(CharacterTemporaryStat::kMobZoneState);
    SetTemporaryStat(std::span(&held, 1));
    return;
  }
  const std::chrono::milliseconds duration{
      game::constants::kMobZoneStateDurationMs};
  const game::stat::TemporaryStatEntry entry{
      .stat = CharacterTemporaryStat::kMobZoneState,
      .value = game::constants::kMobZoneStateOn,
      .duration_ms = game::constants::kMobZoneStateDurationMs,
      .expire = game::stat::TemporaryStatClock::now() + duration};
  SetTemporaryStat(std::span(&entry, 1));
}

void UserBuffs::UpdateTemporaryStats(
    const std::chrono::steady_clock::time_point now) {
  if (!user_.skills()
           .mutable_skill_events()
           .Get(game::skill::SkillEvent::kFieldTick)
           .empty()) {
    game::skill::SkillEventData data;
    game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kFieldTick,
                                data);
  }
  if (temporary_stats_.empty()) {
    return;
  }
  if (const game::stat::TemporaryStatEntry* regen =
          temporary_stats_.Get(game::stat::CharacterTemporaryStat::kRegen)) {
    HealRegen(*regen, now);
  }
  if (!temporary_stats_.HasExpired(now)) {
    return;
  }
  game::skill::SkillEventData expiring;
  game::skill::RunSkillEvents(
      user_, game::skill::SkillEvent::kTemporaryStatExpiring, expiring);
  const game::skill::TemporaryStatEndWatch ended(
      user_.skills().mutable_skill_events(), temporary_stats_);
  const std::optional<LapidificationState> lapidified = lapidification_;
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.ResetExpired(now);
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(user_, game::skill::TemporaryStatEndReason::kExpired);
  if (lapidified.has_value() &&
      flag.Test(game::stat::CharacterTemporaryStat::kLapidification)) {
    KillOnLapidificationExpiry(user_, *lapidified, now);
  }
}

void UserBuffs::CheckTemporaryStatDuration() {
  const auto now = game::stat::TemporaryStatClock::now();
  if (user_bomb_.has_value() && now >= user_bomb_->explode_at &&
      user_.field() != nullptr) {
    user_.field()->ExplodeUserBomb(user_.character_id(), now);
  }
  if (!temporary_stats_.HasCheckedByTime(now)) {
    return;
  }
  game::skill::SkillEventData expiring;
  game::skill::RunSkillEvents(
      user_, game::skill::SkillEvent::kTemporaryStatExpiring, expiring);
  const game::skill::TemporaryStatEndWatch ended(
      user_.skills().mutable_skill_events(), temporary_stats_);
  const std::optional<LapidificationState> lapidified = lapidification_;
  const game::stat::CharacterTemporaryStatFlag flag =
      temporary_stats_.ResetCheckedByTime(now);
  if (!flag.IsEmpty()) {
    SendTemporaryStatReset(flag);
  }
  ended.Fire(user_, game::skill::TemporaryStatEndReason::kExpired);
  if (lapidified.has_value() &&
      flag.Test(game::stat::CharacterTemporaryStat::kLapidification)) {
    KillOnLapidificationExpiry(user_, *lapidified, now);
  }
}

// The client never heals from Regen, only GetRemainTime 0x40CCF0 reads it
void UserBuffs::HealRegen(const game::stat::TemporaryStatEntry& regen,
                          const std::chrono::steady_clock::time_point now) {
  constexpr auto kInterval = game::constants::kRegenHealInterval;
  const auto start =
      regen.expire - std::chrono::milliseconds(regen.duration_ms);
  if (next_regen_heal_ <= start) {
    const auto elapsed = now - start;
    next_regen_heal_ = start + kInterval * (elapsed / kInterval + 1);
  }
  int64_t heal = 0;
  while (next_regen_heal_ <= now && next_regen_heal_ <= regen.expire) {
    heal += regen.value;
    next_regen_heal_ += kInterval;
  }
  user_.stat().HealOverTime(heal);
}

void UserBuffs::ApplyItemBuff(const game::item::ItemBuffEffect& effect,
                              const int32_t item_id,
                              const std::chrono::steady_clock::time_point now) {
  std::array<game::stat::TemporaryStatEntry, game::item::kMaxItemBuffStats>
      entries{};
  size_t count = 0;
  for (const game::item::ItemBuffStat& buff : effect.entries()) {
    entries[count++] = game::stat::TemporaryStatEntry{
        .stat = buff.stat,
        .value = buff.value,
        .reason = -item_id,
        .duration_ms = effect.duration_ms,
        .expire = effect.duration_ms > 0
                      ? now + std::chrono::milliseconds(effect.duration_ms)
                      : game::stat::TemporaryStatClock::time_point::max(),
        .start = now,
        .extra = game::stat::GetResetTemporaryStatExtra(buff.stat)};
  }
  if (effect.defense_att != 0) {
    temporary_stats_.SetDefenseAtt(effect.defense_att);
  }
  SetTemporaryStat(std::span(entries).first(count));
}

void UserBuffs::CancelItemBuff(const int32_t item_id) {
  // HandleRButtonClk 0x14DE80A never sends Sheep Transformation's cancel
  if (constexpr int32_t kSheepTransformationItem = 2210118;
      item_id == kSheepTransformationItem) {
    util::LogDebug("[Item] {} CP 161 for item {} refused", user_.character_id(),
                   item_id);
    return;
  }
  ResetTemporaryStat(-item_id);
}

void UserBuffs::SetDice(const game::stat::TemporaryStatEntry& entry,
                        const game::stat::DiceInfo& info) {
  if (entry.stat != game::stat::CharacterTemporaryStat::kDice) {
    util::LogError("[Stat] {} SetDice got CTS bit {}", user_.character_id(),
                   static_cast<int>(std::to_underlying(entry.stat)));
    return;
  }
  temporary_stats_.SetDiceInfo(info);
  SetTemporaryStat(std::span(&entry, 1));
}

void UserBuffs::SetStopForceAtom(const game::stat::TemporaryStatEntry& entry,
                                 const game::stat::StopForceAtom& atom) {
  if (entry.stat != game::stat::CharacterTemporaryStat::kStopForceAtomInfo) {
    util::LogError("[Stat] {} SetStopForceAtom got CTS bit {}",
                   user_.character_id(),
                   static_cast<int>(std::to_underlying(entry.stat)));
    return;
  }
  temporary_stats_.SetStopForceAtom(atom);
  SetTemporaryStat(std::span(&entry, 1));
}

void UserBuffs::OnLeaveField() {
  game::skill::ClearPartyAreaBuffs(user_);
  lapidification_.reset();
  user_bomb_.reset();
  constexpr game::stat::CharacterTemporaryStat kReturnTeleportStat =
      game::stat::CharacterTemporaryStat::kReturnTeleport;
  if (temporary_stats_.Get(kReturnTeleportStat) != nullptr) {
    ResetTemporaryStatByStat(kReturnTeleportStat);
  }
}

UserBuffs::UserBuffs(User& user, game::stat::TemporaryStats temporary_stats)
    : user_(user), temporary_stats_(std::move(temporary_stats)) {}

}  // namespace lonems::user

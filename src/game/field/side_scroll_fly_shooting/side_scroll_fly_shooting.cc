#include "game/field/side_scroll_fly_shooting/side_scroll_fly_shooting.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_state.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/client_socket.h"
#include "net/packets/field/side_scroll_fly_shooting_packet.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rate_limit.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

namespace ssfs_packets = net::packets::field;
using stat::CharacterTemporaryStat;

constexpr int32_t kShooterReturnStartPointType = 0;
constexpr int32_t kShooterNoReturnField = 999999999;
constexpr int32_t kShooterStatOn = 1;
constexpr std::chrono::seconds kShooterRefusalLogInterval{1};

[[nodiscard]] int32_t ReadyBatteryOf(
    const std::array<int32_t, kShooterBatteryCount>& charges) {
  for (size_t battery = 0; battery < charges.size(); ++battery) {
    if (charges[battery] >= kShooterBatteryFullCharges) {
      return static_cast<int32_t>(battery);
    }
  }
  return kNoReadyShooterBattery;
}

[[nodiscard]] stat::TemporaryStatEntry MakeShooterStat(
    const CharacterTemporaryStat which, const int32_t value,
    const int32_t reason, const std::chrono::milliseconds duration,
    const stat::TemporaryStatClock::time_point now) {
  stat::TemporaryStatEntry entry;
  entry.stat = which;
  entry.value = value;
  entry.reason = reason;
  entry.duration_ms = static_cast<int32_t>(duration.count());
  entry.expire = duration.count() > 0
                     ? now + duration
                     : stat::TemporaryStatClock::time_point::max();
  return entry;
}

void SetShooterStat(user::User& user, const CharacterTemporaryStat which,
                    const int32_t value, const int32_t reason,
                    const std::chrono::milliseconds duration) {
  const stat::TemporaryStatEntry entry = MakeShooterStat(
      which, value, reason, duration, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

void SetShotStat(user::User& user, const int32_t level) {
  SetShooterStat(user, CharacterTemporaryStat::kSSFShootingAttack,
                 std::min(level, kShooterBulletStatCap),
                 kSsfShootingAttackStatReason, std::chrono::milliseconds(0));
}

[[nodiscard]] bool HasShooterReason(const user::User& user,
                                    const CharacterTemporaryStat which,
                                    const int32_t reason) {
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  return temporary.GetValue(which) != 0 && temporary.GetReason(which) == reason;
}

void ResetShooterStats(user::User& user) {
  if (user.buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kSSFShootingAttack) != 0) {
    user.buffs().ResetTemporaryStatByStat(
        CharacterTemporaryStat::kSSFShootingAttack);
  }
  if (HasShooterReason(user, CharacterTemporaryStat::kShieldAttack,
                       kSsfShieldAttackSkill)) {
    user.buffs().ResetTemporaryStat(kSsfShieldAttackSkill);
  }
  if (HasShooterReason(user, CharacterTemporaryStat::kDarkSight,
                       kSsfDarkSightSkill)) {
    user.buffs().ResetTemporaryStat(kSsfDarkSightSkill);
  }
}

[[nodiscard]] bool IsShooterShielded(const user::User& user) {
  return user.buffs().temporary_stats().GetValue(
             CharacterTemporaryStat::kShieldAttack) != 0 ||
         HasShooterReason(user, CharacterTemporaryStat::kDarkSight,
                          kSsfDarkSightSkill);
}

[[nodiscard]] std::optional<TransferTarget> ShooterReturnTarget(
    const Field& field) {
  const wz::FieldTemplate& source = field.field_template();
  for (const int32_t candidate : {source.forced_return(), source.return_map()}) {
    if (candidate <= 0 || candidate == kShooterNoReturnField ||
        candidate == field.field_id()) {
      continue;
    }
    const wz::FieldTemplate* destination =
        wz::FieldInfo::Get().GetField(candidate);
    if (destination == nullptr) {
      continue;
    }
    TransferTarget target;
    target.field_id = candidate;
    for (const wz::Portal& portal : destination->portals()) {
      if (portal.type == kShooterReturnStartPointType &&
          std::in_range<uint8_t>(portal.sn)) {
        target.portal = static_cast<uint8_t>(portal.sn);
        break;
      }
    }
    return target;
  }
  return std::nullopt;
}

[[nodiscard]] bool RidesShooterShip(const user::User& user) {
  return stat::IsSsfShootingVehicle(user.buffs().temporary_stats());
}

[[nodiscard]] bool MountShooterShip(const Field& field, user::User& user) {
  if (RidesShooterShip(user)) {
    return true;
  }
  const int32_t ship_skill = field.field_template().riding_field();
  if (ship_skill == 0) {
    return false;
  }
  user.buffs().ApplyRidingField(ship_skill);
  if (!RidesShooterShip(user)) {
    const int32_t own_vehicle_reason =
        user.buffs().temporary_stats().GetReason(
            CharacterTemporaryStat::kRideVehicle);
    util::LogInfo("[Ssfs] {} leaves vehicle {} for the ship in field {}",
                  user.character_id(), own_vehicle_reason, field.field_id());
    if (own_vehicle_reason != 0) {
      user.buffs().ResetTemporaryStat(own_vehicle_reason);
    } else {
      user.buffs().ResetTemporaryStatByStat(
          CharacterTemporaryStat::kRideVehicle);
    }
    user.buffs().MountRidingField();
  }
  return RidesShooterShip(user);
}

size_t EraseShooterMobs(Field& field, user::User& user,
                        const FieldClock::time_point now) {
  std::vector<ObjectId> targets;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (!mob.dead() && !mob::IsBossTemplate(mob.mob_template())) {
      targets.push_back(mob.object_id());
    }
  }
  size_t killed = 0;
  for (const ObjectId mob_id : targets) {
    if (field.KillMob(user, mob_id, now)) {
      ++killed;
    }
  }
  return killed;
}

}

void Field::QueueSideScrollFlyShootingExit(const uint32_t character_id) {
  if (instance_ != nullptr) {
    const TransferTarget exit = instance_->ExitTarget();
    instance_->QueueWarp(InstanceWarp{.character_id = character_id,
                                      .field_id = exit.field_id,
                                      .portal = exit.portal,
                                      .inside = false});
    return;
  }
  const std::optional<TransferTarget> target = ShooterReturnTarget(*this);
  if (!target) {
    util::LogWarn("[Ssfs] field {} has no return field for {}", field_id(),
                  character_id);
    return;
  }
  QueueUserWarp(character_id, *target);
}

const SideScrollFlyShooting::Shooter* SideScrollFlyShooting::Find(
    const uint32_t character_id) const {
  const auto found =
      std::ranges::find(shooters_, character_id, &Shooter::character_id);
  return found != shooters_.end() ? &*found : nullptr;
}

SideScrollFlyShooting::Shooter* SideScrollFlyShooting::FindMutable(
    const uint32_t character_id) {
  const auto found =
      std::ranges::find(shooters_, character_id, &Shooter::character_id);
  return found != shooters_.end() ? &*found : nullptr;
}

bool SideScrollFlyShooting::Begin(Field& field, user::User& user,
                                  const ShooterStart& start) {
  if (start.max_hearts < 1 || start.max_hearts > kShooterMaxHearts ||
      start.hearts < 1 || start.hearts > start.max_hearts) {
    return false;
  }
  if (!MountShooterShip(field, user)) {
    util::LogWarn("[Ssfs] {} cannot ride the ship in field {}",
                  user.character_id(), field.field_id());
    return false;
  }
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr) {
    shooter = &shooters_.emplace_back();
  }
  *shooter = Shooter{.character_id = user.character_id(),
                     .hearts = start.hearts,
                     .max_hearts = start.max_hearts,
                     .level = kShooterMinLevel,
                     .stage = 0,
                     .charges = {},
                     .playing = false,
                     .exit_requested = false,
                     .last_hit = std::nullopt};
  user.socket().SendPacket(ssfs_packets::SsfShootingGameInit(start.max_hearts));
  SetShotStat(user, shooter->level);
  SendUserInfo(field, *shooter);
  util::LogInfo("[Ssfs] {} began in field {} with {} of {} hearts",
                user.character_id(), field.field_id(), start.hearts,
                start.max_hearts);
  return true;
}

bool SideScrollFlyShooting::Ready(user::User& user, const int32_t stage,
                                  const bool boss) {
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr || shooter->hearts <= 0 || stage < 1 ||
      stage > kMaxShooterStage) {
    return false;
  }
  shooter->stage = stage;
  shooter->playing = true;
  shooter->exit_requested = false;
  user.socket().SendPacket(
      ssfs_packets::SsfShootingStageReady(stage - 1, boss));
  return true;
}

bool SideScrollFlyShooting::Clear(user::User& user) {
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr) {
    return false;
  }
  shooter->playing = false;
  user.socket().SendPacket(ssfs_packets::SsfShootingStageClear());
  return true;
}

bool SideScrollFlyShooting::Fail(user::User& user) {
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr) {
    return false;
  }
  shooter->playing = false;
  user.socket().SendPacket(ssfs_packets::SsfShootingStageFail());
  return true;
}

bool SideScrollFlyShooting::AddBattery(Field& field, user::User& user,
                                       const ShooterBattery battery,
                                       const int32_t charges) {
  Shooter* shooter = FindMutable(user.character_id());
  const auto index = static_cast<size_t>(std::to_underlying(battery));
  if (shooter == nullptr || index >= shooter->charges.size() || charges < 1 ||
      shooter->charges[index] >= kShooterBatteryFullCharges) {
    return false;
  }
  shooter->charges[index] = std::min(kShooterBatteryFullCharges,
                                     shooter->charges[index] + charges);
  SendUserInfo(field, *shooter);
  return true;
}

bool SideScrollFlyShooting::LevelUp(Field& field, user::User& user) {
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr || shooter->level >= kShooterMaxLevel) {
    return false;
  }
  ++shooter->level;
  SetShotStat(user, shooter->level);
  SendUserInfo(field, *shooter);
  return true;
}

bool SideScrollFlyShooting::AddHeart(Field& field, user::User& user) {
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr || shooter->hearts >= shooter->max_hearts) {
    return false;
  }
  ++shooter->hearts;
  SendUserInfo(field, *shooter);
  return true;
}

std::optional<ShooterStatus> SideScrollFlyShooting::Status(
    const uint32_t character_id) const {
  const Shooter* shooter = Find(character_id);
  if (shooter == nullptr) {
    return std::nullopt;
  }
  return ShooterStatus{.hearts = shooter->hearts,
                       .level = shooter->level,
                       .stage = shooter->stage};
}

void SideScrollFlyShooting::End(user::User& user) { Remove(user); }

void SideScrollFlyShooting::OnHitUser(
    Field& field, user::User& user,
    const std::chrono::steady_clock::time_point now) {
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr || !shooter->playing || shooter->hearts <= 0) {
    util::LogDebug("[Ssfs] {} CP 793 outside a running stage",
                   user.character_id());
    return;
  }
  if (IsShooterShielded(user) ||
      (shooter->last_hit && now - *shooter->last_hit < kShooterHitInterval)) {
    return;
  }
  shooter->last_hit = now;
  --shooter->hearts;
  SendUserInfo(field, *shooter);
  if (shooter->hearts > 0) {
    return;
  }
  shooter->playing = false;
  user.socket().SendPacket(ssfs_packets::SsfShootingStageFail());
  util::LogInfo("[Ssfs] {} lost the last heart in field {} stage {}",
                user.character_id(), field.field_id(), shooter->stage);
  ReportOutcome(field, user, ShooterOutcome::kFail);
}

void SideScrollFlyShooting::OnLethalAttack(
    Field& field, user::User& user, const int32_t ready_battery,
    const std::chrono::steady_clock::time_point now) {
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr || !shooter->playing) {
    util::LogWarn("[Ssfs] {} CP 794 outside a running stage",
                  user.character_id());
    return;
  }
  if (ready_battery < 0 ||
      std::cmp_greater_equal(ready_battery, shooter->charges.size()) ||
      shooter->charges[static_cast<size_t>(ready_battery)] <
          kShooterBatteryFullCharges) {
    util::LogDebug("[Ssfs] {} CP 794 battery {} refused: it is not full",
                   user.character_id(), ready_battery);
    return;
  }
  const auto fired = static_cast<size_t>(ready_battery);
  const ShooterBatterySkill& lethal = kShooterBatterySkills[fired];
  shooter->charges[fired] = 0;
  switch (lethal.battery) {
    case ShooterBattery::kShieldAttack:
      SetShooterStat(user, CharacterTemporaryStat::kShieldAttack,
                     kShooterStatOn, lethal.skill_id,
                     kSsfShieldAttackDuration);
      break;
    case ShooterBattery::kEraseAll:
      util::LogDebug("[Ssfs] {} Erase All killed {} mobs", user.character_id(),
                     EraseShooterMobs(field, user, now));
      break;
    case ShooterBattery::kDarkSight:
      SetShooterStat(user, CharacterTemporaryStat::kDarkSight, kShooterStatOn,
                     lethal.skill_id, kSsfDarkSightDuration);
      break;
  }
  field.user_pool().Broadcast(ssfs_packets::SsfShootingUserLethalAttack(
      user.character_id(), lethal.skill_id));
  if (const Shooter* after = Find(user.character_id())) {
    SendUserInfo(field, *after);
  }
}

void SideScrollFlyShooting::OnExit(Field& field, user::User& user) {
  Shooter* shooter = FindMutable(user.character_id());
  if (shooter == nullptr) {
    thread_local util::CharacterLogThrottle throttle{
        kShooterRefusalLogInterval};
    if (throttle.Allow(user.character_id(), std::chrono::steady_clock::now())) {
      util::LogWarn("[Ssfs] {} CP 795 with no shooter in field {}",
                    user.character_id(), field.field_id());
    }
    return;
  }
  if (std::exchange(shooter->exit_requested, true)) {
    return;
  }
  ReportOutcome(field, user, ShooterOutcome::kExit);
}

void SideScrollFlyShooting::OnUserLeave(user::User& user) { Remove(user); }

void SideScrollFlyShooting::Remove(user::User& user) {
  const auto found =
      std::ranges::find(shooters_, user.character_id(), &Shooter::character_id);
  if (found == shooters_.end()) {
    return;
  }
  shooters_.erase(found);
  ResetShooterStats(user);
}

void SideScrollFlyShooting::SendUserInfo(const Field& field,
                                         const Shooter& shooter) {
  field.user_pool().Broadcast(ssfs_packets::SsfShootingUserInfoPacket(
      ssfs_packets::SsfShootingUserInfo{
          .character_id = shooter.character_id,
          .hearts = shooter.hearts,
          .level = shooter.level,
          .charges = shooter.charges,
          .ready_battery = ReadyBatteryOf(shooter.charges)}));
}

void SideScrollFlyShooting::ReportOutcome(Field& field, const user::User& user,
                                          const ShooterOutcome outcome) {
  FieldInstance* instance = field.instance();
  if (instance != nullptr &&
      instance->QueueShooterEnded(user.character_id(), outcome)) {
    return;
  }
  if (outcome == ShooterOutcome::kExit) {
    field.QueueSideScrollFlyShootingExit(user.character_id());
    return;
  }
  util::LogInfo("[Ssfs] {} {} in field {} with no onShooter hook",
                user.character_id(), ShooterOutcomeName(outcome),
                field.field_id());
}

bool IsLiveShooter(const user::User& user) {
  const Field* field = user.field();
  const SideScrollFlyShooting* shooting =
      field != nullptr ? field->side_scroll_fly_shooting() : nullptr;
  return shooting != nullptr && shooting->IsPlaying(user.character_id()) &&
         stat::IsSsfShootingVehicle(user.buffs().temporary_stats());
}

bool HasShooterShieldAttack(const user::User& user) {
  return HasShooterReason(user, CharacterTemporaryStat::kShieldAttack,
                          kSsfShieldAttackSkill);
}

}

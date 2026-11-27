#include "game/field/follow_character.h"

#include <cstdlib>

#include "game/field/field.h"
#include "game/stat/secondary_stat.h"
#include "net/packets/user/follow_character_packet.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/field_info.h"

namespace lonems::game::field {
namespace {

constexpr auto kFollowRequestLifetime = std::chrono::seconds(30);
// CWvsContext::OnSetPassenserRequest 0x16E1805 checks horizontal distance
constexpr int kFollowRangeX = 80;
// CWvsContext::OnSetPassenserRequest 0x16E1837 checks vertical distance
constexpr int kFollowRangeY = 30;
// CWvsContext::OnSetPassenserRequest 0x16E1792 permits this driver mount
constexpr int32_t kPassengerMount = 1932052;

std::optional<FollowCharacterFailure> CheckFollowPair(
    const user::User& passenger, const user::User& driver) {
  using Stat = stat::CharacterTemporaryStat;
  const int32_t mount =
      driver.buffs().temporary_stats().GetValue(Stat::kRideVehicle);
  if (passenger.dead() || driver.dead() ||
      passenger.multi_ride().riding_together() ||
      driver.multi_ride().riding_together() ||
      passenger.buffs().temporary_stats().IsSet(Stat::kMorph) ||
      driver.buffs().temporary_stats().IsSet(Stat::kMorph) ||
      stat::IsVehicle(
          passenger.buffs().temporary_stats().GetValue(Stat::kRideVehicle)) ||
      (stat::IsVehicle(mount) && mount != kPassengerMount)) {
    return FollowCharacterFailure::kTargetBusy;
  }
  if (std::abs(passenger.position().x - driver.position().x) > kFollowRangeX ||
      std::abs(passenger.position().y - driver.position().y) > kFollowRangeY) {
    return FollowCharacterFailure::kTooFar;
  }
  return std::nullopt;
}

void RefuseFollow(const user::User& passenger,
                  const FollowCharacterFailure reason,
                  const uint32_t target_id) {
  using net::packets::user::UserFollowCharacterFailed;
  passenger.socket().SendPacket(UserFollowCharacterFailed(
      FollowCharacterFailure::kReset, kNoFollowCharacter));
  passenger.socket().SendPacket(UserFollowCharacterFailed(reason, target_id));
}

}  // namespace

// CUserLocal::Update 0x1527C0F and CUserRemote::Update 0x1572E55
user::FieldPosition FollowCharacterPosition(const user::User& driver) {
  constexpr int kLadderAction = 7;
  constexpr int kRopeAction = 8;
  auto position = driver.position();
  const int action = position.move_action >> 1;
  const bool climbing = action == kLadderAction || action == kRopeAction;
  if (climbing &&
      driver.buffs().temporary_stats().GetValue(
          stat::CharacterTemporaryStat::kRideVehicle) != kPassengerMount) {
    constexpr int32_t kClimbDistance = 30;
    position.y = util::ClampToInt16(position.y + kClimbDistance);
  } else {
    constexpr int32_t kFollowDistance = 50;
    const bool left = (position.move_action & 1) != 0;
    position.x = util::ClampToInt16(
        position.x + (left || climbing ? kFollowDistance : -kFollowDistance));
  }
  return position;
}

void Field::RequestFollowCharacter(user::User& passenger,
                                   const uint32_t driver_id,
                                   const FieldClock::time_point now) const {
  if (!passenger.TakeFollowRequest(now)) {
    return;
  }
  if (passenger.follow().phase == FollowPhase::kAwaitingPortal) {
    passenger.set_follow({});
  }
  const FollowCharacterState& current = passenger.follow();
  if ((current.phase == FollowPhase::kRequesting ||
       current.phase == FollowPhase::kPassenger) &&
      current.peer->character_id() == driver_id) {
    return;
  }
  if (current.phase != FollowPhase::kIdle) {
    const auto failure = current.phase == FollowPhase::kPassenger
                             ? FollowCharacterFailure::kAlreadyFollowing
                             : FollowCharacterFailure::kTargetBusy;
    RefuseFollow(passenger, failure, driver_id);
    return;
  }
  if (field_template().no_follow_character() != 0) {
    RefuseFollow(passenger, FollowCharacterFailure::kFieldRestricted,
                 driver_id);
    return;
  }
  user::User* driver = user_pool_.Find(driver_id);
  if (driver == nullptr || driver == &passenger) {
    RefuseFollow(passenger, FollowCharacterFailure::kTargetBusy, driver_id);
    return;
  }
  if (driver->follow().phase == FollowPhase::kPassenger) {
    RefuseFollow(passenger, FollowCharacterFailure::kTargetFollowing,
                 driver->driver_id());
    return;
  }
  if (driver->follow().phase != FollowPhase::kIdle) {
    RefuseFollow(passenger, FollowCharacterFailure::kTargetBusy, driver_id);
    return;
  }
  if (const auto failure = CheckFollowPair(passenger, *driver)) {
    RefuseFollow(passenger, *failure, driver_id);
    return;
  }
  const auto expires = now + kFollowRequestLifetime;
  passenger.set_follow(
      {.phase = FollowPhase::kRequesting, .peer = driver, .expires = expires});
  driver->set_follow(
      {.phase = FollowPhase::kInvited, .peer = &passenger, .expires = expires});
  user_pool_.FlushBroadcasts();
  driver->socket().SendPacket(
      net::packets::wvs_context::SetPassenserRequest(passenger.character_id()));
}

void Field::OnSetPassenserResult(user::User& driver,
                                 const uint32_t passenger_id,
                                 std::optional<FollowCharacterFailure> failure,
                                 const FieldClock::time_point now) const {
  const FollowCharacterState request = driver.follow();
  if (request.phase != FollowPhase::kInvited ||
      request.peer->character_id() != passenger_id) {
    return;
  }
  user::User& passenger = *request.peer;
  if (now >= request.expires) {
    failure = FollowCharacterFailure::kDeclined;
  } else if (!failure) {
    failure = CheckFollowPair(passenger, driver);
  }
  if (failure) {
    passenger.set_follow({});
    driver.set_follow({});
    RefuseFollow(passenger, *failure, driver.character_id());
    return;
  }
  passenger.OnMove(FollowCharacterPosition(driver));
  passenger.set_follow(
      {.phase = FollowPhase::kPassenger, .peer = &driver, .expires = {}});
  driver.set_follow(
      {.phase = FollowPhase::kDriver, .peer = &passenger, .expires = {}});
  user_pool_.Broadcast(net::packets::user::UserFollowCharacter(
      passenger_id, driver.character_id()));
}

void Field::StopFollowing(user::User& participant) const {
  const FollowCharacterState state = participant.follow();
  if (state.phase == FollowPhase::kAwaitingPortal) {
    participant.set_follow({});
    return;
  }
  if (state.phase == FollowPhase::kIdle) {
    return;
  }
  user::User& passenger = state.phase == FollowPhase::kPassenger ||
                                  state.phase == FollowPhase::kRequesting
                              ? participant
                              : *state.peer;
  state.peer->set_follow({});
  participant.set_follow({});
  if (state.phase == FollowPhase::kPassenger ||
      state.phase == FollowPhase::kDriver) {
    const user::User& driver =
        state.phase == FollowPhase::kDriver ? participant : *state.peer;
    passenger.OnMove(driver.position());
    user_pool_.Broadcast(net::packets::user::UserFollowCharacter(
        passenger.character_id(), kNoFollowCharacter));
  } else {
    passenger.socket().SendPacket(net::packets::user::UserFollowCharacterFailed(
        FollowCharacterFailure::kReset, kNoFollowCharacter));
  }
}

void Field::PrepareFollowPortal(user::User& user, const Field& destination,
                                TransferTarget& target,
                                const FieldClock::time_point now) const {
  const FollowCharacterState state = user.follow();
  if (target.follow_portal == nullptr ||
      (state.phase != FollowPhase::kDriver &&
       state.phase != FollowPhase::kAwaitingPortal)) {
    return;
  }
  const wz::Portal& portal = *target.follow_portal;
  if (destination.field_id() != portal.target_field ||
      destination.field_template().no_follow_character() != 0) {
    return;
  }
  if (state.phase == FollowPhase::kAwaitingPortal) {
    if (now < state.expires &&
        destination.user_pool().Find(state.old_driver_id) != nullptr) {
      target.old_driver_id = state.old_driver_id;
    }
    return;
  }
  if (!std::in_range<int16_t>(portal.x) || !std::in_range<int16_t>(portal.y)) {
    return;
  }
  user::User& passenger = *state.peer;
  user.set_follow({});
  passenger.set_follow({.phase = FollowPhase::kAwaitingPortal,
                        .expires = now + kFollowRequestLifetime,
                        .old_driver_id = user.character_id()});
  auto position = user.position();
  position.x = static_cast<int16_t>(portal.x);
  position.y = static_cast<int16_t>(portal.y);
  passenger.OnMove(position);
  user_pool_.Broadcast(net::packets::user::UserFollowCharacterTransfer(
      passenger.character_id(), portal.x, portal.y));
}

}  // namespace lonems::game::field

#include "game/field/multi_ride.h"

#include <algorithm>
#include <cstdlib>
#include <optional>

#include "game/field/field.h"
#include "game/field/follow_character.h"
#include "game/stat/secondary_stat.h"
#include "net/packets/user/multi_ride_packet.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/item_info.h"

namespace lonems::game::field {
namespace {

using net::packets::user::MultiRideRelease;

constexpr auto kMultiRideInviteLifetime = std::chrono::seconds(30);
constexpr auto kMultiRideInviteCooldown = std::chrono::seconds(5);
// CUserLocal::OnMountRideRequest 0x14CE461 declines a driver farther in x
constexpr int kMultiRideRangeX = 160;
// CUserLocal::OnMountRideRequest 0x14CE499 declines a driver farther in y
constexpr int kMultiRideRangeY = 30;

int32_t RideVehicleOf(const user::User& user) {
  return user.buffs().temporary_stats().GetValue(
      stat::CharacterTemporaryStat::kRideVehicle);
}

// MultiRideState_IsFull 0x1614160 compares the seats with passengerNum
size_t PassengerCapacity(const int32_t vehicle_item_id) {
  const wz::ItemTemplate* vehicle =
      vehicle_item_id != kNoMultiRideVehicle
          ? wz::ItemInfo::Get().GetItem(vehicle_item_id)
          : nullptr;
  if (vehicle == nullptr || vehicle->passenger_num() <= 0) {
    return 0;
  }
  return std::min(static_cast<size_t>(vehicle->passenger_num()),
                  kMaxMultiRideSeats);
}

bool CanBoard(const user::User& rider, const user::User& driver) {
  return !rider.dead() && !rider.multi_ride().riding_together() &&
         rider.follow().phase == FollowPhase::kIdle &&
         !stat::IsVehicle(RideVehicleOf(rider)) &&
         std::abs(rider.position().x - driver.position().x) <=
             kMultiRideRangeX &&
         std::abs(rider.position().y - driver.position().y) <= kMultiRideRangeY;
}

bool CanDrive(const user::User& driver, const int32_t vehicle_item_id) {
  return !driver.dead() && driver.multi_ride().passenger() == nullptr &&
         driver.follow().phase == FollowPhase::kIdle &&
         RideVehicleOf(driver) == vehicle_item_id;
}

std::optional<int32_t> FreeSeat(const MultiRideDriver& driver,
                                const size_t capacity) {
  for (size_t seat = 0; seat < capacity; ++seat) {
    if (driver.passengers[seat] == kEmptyMultiRideSeat) {
      return static_cast<int32_t>(seat);
    }
  }
  return std::nullopt;
}

}  // namespace

void Field::OnRideVehicleSet(user::User& user,
                             const FieldClock::time_point now) const {
  const int32_t vehicle = RideVehicleOf(user);
  const MultiRideDriver* seats = user.multi_ride().driver();
  if (user.multi_ride().passenger() != nullptr ||
      (seats != nullptr && seats->vehicle_item_id != vehicle)) {
    ReleaseMultiRide(user);
  }
  MultiRideState& ride = user.mutable_multi_ride();
  if (ride.driver() != nullptr || PassengerCapacity(vehicle) == 0 ||
      now < ride.next_invite) {
    return;
  }
  ride.next_invite = now + kMultiRideInviteCooldown;
  const MultiRideInvite invite{.driver_id = user.character_id(),
                               .vehicle_item_id = vehicle,
                               .expires = now + kMultiRideInviteLifetime};
  const net::OutPacket request =
      net::packets::user::UserMountRideRequest(user.character_id());
  user_pool_.FlushBroadcasts();
  const user::User* first = nullptr;
  size_t recipients = 0;
  for (const uint32_t member_id : user.party().party_members().character_ids) {
    user::User* member =
        member_id != user.character_id() ? user_pool_.Find(member_id) : nullptr;
    if (member == nullptr || !CanBoard(*member, user) ||
        (member->multi_ride().invite &&
         now < member->multi_ride().invite->expires)) {
      continue;
    }
    member->mutable_multi_ride().invite = invite;
    member->socket().SendBroadcastPacket(request);
    first = first == nullptr ? member : first;
    ++recipients;
  }
  if (first != nullptr) {
    first->socket().LogBroadcast(request, recipients);
  }
}

void Field::OnRideVehicleReset(user::User& user) const {
  if (user.multi_ride().driver() != nullptr) {
    ReleaseMultiRide(user);
  }
}

void Field::OnMultiRideInviteResult(user::User& passenger,
                                    const uint32_t driver_id,
                                    const bool accepted,
                                    const FieldClock::time_point now) const {
  const std::optional<MultiRideInvite>& pending = passenger.multi_ride().invite;
  if (!pending || pending->driver_id != driver_id) {
    return;
  }
  const MultiRideInvite invite = *pending;
  passenger.mutable_multi_ride().invite.reset();
  if (!accepted) {
    return;
  }
  user::User* driver = user_pool_.Find(driver_id);
  const size_t capacity = PassengerCapacity(invite.vehicle_item_id);
  std::optional<int32_t> seat;
  if (now < invite.expires && driver != nullptr && driver != &passenger &&
      CanDrive(*driver, invite.vehicle_item_id) &&
      CanBoard(passenger, *driver)) {
    const MultiRideDriver* seats = driver->multi_ride().driver();
    seat = FreeSeat(seats != nullptr ? *seats : MultiRideDriver{}, capacity);
  }
  if (!seat) {
    user_pool_.FlushBroadcasts();
    passenger.socket().SendPacket(net::packets::user::UserMountRideFailed());
    return;
  }
  MultiRideState& ride = driver->mutable_multi_ride();
  if (ride.driver() == nullptr) {
    ride.role = MultiRideDriver{.vehicle_item_id = invite.vehicle_item_id};
  }
  std::get<MultiRideDriver>(ride.role).passengers[static_cast<size_t>(*seat)] =
      passenger.character_id();
  passenger.mutable_multi_ride().role =
      MultiRidePassenger{.driver_id = driver_id, .seat = *seat};
  passenger.mutable_position() = driver->position();
  user_pool_.Broadcast(net::packets::user::UserMountPassengerOn(
      driver_id, passenger.character_id(), *seat));
}

void Field::ReleaseMultiRide(user::User& user) const {
  MultiRideState& ride = user.mutable_multi_ride();
  ride.invite.reset();
  if (const MultiRidePassenger* seat = ride.passenger()) {
    const MultiRidePassenger released = *seat;
    ride.role = std::monostate{};
    user::User* driver = user_pool_.Find(released.driver_id);
    if (driver != nullptr) {
      user.mutable_position() = driver->position();
      MultiRideState& driver_ride = driver->mutable_multi_ride();
      if (auto* seats = std::get_if<MultiRideDriver>(&driver_ride.role)) {
        seats->passengers[static_cast<size_t>(released.seat)] =
            kEmptyMultiRideSeat;
        if (seats->passenger_count() == 0) {
          driver_ride.role = std::monostate{};
        }
      }
    }
    user_pool_.Broadcast(net::packets::user::UserMountPassengerOff(
        MultiRideRelease::kPassengerOnly, released.driver_id,
        user.character_id(), released.seat));
    return;
  }
  const MultiRideDriver* seats = ride.driver();
  if (seats == nullptr) {
    return;
  }
  const MultiRideDriver released = *seats;
  ride.role = std::monostate{};
  for (size_t seat = 0; seat < released.passengers.size(); ++seat) {
    const uint32_t passenger_id = released.passengers[seat];
    if (passenger_id == kEmptyMultiRideSeat) {
      continue;
    }
    if (user::User* passenger = user_pool_.Find(passenger_id)) {
      passenger->mutable_multi_ride().role = std::monostate{};
      passenger->mutable_position() = user.position();
    }
    user_pool_.Broadcast(net::packets::user::UserMountPassengerOff(
        MultiRideRelease::kWholeRide, user.character_id(), passenger_id,
        static_cast<int32_t>(seat)));
  }
}

}  // namespace lonems::game::field

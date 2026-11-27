#ifndef LONEMS_NET_PACKETS_USER_MULTI_RIDE_PACKET_H_
#define LONEMS_NET_PACKETS_USER_MULTI_RIDE_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::user {

enum class MultiRideRelease : uint8_t { kPassengerOnly, kWholeRide };

[[nodiscard]] OutPacket UserMountPassengerOn(uint32_t driver_id,
                                             uint32_t passenger_id,
                                             int32_t seat);
[[nodiscard]] OutPacket UserMountPassengerOff(MultiRideRelease release,
                                              uint32_t driver_id,
                                              uint32_t passenger_id,
                                              int32_t seat);
[[nodiscard]] OutPacket UserMountRideRequest(uint32_t driver_id);
[[nodiscard]] OutPacket UserMountRideFailed();

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_MULTI_RIDE_PACKET_H_

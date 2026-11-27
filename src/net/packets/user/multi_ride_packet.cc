#include "net/packets/user/multi_ride_packet.h"

namespace lonems::net::packets::user {

// CUserLocal::OnMountPassengerOn 0x1494630
OutPacket UserMountPassengerOn(const uint32_t driver_id,
                               const uint32_t passenger_id,
                               const int32_t seat) {
  OutPacket packet(opcode::Server::kUserMountPassengerOn);
  packet.Encode4(driver_id);
  packet.Encode4(passenger_id);
  packet.Encode4(static_cast<uint32_t>(seat));
  return packet;
}

// CUserLocal::OnMountPassengerOff 0x1494800
OutPacket UserMountPassengerOff(const MultiRideRelease release,
                                const uint32_t driver_id,
                                const uint32_t passenger_id,
                                const int32_t seat) {
  OutPacket packet(opcode::Server::kUserMountPassengerOff);
  // OnMountPassengerOff 0x14948B0 runs MultiRideState_Reset on the driver
  packet.Encode4(release == MultiRideRelease::kWholeRide ? 1 : 0);
  packet.Encode4(driver_id);
  packet.Encode4(passenger_id);
  packet.Encode4(static_cast<uint32_t>(seat));
  // OnMountPassengerOff 0x1494A1C places the passenger at the driver
  constexpr uint8_t kAtDriverPosition = 0;
  packet.Encode1(kAtDriverPosition);
  return packet;
}

// CUserLocal::OnMountRideRequest 0x14CE2E0
OutPacket UserMountRideRequest(const uint32_t driver_id) {
  OutPacket packet(opcode::Server::kUserMountRideRequest);
  packet.Encode4(driver_id);
  return packet;
}

// CUserLocal::OnMountRideFailed 0x14CE650 reads nothing
OutPacket UserMountRideFailed() {
  return OutPacket(opcode::Server::kUserMountRideFailed);
}

}  // namespace lonems::net::packets::user

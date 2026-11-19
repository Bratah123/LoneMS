#include "net/packets/user/follow_character_packet.h"

#include <utility>

namespace lonems::net::packets::wvs_context {

OutPacket SetPassenserRequest(const uint32_t passenger_id) {
  OutPacket packet(opcode::Server::kSetPassenserRequest);
  packet.Encode4(passenger_id);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context

namespace lonems::net::packets::user {

// CVecCtrl::OnPassiveMove 0x15F67E0 reads the path with its keypad and rect
OutPacket UserPassiveMove(const std::span<const uint8_t> move_path) {
  OutPacket packet(opcode::Server::kUserPassiveMove);
  packet.EncodeBuffer(move_path);
  return packet;
}

OutPacket UserFollowCharacter(const uint32_t passenger_id,
                              const uint32_t driver_id) {
  OutPacket packet(opcode::Server::kUserFollowCharacter);
  packet.Encode4(passenger_id);
  packet.Encode4(driver_id);
  if (driver_id == game::field::kNoFollowCharacter) {
    // CUser::OnFollowCharacter 0x1416467 uses the driver's position for zero
    constexpr uint8_t kUseDriverPosition = 0;
    packet.Encode1(kUseDriverPosition);
  }
  return packet;
}

OutPacket UserFollowCharacterTransfer(const uint32_t passenger_id,
                                      const int32_t x, const int32_t y) {
  // CUser::OnFollowCharacter 0x1416490 reads x and y and arms portal use
  constexpr uint8_t kUsePortalPosition = 1;
  OutPacket packet(opcode::Server::kUserFollowCharacter);
  packet.Encode4(passenger_id);
  packet.Encode4(game::field::kNoFollowCharacter);
  packet.Encode1(kUsePortalPosition);
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  return packet;
}

OutPacket UserFollowCharacterFailed(
    const game::field::FollowCharacterFailure failure,
    const uint32_t target_id) {
  OutPacket packet(opcode::Server::kUserFollowCharacterFailed);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(failure)));
  packet.Encode4(target_id);
  return packet;
}

}  // namespace lonems::net::packets::user

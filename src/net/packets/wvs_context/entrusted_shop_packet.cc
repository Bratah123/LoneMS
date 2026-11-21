#include "net/packets/wvs_context/entrusted_shop_packet.h"

#include <cstdint>

#include "game/constants/social/mini_room_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket EntrustedShopCheckResult(
    const game::constants::EntrustedShopCheckResult result) {
  OutPacket packet(opcode::Server::kEntrustedShopCheckResult);
  packet.Encode1(static_cast<uint8_t>(result));
  return packet;
}

OutPacket EntrustedShopAlreadyOpen(const int32_t field_id,
                                   const uint8_t channel) {
  OutPacket packet(opcode::Server::kEntrustedShopCheckResult);
  packet.Encode1(static_cast<uint8_t>(
      game::constants::EntrustedShopCheckResult::kAlreadyOpen));
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode1(channel);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context

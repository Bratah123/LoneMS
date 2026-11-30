#include "net/packets/wvs_context/entrusted_shop_packet.h"

#include <cstdint>
#include <utility>

#include "game/constants/social/mini_room_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket EntrustedShopCheckResult(
    const game::constants::EntrustedShopCheckResult result) {
  OutPacket packet(opcode::Server::kEntrustedShopCheckResult);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket EntrustedShopAlreadyOpen(const int32_t field_id,
                                   const uint8_t channel) {
  OutPacket packet(opcode::Server::kEntrustedShopCheckResult);
  packet.Encode1(std::to_underlying(
      game::constants::EntrustedShopCheckResult::kAlreadyOpen));
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode1(channel);
  return packet;
}

OutPacket EntrustedShopGetPosResult(const int32_t field_id,
                                    const uint8_t channel) {
  OutPacket packet(opcode::Server::kEntrustedShopCheckResult);
  packet.Encode1(std::to_underlying(
      game::constants::EntrustedShopCheckResult::kGetPosResult));
  packet.Encode4(static_cast<uint32_t>(field_id));
  packet.Encode1(channel);
  return packet;
}

OutPacket EntrustedShopEnter(
    const uint32_t sn, const game::mini_room::RemoteShopControl& control) {
  OutPacket packet(opcode::Server::kEntrustedShopCheckResult);
  packet.Encode1(
      std::to_underlying(game::constants::EntrustedShopCheckResult::kEnter));
  packet.Encode4(sn);
  packet.Encode2(static_cast<uint16_t>(control.position));
  packet.Encode8(static_cast<uint64_t>(control.cash_item_sn));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context

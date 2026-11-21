#include "net/packets/wvs_context/defense_shop_packet.h"

#include <cstdint>
#include <utility>

#include "game/constants/instance/defense_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

namespace {

using game::constants::DefenseShopResponseType;

OutPacket DefenseGameResponseShop(const DefenseShopResponseType type) {
  OutPacket packet(opcode::Server::kDefenseGameResponseShop);
  packet.Encode4(std::to_underlying(type));
  return packet;
}

}  // namespace

OutPacket DefenseGameResponseShopFailed(
    const game::constants::DefenseShopFailCode code) {
  OutPacket packet = DefenseGameResponseShop(DefenseShopResponseType::kFailed);
  packet.Encode2(std::to_underlying(code));
  return packet;
}

OutPacket DefenseGameResponseShopUsed(const int32_t item_id) {
  OutPacket packet = DefenseGameResponseShop(DefenseShopResponseType::kUsed);
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context

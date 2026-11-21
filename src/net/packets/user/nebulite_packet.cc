#include "net/packets/user/nebulite_packet.h"

#include <cstdint>
#include <string_view>

#include "game/constants/item/nebulite_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

OutPacket UserShowNebuliteEffect(const uint32_t character_id,
                                 const bool success,
                                 const std::string_view chat_line) {
  OutPacket packet(opcode::Server::kUserShowNebuliteEffect);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  packet.EncodeStr(chat_line);
  return packet;
}

OutPacket UserNebuliteFusionResult(const uint32_t character_id,
                                   const bool success, const int32_t item_id) {
  OutPacket packet(opcode::Server::kUserNebuliteFusionResult);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket UserShowFusionEffect(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kUserShowFusionEffect);
  packet.Encode4(character_id);
  return packet;
}

OutPacket SocketAddResult(const game::constants::SocketAddResult result) {
  OutPacket packet(opcode::Server::kEgoEquipSocketAddResult);
  packet.Encode1(static_cast<uint8_t>(result));
  return packet;
}

}  // namespace lonems::net::packets::user
